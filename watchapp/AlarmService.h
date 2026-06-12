#ifndef ALARMSERVICE_H
#define ALARMSERVICE_H

#include <QObject>
#include <QSettings>

class AlarmService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool hasAlarm READ hasAlarm NOTIFY alarmChanged)
    Q_PROPERTY(int alarmHour READ alarmHour NOTIFY alarmChanged)
    Q_PROPERTY(int alarmMinute READ alarmMinute NOTIFY alarmChanged)
    Q_PROPERTY(int alarmDays READ alarmDays NOTIFY alarmChanged)

public:
    explicit AlarmService(QObject *parent = nullptr);

    bool hasAlarm() const;
    int alarmHour() const;
    int alarmMinute() const;
    int alarmDays() const;

    Q_INVOKABLE void setAlarm(int hour, int minute);
    Q_INVOKABLE void setAlarmWithDays(int hour, int minute, int dayFlags);
    Q_INVOKABLE void clearAlarm();

signals:
    void alarmChanged();
    void sendAlarmRequested(int hour, int minute, int enabled);

private:
    void loadFromSettings();
    void saveToSettings();

    bool m_hasAlarm;
    int m_alarmHour;
    int m_alarmMinute;
    int m_alarmDays; // bitmask: bit0=Sun, bit1=Mon, ..., bit6=Sat (0x7F = everyday)
};

#endif // ALARMSERVICE_H
