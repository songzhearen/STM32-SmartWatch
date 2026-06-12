#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QDebug>
#include "WatchDataManager.h"
#include "AlgorithmBridge.h"
#include "AlarmService.h"
#include "BluetoothService.h"
#include "SettingsRepository.h"

#ifdef Q_OS_ANDROID
#include <QPermissions>
#endif

int main(int argc, char *argv[])
{
   #if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QGuiApplication app(argc, argv);

    // Android runtime permission request
#ifdef Q_OS_ANDROID
    {
        QBluetoothPermission bluetoothPermission;
        bluetoothPermission.setCommunicationModes(QBluetoothPermission::Access);
        QLocationPermission locationPermission;
        locationPermission.setAccuracy(QLocationPermission::Precise);

        if (app.checkPermission(bluetoothPermission) != Qt::PermissionStatus::Granted) {
            app.requestPermission(bluetoothPermission, [](const QPermission &){});
        }
        if (app.checkPermission(locationPermission) != Qt::PermissionStatus::Granted) {
            app.requestPermission(locationPermission, [](const QPermission &){});
        }
    }
#endif

    // 1. Phase 3: Service composition with full PPG + Alarm integration
    WatchDataManager watchDataManager;
    BluetoothService bluetoothService;
    AlgorithmBridge algorithmBridge;
    SettingsRepository settingsRepository;
    AlarmService alarmService;

    algorithmBridge.setProfile(settingsRepository.userGender(), settingsRepository.userAge());

    // Connect settings to BluetoothService for real NAME/TIME packets
    bluetoothService.setSettingsRepository(&settingsRepository);

    // When profile changes, update algorithm profile
    QObject::connect(&settingsRepository, &SettingsRepository::userGenderChanged,
                     [&algorithmBridge, &settingsRepository]() {
                         algorithmBridge.setProfile(settingsRepository.userGender(), settingsRepository.userAge());
                     });
    QObject::connect(&settingsRepository, &SettingsRepository::userAgeChanged,
                     [&algorithmBridge, &settingsRepository]() {
                         algorithmBridge.setProfile(settingsRepository.userGender(), settingsRepository.userAge());
                     });
    QObject::connect(&settingsRepository, &SettingsRepository::stepLengthChanged,
                     [&watchDataManager, &settingsRepository]() {
                         watchDataManager.setStepLength(settingsRepository.stepLength());
                     });

    // Initialize step length from saved settings
    if (settingsRepository.stepLength() > 0) {
        watchDataManager.setStepLength(settingsRepository.stepLength());
    }

    // Load demo data for UI showcase
    algorithmBridge.loadDemoData();

    // 2. Connect Bluetooth service to data manager
    QObject::connect(&bluetoothService, &BluetoothService::connectionEstablished,
                     [&watchDataManager]() {
                         watchDataManager.setIsConnected(true);
                     });
    
    QObject::connect(&bluetoothService, &BluetoothService::disconnected,
                     [&watchDataManager]() {
                         watchDataManager.setIsConnected(false);
                     });

    // PPG payload → Algorithm processing
    QObject::connect(&bluetoothService, &BluetoothService::ppgPayloadReady,
                     &algorithmBridge, &AlgorithmBridge::processPpgPayload);

    // Algorithm results → WatchDataManager (HR, SpO2, healthIndex)
    QObject::connect(&algorithmBridge, &AlgorithmBridge::healthMetricsUpdated,
                     &watchDataManager, &WatchDataManager::onHealthMetricsUpdated);

    // Precise SpO2 for display
    QObject::connect(&algorithmBridge, &AlgorithmBridge::healthMetricsUpdatedPrecise,
                     &watchDataManager, &WatchDataManager::onHealthMetricsUpdatedPrecise);

    // Algorithm results → BluetoothService (sends health packet back to watch)
    QObject::connect(&algorithmBridge, &AlgorithmBridge::healthMetricsUpdated,
                     &bluetoothService, &BluetoothService::onHealthMetricsUpdated);

    // Watch data (battery, stepCount) from Bluetooth frames
    QObject::connect(&bluetoothService, &BluetoothService::watchDataReady,
                     &watchDataManager, &WatchDataManager::onWatchDataReady);

    // Alarm integration: AlarmService → BluetoothService (send alarm packet)
    QObject::connect(&alarmService, &AlarmService::sendAlarmRequested,
                     [&bluetoothService, &alarmService](int hour, int minute, int enabled) {
                         if (enabled) {
                             bluetoothService.sendAlarmPacketWithDays(hour, minute, enabled, alarmService.alarmDays());
                         } else {
                             bluetoothService.sendAlarmPacket(hour, minute, enabled);
                         }
                     });

    // Error logging
    QObject::connect(&algorithmBridge, &AlgorithmBridge::processingFailed,
                     [](const QString &message) {
                         qWarning() << message;
                     });

    // 3. Setup QML context
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("watchData", &watchDataManager);
    engine.rootContext()->setContextProperty("bluetoothService", &bluetoothService);
    engine.rootContext()->setContextProperty("settingsRepository", &settingsRepository);
    engine.rootContext()->setContextProperty("alarmService", &alarmService);
    engine.rootContext()->setContextProperty("algorithmBridge", &algorithmBridge);

    // 4. Load QML from the generated module resource path.
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [](QObject *obj, const QUrl &) {
        if (!obj)
            QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);
    engine.loadFromModule(QStringLiteral("watchandroidappQT"), QStringLiteral("Main"));

    return app.exec();
}
