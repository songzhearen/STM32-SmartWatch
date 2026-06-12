cmake_minimum_required(VERSION 3.16)

project(watchandroidappQT VERSION 0.1 LANGUAGES CXX)

# NOTE: GCC 8.1.0 is incompatible with Qt 6.9.3
# Recommended build environments:
# - Qt Creator with Qt 6.9.3 (auto-configured)
# - MinGW with GCC 13+ (install mingw-w64-x86_64-gcc-13.x.x)  
# - Qt for Android (if targeting Android)
# - MSVC 2022 (if available)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Bluetooth)

qt_standard_project_setup(REQUIRES 6.8)

# PPG algorithm library sources (MATLAB Coder generated)
file(GLOB PPG_SOURCES CONFIGURE_DEPENDS "ppg/*.cpp")
file(GLOB PPG_HEADERS CONFIGURE_DEPENDS "ppg/*.h")

qt_add_executable(appwatchandroidappQT
    main.cpp
    WatchDataManager.h
    WatchDataManager.cpp
    BluetoothService.h
    BluetoothService.cpp
    BluetoothProtocolBridge.h
    BluetoothProtocolBridge.cpp
    ProtocolParser.h
    ProtocolParser.cpp
    ProtocolCodec.h
    ProtocolCodec.cpp
    AlgorithmBridge.h
    AlgorithmBridge.cpp
    SettingsRepository.h
    SettingsRepository.cpp
    AlarmService.h
    AlarmService.cpp
    resources/watch_resources.qrc
    ${PPG_SOURCES}
    ${PPG_HEADERS}
)

qt_add_qml_module(appwatchandroidappQT
    URI watchandroidappQT
    VERSION 1.0
    QML_FILES
        Main.qml
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appwatchandroidappQT PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appwatchandroidappQT
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

# Android platform configuration
if(ANDROID)
    set_target_properties(appwatchandroidappQT PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_BUILD_ALL_ABIS ON
    )
endif()

target_include_directories(appwatchandroidappQT
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ppg
)

target_link_libraries(appwatchandroidappQT
    PRIVATE Qt6::Quick Qt6::Bluetooth
)

include(GNUInstallDirs)
install(TARGETS appwatchandroidappQT
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
