cmake_minimum_required(VERSION 3.16)

project(rt3ui VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.4 is what Raspberry Pi OS Bookworm ships; keep to APIs available there.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Multimedia DBus Network WebSockets SerialPort Test)

qt_standard_project_setup()

# Phone over Bluetooth, shared by the app and its tests.
qt_add_library(rt3phone STATIC
    src/phone/vcard.cpp
    src/phone/phonebackend.cpp
    src/phone/mockphone.cpp
    src/phone/bluezphone.cpp
    src/phone/btagent.cpp
    src/phone/dbustypes.cpp
)
target_include_directories(rt3phone PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(rt3phone PUBLIC Qt6::Core Qt6::DBus)

# Sound processing control (CamillaDSP), shared by the app and its tests.
qt_add_library(rt3audio STATIC
    src/audio/dspcontrol.cpp
)
target_include_directories(rt3audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(rt3audio PUBLIC Qt6::Core Qt6::WebSockets)

# FM radio: TEF6686 tuner over I2C, RDS, seek and station list.
qt_add_library(rt3radio STATIC
    src/radio/tef6686.cpp
    src/radio/radio.cpp
)
target_include_directories(rt3radio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(rt3radio PUBLIC Qt6::Core)

# Wireless Android Auto: Bluetooth start-up exchange and the Wi-Fi port.
qt_add_library(rt3aa STATIC
    src/aa/androidauto.cpp
)
target_include_directories(rt3aa PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(rt3aa PUBLIC Qt6::Core Qt6::DBus Qt6::Network Qt6::Multimedia)

# Android Auto itself (picture, sound, controls) with aasdk and GStreamer, when
# both are there; otherwise the app still builds, with the start-up part only.
# aasdk installed elsewhere: -DCMAKE_PREFIX_PATH=/path/to/aasdk-install
find_package(Boost QUIET COMPONENTS system log log_setup)
find_package(aap_protobuf CONFIG QUIET)
find_package(aasdk CONFIG QUIET)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(GST IMPORTED_TARGET gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0)
endif()
if(aasdk_FOUND AND GST_FOUND)
    message(STATUS "Android Auto projection: on (aasdk, GStreamer)")
    qt_add_library(rt3aaproj STATIC
        src/aa/projection/h264decoder.cpp
        src/aa/projection/aasession.cpp
        src/aa/projection/aaprojection.cpp
    )
    target_link_libraries(rt3aaproj PUBLIC rt3aa Qt6::Multimedia PkgConfig::GST AASDK::aasdk)
else()
    message(STATUS "Android Auto projection: off (needs aasdk and GStreamer development files)")
endif()

qt_add_executable(rt3ui
    src/main.cpp
    src/keyinput.cpp
    src/carstate.cpp
    src/power.cpp
    src/selftest.cpp
    src/speech.cpp
    src/hw/gpioinput.cpp
    src/hw/keypadlink.cpp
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
        qml/components/Backdrop.qml
        qml/components/ClimateBar.qml
        qml/components/SideTabs.qml
        qml/components/TripCard.qml
        qml/components/HintBar.qml
        qml/components/Card.qml
        qml/components/ScreenBase.qml
        qml/components/PopupLayer.qml
        qml/components/FanBars.qml
        qml/components/PdcView.qml
        qml/components/Splash.qml
        qml/components/ClimateView.qml
        qml/components/climatescene.js
        qml/components/Icon.qml
        qml/screens/HomeScreen.qml
        qml/screens/VehicleScreen.qml
        qml/screens/ClimateScreen.qml
        qml/screens/SettingsScreen.qml
        qml/screens/PlaceholderScreen.qml
        qml/screens/ParkingOverlay.qml
        qml/screens/AudioScreen.qml
        qml/screens/SoundScreen.qml
        qml/screens/PhoneScreen.qml
        qml/screens/MessagesScreen.qml
        qml/components/CallOverlay.qml
        qml/components/CameraView.qml
        qml/screens/AndroidAutoScreen.qml
        qml/components/pdcarcs.js
    RESOURCES
        qml/images/pdc-car.png
        qml/images/home-car.png
)

# The generated QML type registration includes the headers by name; the keypad
# protocol is shared with the microcontroller firmware.
target_include_directories(rt3ui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/../firmware/keypad)

if(TARGET rt3aaproj)
    target_link_libraries(rt3ui PRIVATE rt3aaproj)
    target_compile_definitions(rt3ui PRIVATE RT3_HAVE_AASDK)
endif()
target_link_libraries(rt3ui PRIVATE rt3phone rt3audio rt3radio rt3aa Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Multimedia Qt6::SerialPort)

# Unit tests: ctest --test-dir <build>
enable_testing()
qt_add_executable(tst_vcard tests/tst_vcard.cpp)
target_link_libraries(tst_vcard PRIVATE rt3phone Qt6::Test)
add_test(NAME vcard COMMAND tst_vcard)
qt_add_executable(tst_dsp tests/tst_dsp.cpp)
target_link_libraries(tst_dsp PRIVATE rt3audio Qt6::Test)
add_test(NAME dsp COMMAND tst_dsp)
qt_add_executable(tst_radio tests/tst_radio.cpp)
target_link_libraries(tst_radio PRIVATE rt3radio Qt6::Test)
add_test(NAME radio COMMAND tst_radio)
qt_add_executable(tst_power tests/tst_power.cpp src/carstate.cpp src/power.cpp)
target_include_directories(tst_power PRIVATE src)
target_link_libraries(tst_power PRIVATE Qt6::Core Qt6::Test)
add_test(NAME power COMMAND tst_power)
qt_add_executable(tst_aa tests/tst_aa.cpp)
target_link_libraries(tst_aa PRIVATE rt3aa Qt6::Test)
add_test(NAME android-auto COMMAND tst_aa)
if(TARGET rt3aaproj)
    qt_add_executable(tst_aaproj tests/tst_aaproj.cpp)
    target_link_libraries(tst_aaproj PRIVATE rt3aaproj Qt6::Test)
    add_test(NAME android-auto-projection COMMAND tst_aaproj)
endif()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME tef-patch-tool COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_tef_patch.py)
    add_test(NAME can-tools COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_can_tools.py)
    add_test(NAME splash-prep COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_splash_prep.py)
endif()

# Keypad firmware: its core and the whole sketch, simulated on the PC
add_executable(test_keypad ../firmware/keypad/test/test_keypad.cpp)
target_include_directories(test_keypad PRIVATE ../firmware/keypad)
add_test(NAME keypad-core COMMAND test_keypad)
add_executable(test_keypad_sketch ../firmware/keypad/test/test_sketch.cpp)
target_include_directories(test_keypad_sketch PRIVATE ../firmware/keypad)
add_test(NAME keypad-sketch COMMAND test_keypad_sketch)
# The real AVR builds of the keypad firmware (ATmega32U4, ATmega328P), run in the simavr simulator
# (when avr-gcc, the Arduino AVR core and simavr are installed).
find_program(AVR_GXX avr-g++)
find_library(SIMAVR_LIB simavr)
find_library(ELF_LIB elf)
if(AVR_GXX AND SIMAVR_LIB AND ELF_LIB AND EXISTS /usr/share/arduino/hardware/arduino/avr/cores/arduino)
    add_executable(test_keypad_avr ../firmware/keypad/test/test_avr.cpp)
    target_include_directories(test_keypad_avr PRIVATE ../firmware/keypad)
    target_link_libraries(test_keypad_avr PRIVATE ${SIMAVR_LIB} ${ELF_LIB})
    foreach(mcu atmega32u4 atmega328p)
        add_test(NAME keypad-${mcu} COMMAND sh -c
            "sh ${CMAKE_CURRENT_SOURCE_DIR}/../firmware/keypad/build_avr.sh ${CMAKE_CURRENT_BINARY_DIR}/avr-${mcu} ${mcu} > /dev/null && $<TARGET_FILE:test_keypad_avr> ${CMAKE_CURRENT_BINARY_DIR}/avr-${mcu}/keypad.elf ${mcu}")
    endforeach()
endif()

install(TARGETS rt3ui RUNTIME DESTINATION bin)
