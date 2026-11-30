cmake_minimum_required(VERSION 3.16)

project(rt3ui VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.4 is what Raspberry Pi OS Bookworm ships; keep to APIs available there.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup()

qt_add_executable(rt3ui
    src/main.cpp
    src/keyinput.cpp
    src/carstate.cpp
    src/selftest.cpp
    src/rt3.h
)

set_source_files_properties(qml/Theme.qml qml/Audio.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(rt3ui
    URI Rt3Ui
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/Audio.qml
        qml/components/Kb.qml
        qml/components/StatusBar.qml
        qml/components/HintBar.qml
        qml/components/Card.qml
        qml/components/ScreenBase.qml
        qml/components/PopupLayer.qml
        qml/components/FanBars.qml
        qml/components/PdcView.qml
        qml/components/Icon.qml
        qml/screens/HomeScreen.qml
        qml/screens/VehicleScreen.qml
        qml/screens/ClimateScreen.qml
        qml/screens/SettingsScreen.qml
        qml/screens/PlaceholderScreen.qml
        qml/screens/ParkingOverlay.qml
        qml/screens/AudioScreen.qml
        qml/screens/SoundScreen.qml
)

# The generated QML type registration includes the headers by name.
target_include_directories(rt3ui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(rt3ui PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)

install(TARGETS rt3ui RUNTIME DESTINATION bin)
