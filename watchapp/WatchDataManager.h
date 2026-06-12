#ifndef WATCHDATAMANAGER_H
#define WATCHDATAMANAGER_H

#include <QObject>
#include <QString>
#include <QVector>

class WatchDataManager : public QObject {
    Q_OBJECT
    // 使用 Q_PROPERTY 将 STM32 数据暴露给 QML 前端，状态改变时触发 NOTIFY 信号
    Q_PROPERTY(int heartRate READ heartRate WRITE setHeartRate NOTIFY heartRateChanged)
    Q_PROPERTY(int spO2 READ spO2 WRITE setSpO2 NOTIFY spO2Changed)
    Q_PROPERTY(double spO2Precise READ spO2Precise WRITE setSpO2Precise NOTIFY spO2PreciseChanged)
    Q_PROPERTY(int battery READ battery WRITE setBattery NOTIFY batteryChanged)
    Q_PROPERTY(int stepCount READ stepCount WRITE setStepCount NOTIFY stepCountChanged)
    Q_PROPERTY(double distanceKm READ distanceKm NOTIFY distanceKmChanged)
    Q_PROPERTY(int healthIndex READ healthIndex WRITE setHealthIndex NOTIFY healthIndexChanged)
    Q_PROPERTY(bool isConnected READ isConnected WRITE setIsConnected NOTIFY connectionStatusChanged)

public:
    explicit WatchDataManager(QObject *parent = nullptr);

    int heartRate() const { return m_heartRate; }
    void setHeartRate(int hr) {
        if (m_heartRate != hr) {
            m_heartRate = hr;
            emit heartRateChanged();
        }
    }

    int spO2() const { return m_spO2; }
    void setSpO2(int spo2) {
        if (m_spO2 != spo2) {
            m_spO2 = spo2;
            emit spO2Changed();
        }
    }

    double spO2Precise() const { return m_spO2Precise; }
    void setSpO2Precise(double spo2) {
        if (!qFuzzyCompare(m_spO2Precise, spo2)) {
            m_spO2Precise = spo2;
            emit spO2PreciseChanged();
        }
    }

    int healthIndex() const { return m_healthIndex; }
    void setHealthIndex(int index) {
        if (m_healthIndex != index) {
            m_healthIndex = index;
            emit healthIndexChanged();
        }
    }

    int stepCount() const { return m_stepCount; }
    void setStepCount(int steps);

    double distanceKm() const { return m_distanceKm; }

    void setStepLength(int centimeters);

    int battery() const;
    void setBattery(int level);
    bool isConnected() const;
    void setIsConnected(bool status);

public slots:
    void onHealthMetricsUpdated(int heartRate, int spO2, int healthIndex);
    void onHealthMetricsUpdatedPrecise(int heartRate, double spO2, int healthIndex);
    void onConnectionStateChanged(bool connected);
    void onWatchDataReady(int battery, int stepCount);

signals:
    void heartRateChanged();
    void spO2Changed();
    void spO2PreciseChanged();
    void batteryChanged();
    void stepCountChanged();
    void distanceKmChanged();
    void healthIndexChanged();
    void connectionStatusChanged();

private:
    int m_heartRate = 75;
    int m_spO2 = 98;
    double m_spO2Precise = 97.5;
    int m_battery = 100;
    int m_stepCount = 0;
    double m_distanceKm = 0.0;
    int m_stepLength = 70; // 默认 70cm
    int m_healthIndex = 0;
    bool m_isConnected = false;

    void updateDistance();
};

#endif // WATCHDATAMANAGER_H
