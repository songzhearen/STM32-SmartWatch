#include "BluetoothService.h"
#include "ProtocolCodec.h"
#include "SettingsRepository.h"
#include <QDebug>
#include <QTimer>

BluetoothService::BluetoothService(QObject *parent)
    : QObject(parent),
      m_socket(std::make_unique<QBluetoothSocket>(QBluetoothServiceInfo::RfcommProtocol)),
      m_parser(std::make_unique<ProtocolParser>()),
      m_heartbeatTimer(std::make_unique<QTimer>())
{
    connect(m_socket.get(), &QBluetoothSocket::connected,
            this, &BluetoothService::onConnected);
    connect(m_socket.get(), &QBluetoothSocket::disconnected,
            this, &BluetoothService::onDisconnected);
    // Qt 6: use errorOccurred signal instead of error
    connect(m_socket.get(),
            QOverload<QBluetoothSocket::SocketError>::of(&QBluetoothSocket::errorOccurred),
            this, &BluetoothService::onError);
    connect(m_socket.get(), &QBluetoothSocket::readyRead,
            this, &BluetoothService::onReadyRead);

    connect(m_parser.get(), &ProtocolParser::frameReady,
            this, &BluetoothService::onFrameReady);
    connect(m_parser.get(), &ProtocolParser::parsingError,
            this, &BluetoothService::onParsingError);

    connect(m_heartbeatTimer.get(), &QTimer::timeout,
            this, &BluetoothService::onHeartbeatTimerTimeout);

    // Defer discovery agent creation to avoid crash if Bluetooth is off
    m_discoveryAgent = std::make_unique<QBluetoothDeviceDiscoveryAgent>();
    connect(m_discoveryAgent.get(), &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BluetoothService::onDeviceDiscovered);
    connect(m_discoveryAgent.get(), &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BluetoothService::onDiscoveryFinished);
}

BluetoothService::~BluetoothService()
{
    disconnectDevice();
}

void BluetoothService::setSettingsRepository(SettingsRepository *repo)
{
    m_settingsRepo = repo;
}

void BluetoothService::connectDevice(const QString &deviceAddress)
{
    m_targetDeviceAddress = deviceAddress;
    m_connectionRetries = 0;
    m_isFirstPacket = true;
    m_packetCount = 0;
    m_currentMessageType = WAITING;

    QBluetoothAddress address(m_targetDeviceAddress);
    QBluetoothUuid uuid{QString(BluetoothProtocolBridge::kRfcommUuid)};

    qDebug() << "Connecting to device:" << m_targetDeviceAddress;
    m_socket->connectToService(address, uuid, QIODevice::ReadWrite);
}

void BluetoothService::disconnectDevice()
{
    if (m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->stop();
    }
    // Qt 6: SocketState::UnconnectedState
    if (m_socket && m_socket->state() != QBluetoothSocket::SocketState::UnconnectedState) {
        m_socket->disconnectFromService();
    }
    m_isConnected = false;
    m_currentMessageType = DISCONNECT;
}

void BluetoothService::sendPacket(const QByteArray &packet)
{
    if (!m_socket) {
        qWarning() << "sendPacket: socket is null!";
        return;
    }
    qDebug() << "sendPacket: m_isConnected=" << m_isConnected
             << "socketState=" << m_socket->state()
             << "size=" << packet.size()
             << "hex=" << packet.toHex().left(42);
    if (!m_isConnected) {
        qWarning() << "sendPacket: BLOCKED — not connected!";
        return;
    }
    qint64 written = m_socket->write(packet);
    qDebug() << "sendPacket: write() returned" << written;
    if (written != packet.size()) {
        qWarning() << "sendPacket: SHORT WRITE! expected=" << packet.size() << "written=" << written;
    }
}

void BluetoothService::sendAlarmPacket(int hour, int minute, int enabled)
{
    ProtocolCodec codec;
    int alarmValues[3] = {hour, minute, enabled};
    QByteArray packet = codec.buildAlarmPacket(alarmValues);
    sendPacket(packet);
}

void BluetoothService::sendAlarmPacketWithDays(int hour, int minute, int enabled, int dayFlags)
{
    ProtocolCodec codec;
    QByteArray packet = codec.buildAlarmPacket(hour, minute, enabled, dayFlags);
    sendPacket(packet);
}

