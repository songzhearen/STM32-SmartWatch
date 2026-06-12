#include "ProtocolCodec.h"

#include <QDateTime>
#include <QtGlobal>

namespace {
QByteArray buildEmptyPacket(char headTail)
{
    QByteArray packet(ProtocolCodec::kTxBufferSize, '\0');
    packet[0] = headTail;
    packet[ProtocolCodec::kTxBufferSize - 1] = headTail;
    return packet;
}

bool isAcceptedNameChar(char c)
{
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return true;
    }

    switch (c) {
    case ' ':
    case '%':
    case '(':
    case ')':
    case ',':
    case '-':
    case '.':
    case '/':
    case ':':
    case '@':
    case '|':
        return true;
    default:
        return false;
    }
}
}

QByteArray ProtocolCodec::buildConnectionPacket()
{
    return QByteArray::fromHex("a0b691df929a92908d86df9099df9286df9e888da0");
}

QByteArray ProtocolCodec::buildHeartRequestPacket()
{
    return QByteArray::fromHex("f596879ed1ab979adf93908c8bdf979a9e8d8bd1f5");
}

QByteArray ProtocolCodec::buildTimeSyncPacket(int stepSize)
{
    QByteArray packet = buildEmptyPacket(static_cast<char>(0xC2));
    const QDateTime now = QDateTime::currentDateTime();

    packet[1] = static_cast<char>(now.date().year() % 100);
    packet[2] = static_cast<char>(now.date().month() - 1);
    packet[3] = static_cast<char>(now.date().day());
    packet[4] = static_cast<char>(now.time().hour());
    packet[5] = static_cast<char>(now.time().minute());
    packet[6] = static_cast<char>(now.time().second());
    packet[9] = static_cast<char>(stepSize);
    return packet;
}

QByteArray ProtocolCodec::buildNamePacket(const QString &name)
{
    QByteArray packet = buildEmptyPacket(static_cast<char>(0xB1));
    QByteArray accepted;
    accepted.reserve(18);

    const QByteArray asciiCandidate = name.toLatin1();
    for (char c : asciiCandidate) {
        if (!isAcceptedNameChar(c)) {
            continue;
        }

        accepted.append(c);
        if (accepted.size() == 19) {
            accepted.chop(3);
            accepted.append("...");
            break;
        }
    }

    if (accepted.isEmpty()) {
        accepted = "Everyone";
    }

    const int writeLen = qMin(accepted.size(), 18);
    for (int i = 0; i < writeLen; ++i) {
        packet[i + 1] = accepted.at(i);
    }

    const int paddingSlots = 18 - writeLen;
    packet[ProtocolCodec::kTxBufferSize - 2] = static_cast<char>((paddingSlots * 7) / 2);
    return packet;
}

QByteArray ProtocolCodec::buildHealthPacket(float spO2, int heartRate)
{
    QByteArray packet = buildEmptyPacket(static_cast<char>(0xE4));

    const int clampedHeart = qBound(0, heartRate, 255);
    const int sp = qBound(0, static_cast<int>(spO2), 100);
    const int fraction = qBound(0, static_cast<int>((spO2 - static_cast<float>(sp)) * 10.0f), 9);

    packet[1] = static_cast<char>(sp);
    packet[2] = static_cast<char>(fraction);
    packet[3] = static_cast<char>(clampedHeart);
    return packet;
}

QByteArray ProtocolCodec::buildAlarmPacket(const int *alarmValues)
{
    QByteArray packet = buildEmptyPacket(static_cast<char>(0xD3));
    if (!alarmValues) {
        packet[1] = static_cast<char>(250);
        return packet;
    }

    packet[4] = static_cast<char>(alarmValues[0]);
    packet[5] = static_cast<char>(alarmValues[1]);
    packet[7] = static_cast<char>(alarmValues[2]);
    packet[8] = static_cast<char>(alarmValues[2] == 0 ? 1 : 0);
    return packet;
}

QByteArray ProtocolCodec::buildAlarmPacket(int hour, int minute, int enabled, int dayFlags)
{
    QByteArray packet = buildEmptyPacket(static_cast<char>(0xD3));

    packet[4] = static_cast<char>(hour);
    packet[5] = static_cast<char>(minute);
    packet[6] = static_cast<char>(dayFlags & 0x7F); // 7-bit weekday mask
    packet[7] = static_cast<char>(enabled);
    packet[8] = static_cast<char>(enabled == 0 ? 1 : 0);
    return packet;
}
