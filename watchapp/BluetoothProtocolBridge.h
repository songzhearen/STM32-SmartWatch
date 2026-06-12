#ifndef BLUETOOTHPROTOCOLBRIDGE_H
#define BLUETOOTHPROTOCOLBRIDGE_H

#include <QByteArray>
#include <QObject>
#include <QString>

class BluetoothProtocolBridge : public QObject
{
    Q_OBJECT

public:
    explicit BluetoothProtocolBridge(QObject *parent = nullptr);

    static constexpr const char *kWatchDeviceAddress = "00:00:00:00:00:00";
    static constexpr const char *kRfcommUuid = "00001101-0000-1000-8000-00805F9B34FB";
    static constexpr int kMaxRetries = 5;
    static constexpr int kRetryDelayMs = 500;
    static constexpr int kHeartRefreshTimeMs = 800;
    static constexpr int kRxBufferSize = 21;
    static constexpr int kEachPacketSize = 800;
    static constexpr int kSumPacketCount = 5;
};

#endif // BLUETOOTHPROTOCOLBRIDGE_H
