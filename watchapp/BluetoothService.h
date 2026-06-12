#ifndef BLUETOOTHSERVICE_H
#define BLUETOOTHSERVICE_H

#include "ProtocolParser.h"
#include "BluetoothProtocolBridge.h"
#include <QBluetoothSocket>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <memory>

class SettingsRepository;

class BluetoothService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)

public:
    enum MessageType { WAITING, CONNECT, REJECT, DISCONNECT, DATA, WATCH_DATA };

    explicit BluetoothService(QObject *parent = nullptr);
    ~BluetoothService();

    void setSettingsRepository(SettingsRepository *repo);

    Q_INVOKABLE void connectDevice(const QString &deviceAddress = QString(BluetoothProtocolBridge::kWatchDeviceAddress));
    Q_INVOKABLE void disconnectDevice();
    Q_INVOKABLE void sendPacket(const QByteArray &packet);
    Q_INVOKABLE void sendAlarmPacket(int hour, int minute, int enabled);
    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE QVariantList discoveredDevices() const;
    void sendAlarmPacketWithDays(int hour, int minute, int enabled, int dayFlags);

    bool isConnected() const { return m_isConnected; }
    MessageType currentMessageType() const { return m_currentMessageType; }

signals:
    void connectionEstablished();
    void dataReceived(const QByteArray &data);
    void connectionFailed(const QString &reason);
    void disconnected();
    void isConnectedChanged();
    void messageReceived(int type, const QByteArray &payload);
    void healthDataReady(int heartRate, int spO2);
    void firstPacketReceived();
    void ppgPayloadReady(const QByteArray &payload);
    void watchDataReady(int battery, int stepCount);
    void deviceDiscovered(const QString &name, const QString &address);
    void discoveryFinished();

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QBluetoothSocket::SocketError error);
    void onHeartbeatTimerTimeout();
    void onFrameReady(const QByteArray &frame);
    void onParsingError(const QString &message);
    void onDeviceDiscovered(const QBluetoothDeviceInfo &device);
    void onDiscoveryFinished();
    
public slots:
    void onHealthMetricsUpdated(int heartRate, int spO2, int healthIndex);

private:
    bool m_isConnected = false;
    bool m_isFirstPacket = true;
    int m_packetCount = 0;
    int m_connectionRetries = 0;
    MessageType m_currentMessageType = WAITING;
    QByteArray m_ppgPayloadBuffer;

    std::unique_ptr<QBluetoothSocket> m_socket;
    std::unique_ptr<ProtocolParser> m_parser;
    std::unique_ptr<QTimer> m_heartbeatTimer;
    std::unique_ptr<QBluetoothDeviceDiscoveryAgent> m_discoveryAgent;
    QString m_targetDeviceAddress;
    SettingsRepository *m_settingsRepo = nullptr;
    QVariantList m_discoveredDevices;

    void setupHeartbeatTimer();
    void processFirstPacket(const QByteArray &frame);
    void processDataPacket(const QByteArray &frame);
    void scheduleRetry();
};

#endif // BLUETOOTHSERVICE_H
