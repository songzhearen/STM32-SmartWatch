#include "WatchDataManager.h"

WatchDataManager::WatchDataManager(QObject *parent) : QObject(parent) {
}

int WatchDataManager::battery() const {
    return m_battery;
}

void WatchDataManager::setBattery(int level) {
    if (m_battery != level) {
        m_battery = level;
        emit batteryChanged();
    }
}

bool WatchDataManager::isConnected() const {
    return m_isConnected;
}

void WatchDataManager::setIsConnected(bool status) {
    if (m_isConnected != status) {
        m_isConnected = status;
        emit connectionStatusChanged();
    }
}

void WatchDataManager::setStepCount(int steps) {
    if (m_stepCount != steps) {
        m_stepCount = steps;
        emit stepCountChanged();
        updateDistance();
    }
}

void WatchDataManager::setStepLength(int centimeters) {
    if (m_stepLength != centimeters) {
        m_stepLength = centimeters;
        updateDistance();
    }
}

void WatchDataManager::updateDistance() {
    // distance (km) = stepCount * stepLength(cm) / 100000
    const double dist = static_cast<double>(m_stepCount) * m_stepLength / 100000.0;
    if (!qFuzzyCompare(m_distanceKm, dist)) {
        m_distanceKm = dist;
        emit distanceKmChanged();
    }
}

void WatchDataManager::onHealthMetricsUpdated(int heartRate, int spO2, int healthIndex)
{
    setHeartRate(heartRate);
    setSpO2(spO2);
    setSpO2Precise(static_cast<double>(spO2));
    setHealthIndex(healthIndex);
}

void WatchDataManager::onHealthMetricsUpdatedPrecise(int heartRate, double spO2, int healthIndex)
{
    setHeartRate(heartRate);
    setSpO2(static_cast<int>(spO2));
    setSpO2Precise(spO2);
    setHealthIndex(healthIndex);
}

void WatchDataManager::onConnectionStateChanged(bool connected)
{
    setIsConnected(connected);
}

void WatchDataManager::onWatchDataReady(int battery, int stepCount)
{
    setBattery(battery);
    setStepCount(stepCount);
}
