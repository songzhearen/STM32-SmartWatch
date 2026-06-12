#ifndef PROTOCOLCODEC_H
#define PROTOCOLCODEC_H

#include <QByteArray>
#include <QString>

class ProtocolCodec
{
public:
    static constexpr int kTxBufferSize = 21;

    static QByteArray buildConnectionPacket();
    static QByteArray buildHeartRequestPacket();
    static QByteArray buildTimeSyncPacket(int stepSize);
    static QByteArray buildNamePacket(const QString &name);
    static QByteArray buildHealthPacket(float spO2, int heartRate);
    static QByteArray buildAlarmPacket(const int *alarmValues);
    static QByteArray buildAlarmPacket(int hour, int minute, int enabled, int dayFlags = 0x7F);
};

#endif // PROTOCOLCODEC_H
