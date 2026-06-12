#include "ProtocolParser.h"
#include <QDebug>

ProtocolParser::ProtocolParser(QObject *parent)
    : QObject(parent)
{
    m_aggregatedData.reserve(kSumPacketCount * kEachPacketSize);
}

void ProtocolParser::feedData(const QByteArray &chunk)
{
    m_rxBuffer.append(chunk);

    // Try to process frames while we have enough data
    while (m_rxBuffer.size() >= kRxBufferSize) {
        if (m_rxBuffer[0] != kFrameDelimiter) {
            // Shift buffer until we find a valid frame start
            m_rxBuffer.remove(0, 1);
            continue;
        }
        tryProcessFrame();
    }
}

void ProtocolParser::tryProcessFrame()
{
    if (m_rxBuffer.size() < kRxBufferSize) {
        return;
    }

    // Check frame delimiters
    if (m_rxBuffer[0] != kFrameDelimiter || m_rxBuffer[kRxBufferSize - 1] != kFrameDelimiter) {
        qWarning() << "Invalid frame delimiters";
        emit parsingError(QStringLiteral("Invalid frame delimiters"));
        m_rxBuffer.remove(0, 1);
        return;
    }

    QByteArray frame = m_rxBuffer.left(kRxBufferSize);
    emit frameReady(frame);

    // Extract PPG data chunk (skip first 10 bytes of protocol header)
    if (frame.size() >= 10 + kEachPacketSize) {
        m_aggregatedData.append(frame.mid(10, kEachPacketSize));
        m_currentPacketIndex++;
    }

    // Remove processed frame from buffer
    m_rxBuffer.remove(0, kRxBufferSize);
}

QByteArray ProtocolParser::extractHealthData()
{
    if (m_currentPacketIndex >= kSumPacketCount) {
        QByteArray result = m_aggregatedData;
        m_aggregatedData.clear();
        m_currentPacketIndex = 0;
        return result;
    }
    return QByteArray();
}
