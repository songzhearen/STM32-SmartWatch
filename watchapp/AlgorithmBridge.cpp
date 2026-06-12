#include "AlgorithmBridge.h"

#include <QtGlobal>
#include "PPG_Algorithm.h"
#include "PPG_Algorithm_initialize.h"
#include "PPG_Algorithm_terminate.h"

AlgorithmBridge::AlgorithmBridge(QObject *parent)
    : QObject(parent)
{
    ensureInitialized();
}

AlgorithmBridge::~AlgorithmBridge()
{
    if (m_algorithmInitialized) {
        PPG_Algorithm_terminate();
        m_algorithmInitialized = false;
    }
}

void AlgorithmBridge::ensureInitialized()
{
    if (!m_algorithmInitialized) {
        PPG_Algorithm_initialize();
        m_algorithmInitialized = true;
    }
}

void AlgorithmBridge::setProfile(bool isMale, int age)
{
    m_isMale = isMale;
    m_age = age;
}

void AlgorithmBridge::processPpgPayload(const QByteArray &payload)
{
    constexpr int kRawSampleCount = 1000;
    constexpr int kExpectedPayloadSize = kRawSampleCount * 4;

    if (payload.size() < kExpectedPayloadSize) {
        emit processingFailed(QStringLiteral("PPG payload too small: %1 bytes").arg(payload.size()));
        return;
    }

    ensureInitialized();

    double rawIr[kRawSampleCount];
    double rawRed[kRawSampleCount];

    for (int i = 0; i < kRawSampleCount; ++i) {
        const int offset = i * 4;
        const quint8 redLow = static_cast<quint8>(payload[offset + 0]);
        const quint8 redHigh = static_cast<quint8>(payload[offset + 1]);
        const quint8 irLow = static_cast<quint8>(payload[offset + 2]);
        const quint8 irHigh = static_cast<quint8>(payload[offset + 3]);

        rawRed[i] = static_cast<double>(redLow + (redHigh << 8));
        rawIr[i] = static_cast<double>(irLow + (irHigh << 8));
    }

    // Output arrays for the algorithm
    double ppgIr[kRawSampleCount] = {};
    double ppgRed[kRawSampleCount] = {};
    double heartRate = 0.0;
    double spO2 = 0.0;
    int healthIndex = 0;

    // Call the MATLAB Coder generated PPG algorithm
    PPG_Algorithm(rawIr, rawRed,
                  static_cast<boolean_T>(m_isMale), m_age, m_previousSpO2,
                  &heartRate, &spO2,
                  ppgIr, ppgRed, &healthIndex);

    // Update SpO2 state for next call (matches Android BluetoothThread.prevSpO2)
    m_previousSpO2 = spO2;

    // Emit health metrics
    const int hr = qBound(30, static_cast<int>(heartRate), 220);
    const int spo2Int = qBound(70, static_cast<int>(spO2), 100);
    const int hi = qBound(0, healthIndex, 3);
    emit healthMetricsUpdated(hr, spo2Int, hi);
    emit healthMetricsUpdatedPrecise(hr, spO2, hi);

    // Update HRV running stats
    m_hrSum += heartRate;
    m_spo2Sum += spO2;
    m_hrvCount++;
    m_avgHR = m_hrSum / m_hrvCount;
    m_avgSpO2 = m_spo2Sum / m_hrvCount;
    emit hrvUpdated();

    // Emit waveform data for QML visualization
    QVector<double> irWaveform(kRawSampleCount);
    QVector<double> redWaveform(kRawSampleCount);
    for (int i = 0; i < kRawSampleCount; ++i) {
        irWaveform[i] = ppgIr[i];
        redWaveform[i] = ppgRed[i];
    }
    emit waveformDataReady(irWaveform, redWaveform);
}

void AlgorithmBridge::processPpgSamples(const QVector<int> &redSamples,
                                        const QVector<int> &irSamples)
{
    if (redSamples.isEmpty() || irSamples.isEmpty()) {
        emit processingFailed(QStringLiteral("PPG sample buffer is empty"));
        return;
    }

    const int sampleCount = qMin(redSamples.size(), irSamples.size());
    QByteArray payload;
    payload.reserve(sampleCount * 4);

    for (int i = 0; i < sampleCount; ++i) {
        const quint16 red = static_cast<quint16>(qBound(0, redSamples.at(i), 0xFFFF));
        const quint16 ir = static_cast<quint16>(qBound(0, irSamples.at(i), 0xFFFF));

        payload.append(static_cast<char>(red & 0xFF));
        payload.append(static_cast<char>((red >> 8) & 0xFF));
        payload.append(static_cast<char>(ir & 0xFF));
        payload.append(static_cast<char>((ir >> 8) & 0xFF));
    }

    processPpgPayload(payload);
}

void AlgorithmBridge::resetHrvStats()
{
    m_hrSum = 0.0;
    m_spo2Sum = 0.0;
    m_hrvCount = 0;
    m_avgHR = 0.0;
    m_avgSpO2 = 0.0;
    emit hrvUpdated();
}

void AlgorithmBridge::loadDemoData()
{
    // Simulate 10 demo samples with realistic HR/SpO2 values
    const double demoHR[] = {72, 75, 68, 80, 71, 77, 65, 73, 79, 74};
    const double demoSpO2[] = {97.5, 98.2, 96.8, 97.1, 98.5, 97.3, 96.5, 98.0, 97.8, 97.6};

    m_hrvCount = 10;
    m_hrSum = 0.0;
    m_spo2Sum = 0.0;
    for (int i = 0; i < 10; i++) {
        m_hrSum += demoHR[i];
        m_spo2Sum += demoSpO2[i];
    }
    m_avgHR = m_hrSum / m_hrvCount;
    m_avgSpO2 = m_spo2Sum / m_hrvCount;
    emit hrvUpdated();
}
