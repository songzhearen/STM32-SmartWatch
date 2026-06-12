#include "AlarmService.h"

namespace {
const char kAlarmGroup[] = "alarm";
const char kHasAlarmKey[] = "hasAlarm";
const char kHourKey[] = "hour";
const char kMinuteKey[] = "minute";
const char kDaysKey[] = "days";
}

AlarmService::AlarmService(QObject *parent)
    : QObject(parent),
      m_hasAlarm(false),
      m_alarmHour(7),
      m_alarmMinute(0),
      m_alarmDays(0x7F) // Everyday by default
{
    loadFromSettings();
}

bool AlarmService::hasAlarm() const
{
    return m_hasAlarm;
}

int AlarmService::alarmHour() const
{
    return m_alarmHour;
}

int AlarmService::alarmMinute() const
{
    return m_alarmMinute;
}

int AlarmService::alarmDays() const
{
    return m_alarmDays;
}

void AlarmService::setAlarm(int hour, int minute)
{
    setAlarmWithDays(hour, minute, m_alarmDays);
}

void AlarmService::setAlarmWithDays(int hour, int minute, int dayFlags)
{
    if (m_hasAlarm && m_alarmHour == hour && m_alarmMinute == minute && m_alarmDays == dayFlags) {
        return;
    }

    m_hasAlarm = true;
    m_alarmHour = hour;
    m_alarmMinute = minute;
    m_alarmDays = dayFlags;
    saveToSettings();
    emit alarmChanged();
    emit sendAlarmRequested(hour, minute, 1);
}

void AlarmService::clearAlarm()
{
    if (!m_hasAlarm) {
        return;
    }

    m_hasAlarm = false;
    saveToSettings();
    emit alarmChanged();
    emit sendAlarmRequested(0, 0, 0);
}

void AlarmService::loadFromSettings()
{
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kAlarmGroup));
    m_hasAlarm = settings.value(QString::fromLatin1(kHasAlarmKey), false).toBool();
    m_alarmHour = settings.value(QString::fromLatin1(kHourKey), 7).toInt();
    m_alarmMinute = settings.value(QString::fromLatin1(kMinuteKey), 0).toInt();
    m_alarmDays = settings.value(QString::fromLatin1(kDaysKey), 0x7F).toInt();
    settings.endGroup();
}

void AlarmService::saveToSettings()
{
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kAlarmGroup));
    settings.setValue(QString::fromLatin1(kHasAlarmKey), m_hasAlarm);
    settings.setValue(QString::fromLatin1(kHourKey), m_alarmHour);
    settings.setValue(QString::fromLatin1(kMinuteKey), m_alarmMinute);
    settings.setValue(QString::fromLatin1(kDaysKey), m_alarmDays);
    settings.endGroup();
}
