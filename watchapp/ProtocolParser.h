#ifndef PROTOCOLPARSER_H
#define PROTOCOLPARSER_H

#include <QByteArray>
#include <QObject>
#include <QVector>

class ProtocolParser : public QObject
{
    Q_OBJECT

public:
    explicit ProtocolParser(QObject *parent = nullptr);

    void feedData(const QByteArray &chunk);
    bool isFirstPacket() const { return m_isFirstPacket; }
    void markFirstPacketProcessed() { m_isFirstPacket = false; }
    bool canProcessHealthData() const { return m_currentPacketIndex >= kSumPacketCount; }
    QByteArray extractHealthData();

signals:
    void frameReady(const QByteArray &frame);
    void healthDataReady(int heartRate, int spO2);
    void parsingError(const QString &message);

private:
    static constexpr int kRxBufferSize = 21;
    static constexpr int kEachPacketSize = 800;
    static constexpr int kSumPacketCount = 5;
    static constexpr char kFrameDelimiter = static_cast<char>(0xA0);

    QByteArray m_rxBuffer;
    int m_currentPacketIndex = 0;
    QByteArray m_aggregatedData;
    bool m_isFirstPacket = true;

    void tryProcessFrame();
};

#endif // PROTOCOLPARSER_H