void BluetoothService::onConnected()
{
    qDebug() << "=== onConnected fired ===";
    m_isConnected = true;
    m_currentMessageType = CONNECT;
    m_connectionRetries = 0;
    m_isFirstPacket = true;

    emit connectionEstablished();
    emit isConnectedChanged();
    emit messageReceived(static_cast<int>(CONNECT), QByteArray());

    // Delay 1s to let SPP channel fully stabilize, then send packets
    QTimer::singleShot(1000, this, [this]() {
        qDebug() << "=== 1s elapsed, socket state:" << m_socket->state() << "===";

        ProtocolCodec codec;

        // 1. CONNECTION_KEY
        QByteArray connectionPacket = codec.buildConnectionPacket();
        qDebug() << "Sending CONNECTION_KEY:" << connectionPacket.toHex();
        sendPacket(connectionPacket);

        // 2. NAME after 200ms
        QString userName = QStringLiteral("stm32watch");
        if (m_settingsRepo && !m_settingsRepo->userName().isEmpty()) {
            userName = m_settingsRepo->userName();
        }
        QTimer::singleShot(200, this, [this, userName]() {
            ProtocolCodec nameCodec;
            QByteArray namePacket = nameCodec.buildNamePacket(userName);
            qDebug() << "Sending NAME:" << namePacket.toHex();
            sendPacket(namePacket);
        });

        // 3. TIME after 400ms
        int capturedStepSize = (m_settingsRepo && m_settingsRepo->stepLength() > 0) ? m_settingsRepo->stepLength() : 70;
        QTimer::singleShot(400, this, [this, capturedStepSize]() {
            ProtocolCodec timeCodec;
            QByteArray timePacket = timeCodec.buildTimeSyncPacket(capturedStepSize);
            qDebug() << "Sending TIME:" << timePacket.toHex();
            sendPacket(timePacket);
        });
    });

    // Start heartbeat timer
    setupHeartbeatTimer();
}

void BluetoothService::onDisconnected()
{
    qDebug() << "Disconnected from device";
    m_isConnected = false;
    m_currentMessageType = DISCONNECT;
    m_heartbeatTimer->stop();
    emit disconnected();
    emit isConnectedChanged();
    emit messageReceived(static_cast<int>(DISCONNECT), QByteArray());
}

void BluetoothService::onReadyRead()
{
    if (!m_socket) return;

    QByteArray data = m_socket->readAll();
    qDebug() << "BLE RX:" << data.size() << "bytes";
    m_parser->feedData(data);
}

void BluetoothService::onError(QBluetoothSocket::SocketError error)
{
    // Skip if no real error occurred
    if (static_cast<int>(error) == 0) {
        return;
    }
    
    QString errorString = QString("Bluetooth connection error (code: %1)").arg(static_cast<int>(error));
    qWarning() << errorString;
    
    m_currentMessageType = REJECT;
    emit messageReceived(static_cast<int>(REJECT), QByteArray());
    emit connectionFailed(errorString);

    if (++m_connectionRetries < BluetoothProtocolBridge::kMaxRetries) {
        scheduleRetry();
    }
}

void BluetoothService::onHeartbeatTimerTimeout()
{
    ProtocolCodec codec;
    QByteArray heartPacket = codec.buildHeartRequestPacket();
    sendPacket(heartPacket);

    // Also send TIME packet periodically to sync clock
    static int timeCounter = 0;
    if (++timeCounter >= 5) {
        timeCounter = 0;
        int stepSize = 70;
        if (m_settingsRepo && m_settingsRepo->stepLength() > 0) {
            stepSize = m_settingsRepo->stepLength();
        }
        QByteArray timePacket = codec.buildTimeSyncPacket(stepSize);
        sendPacket(timePacket);
        qDebug() << "Sent TIME sync packet";
    }
}

void BluetoothService::onFrameReady(const QByteArray &frame)
{
    qDebug() << "Frame ready:" << frame.size() << "bytes";
    emit dataReceived(frame);
    emit messageReceived(DATA, frame);

    if (m_isFirstPacket) {
        processFirstPacket(frame);
    } else {
        processDataPacket(frame);
    }
}

void BluetoothService::onParsingError(const QString &message)
{
    qWarning() << "Parsing error:" << message;
    emit connectionFailed(message);
}

