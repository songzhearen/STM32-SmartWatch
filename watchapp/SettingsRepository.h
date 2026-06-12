#ifndef SETTINGSREPOSITORY_H
#define SETTINGSREPOSITORY_H

#include <QObject>
#include <QString>

class SettingsRepository : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString userName READ userName WRITE setUserName NOTIFY userNameChanged)
    Q_PROPERTY(bool userGender READ userGender WRITE setUserGender NOTIFY userGenderChanged)
    Q_PROPERTY(int userAge READ userAge WRITE setUserAge NOTIFY userAgeChanged)
    Q_PROPERTY(int stepLength READ stepLength WRITE setStepLength NOTIFY stepLengthChanged)
    Q_PROPERTY(bool isProfileComplete READ isProfileComplete NOTIFY profileCompletedChanged)

public:
    explicit SettingsRepository(QObject *parent = nullptr);

    QString userName() const;
    Q_INVOKABLE void setUserName(const QString &name);

    bool userGender() const;
    Q_INVOKABLE void setUserGender(bool isMale);

    int userAge() const;
    Q_INVOKABLE void setUserAge(int age);

    int stepLength() const;
    Q_INVOKABLE void setStepLength(int centimeters);

    bool isProfileComplete() const;

signals:
    void userNameChanged();
    void userGenderChanged();
    void userAgeChanged();
    void stepLengthChanged();
    void profileCompletedChanged();

private:
    void loadFromSettings();
    void saveToSettings();

    QString m_userName;
    bool m_userGender = true;
    int m_userAge = 0;
    int m_stepLength = 0;
};

#endif // SETTINGSREPOSITORY_H
