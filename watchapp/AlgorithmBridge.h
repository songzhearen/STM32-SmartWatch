#ifndef ALGORITHMBRIDGE_H
#define ALGORITHMBRIDGE_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

class AlgorithmBridge : public QObject
{
    Q_OBJECT

    Q_PROPERTY(double averageHeartRate READ averageHeartRate NOTIFY hrvUpdated)
    Q_PROPERTY(double averageSpO2 READ averageSpO2 NOTIFY hrvUpdated)
    Q_PROPERTY(int hrvSampleCount READ hrvSampleCount NOTIFY hrvUpdated)

public:
    explicit AlgorithmBridge(QObject *parent = nullptr);
    ~AlgorithmBridge();

    Q_INVOKABLE void setProfile(bool isMale, int age);

    double averageHeartRate() const { return m_avgHR; }
    double averageSpO2() const { return m_avgSpO2; }
    int hrvSampleCount() const { return m_hrvCount; }

    Q_INVOKABLE void resetHrvStats();
    Q_INVOKABLE void loadDemoData();

public slots:
    void processPpgPayload(const QByteArray &payload);

    void processPpgSamples(const QVector<int> &redSamples,
                           const QVector<int> &irSamples);

signals:
    void healthMetricsUpdated(int heartRate, int spO2, int healthIndex);
    void healthMetricsUpdatedPrecise(int heartRate, double spO2, int healthIndex);
    void waveformDataReady(const QVector<double> &irData, const QVector<double> &redData);
    void hrvUpdated();
    void processingFailed(const QString &message);

private:
    bool m_isMale = true;
    int m_age = 30;
    double m_previousSpO2 = 0.0;
    bool m_algorithmInitialized = false;

    // HRV running stats
    double m_hrSum = 0.0;
    double m_spo2Sum = 0.0;
    int m_hrvCount = 0;
    double m_avgHR = 0.0;
    double m_avgSpO2 = 0.0;

    void ensureInitialized();
};

#endif // ALGORITHMBRIDGE_H