void BluetoothService::setupHeartbeatTimer()
{
    if (!m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->start(BluetoothProtocolBridge::kHeartRefreshTimeMs);
        qDebug() << "Heartbeat timer started" << BluetoothProtocolBridge::kHeartRefreshTimeMs << "ms";
    }
}

void BluetoothService::processFirstPacket(const QByteArray &frame)
{
    qDebug() << "=== processFirstPacket ===" << frame.size() << "bytes, hex:" << frame.toHex();

    // Extract battery and stepCount from frame
    if (frame.size() > 3) {
        const int battery = static_cast<quint8>(frame[1]);
        const int stepCount = (static_cast<quint8>(frame[2]) << 8) + static_cast<quint8>(frame[3]);
        qDebug() << "Watch data: battery=" << battery << "stepCount=" << stepCount;
        emit watchDataReady(battery, stepCount);
    }

    m_isFirstPacket = false;
    m_currentMessageType = CONNECT;

    // Send NAME immediately
    ProtocolCodec codec;
    QString userName = QStringLiteral("stm32watch");
    if (m_settingsRepo && !m_settingsRepo->userName().isEmpty()) {
        userName = m_settingsRepo->userName();
    }
    QByteArray namePacket = codec.buildNamePacket(userName);
    qDebug() << "processFirstPacket sending NAME:" << namePacket.size() << "bytes";
    sendPacket(namePacket);

    // Send TIME immediately
    int stepSize = (m_settingsRepo && m_settingsRepo->stepLength() > 0) ? m_settingsRepo->stepLength() : 70;
    QByteArray timePacket = codec.buildTimeSyncPacket(stepSize);
    qDebug() << "processFirstPacket sending TIME:" << timePacket.size() << "bytes";
    sendPacket(timePacket);

    setupHeartbeatTimer();
    emit firstPacketReceived();
}

void BluetoothService::processDataPacket(const QByteArray &frame)
{
    // Extract battery and stepCount from every data frame
    if (frame.size() > 3) {
        const int battery = static_cast<quint8>(frame[1]);
        const int stepCount = (static_cast<quint8>(frame[2]) << 8) + static_cast<quint8>(frame[3]);
        qDebug() << "Data: battery=" << battery << "stepCount=" << stepCount;
        emit watchDataReady(battery, stepCount);
    }
}

void BluetoothService::onHealthMetricsUpdated(int heartRate, int spO2, int healthIndex)
{
    Q_UNUSED(healthIndex);
    ProtocolCodec codec;
    const QByteArray healthPacket = codec.buildHealthPacket(static_cast<float>(spO2), heartRate);
    sendPacket(healthPacket);
    emit healthDataReady(heartRate, spO2);
}

void BluetoothService::scheduleRetry()
{
    qDebug() << "Scheduling retry" << m_connectionRetries << "/" << BluetoothProtocolBridge::kMaxRetries;
    QTimer::singleShot(BluetoothProtocolBridge::kRetryDelayMs, this, [this] {
        connectDevice(m_targetDeviceAddress);
    });
}

void BluetoothService::startDiscovery()
{
    m_discoveredDevices.clear();
    if (m_discoveryAgent->isActive()) {
        m_discoveryAgent->stop();
    }
    m_discoveryAgent->start();
    qDebug() << "Bluetooth discovery started";
}

void BluetoothService::stopDiscovery()
{
    if (m_discoveryAgent->isActive()) {
        m_discoveryAgent->stop();
    }
}

QVariantList BluetoothService::discoveredDevices() const
{
    return m_discoveredDevices;
}

void BluetoothService::onDeviceDiscovered(const QBluetoothDeviceInfo &device)
{
    // Only include Classic Bluetooth (not BLE)
    if (device.coreConfigurations() & QBluetoothDeviceInfo::BaseRateCoreConfiguration) {
        QString name = device.name();
        QString address = device.address().toString();
        if (name.isEmpty()) name = "Unknown";

        // Avoid duplicates
        for (const auto &entry : m_discoveredDevices) {
            if (entry.toMap()["address"].toString() == address)
                return;
        }

        QVariantMap entry;
        entry["name"] = name;
        entry["address"] = address;
        m_discoveredDevices.append(entry);

        qDebug() << "Discovered:" << name << address;
        emit deviceDiscovered(name, address);
    }
}

void BluetoothService::onDiscoveryFinished()
{
    qDebug() << "Bluetooth discovery finished, found" << m_discoveredDevices.size() << "devices";
    emit discoveryFinished();
}
