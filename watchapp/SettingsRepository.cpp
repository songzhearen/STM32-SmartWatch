#include "SettingsRepository.h"

#include <QSettings>

namespace {
const char kSettingsGroup[] = "profile";
const char kNameKey[] = "name";
const char kGenderKey[] = "gender";
const char kAgeKey[] = "age";
const char kStepLengthKey[] = "stepLength";
}

SettingsRepository::SettingsRepository(QObject *parent)
    : QObject(parent)
{
    loadFromSettings();
}

QString SettingsRepository::userName() const
{
    return m_userName;
}

void SettingsRepository::setUserName(const QString &name)
{
    if (m_userName == name) return;
    m_userName = name;
    saveToSettings();
    emit userNameChanged();
    emit profileCompletedChanged();
}

bool SettingsRepository::userGender() const
{
    return m_userGender;
}

void SettingsRepository::setUserGender(bool isMale)
{
    if (m_userGender == isMale) return;
    m_userGender = isMale;
    saveToSettings();
    emit userGenderChanged();
    emit profileCompletedChanged();
}

int SettingsRepository::userAge() const
{
    return m_userAge;
}

void SettingsRepository::setUserAge(int age)
{
    if (m_userAge == age) return;
    m_userAge = age;
    saveToSettings();
    emit userAgeChanged();
    emit profileCompletedChanged();
}

int SettingsRepository::stepLength() const
{
    return m_stepLength;
}

void SettingsRepository::setStepLength(int centimeters)
{
    if (m_stepLength == centimeters) return;
    m_stepLength = centimeters;
    saveToSettings();
    emit stepLengthChanged();
    emit profileCompletedChanged();
}

bool SettingsRepository::isProfileComplete() const
{
    return !m_userName.isEmpty() && m_userAge > 0 && m_stepLength > 0;
}

void SettingsRepository::loadFromSettings()
{
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kSettingsGroup));
    m_userName = settings.value(QString::fromLatin1(kNameKey), QString()).toString();
    m_userGender = settings.value(QString::fromLatin1(kGenderKey), true).toBool();
    m_userAge = settings.value(QString::fromLatin1(kAgeKey), 0).toInt();
    m_stepLength = settings.value(QString::fromLatin1(kStepLengthKey), 0).toInt();
    settings.endGroup();
}

void SettingsRepository::saveToSettings()
{
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kSettingsGroup));
    settings.setValue(QString::fromLatin1(kNameKey), m_userName);
    settings.setValue(QString::fromLatin1(kGenderKey), m_userGender);
    settings.setValue(QString::fromLatin1(kAgeKey), m_userAge);
    settings.setValue(QString::fromLatin1(kStepLengthKey), m_stepLength);
    settings.endGroup();
}
