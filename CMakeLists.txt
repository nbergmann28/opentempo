cmake_minimum_required(VERSION 3.20.0)

set(CODECHECKER_ANALYZE_OPTS
    "--config;${CMAKE_SOURCE_DIR}/codechecker/codechecker.yml;"
    "--skip;${CMAKE_SOURCE_DIR}/codechecker/skip.codechecker"
    CACHE STRING "Code checker options")

# Wi-Fi credentials for development, not under version control
set(LOCAL_WIFI_CONF ${CMAKE_CURRENT_SOURCE_DIR}/wifi.local.conf)
if(EXISTS ${LOCAL_WIFI_CONF})
    list(APPEND EXTRA_CONF_FILE ${LOCAL_WIFI_CONF})
endif()

# Find and load the Zephyr build system package
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

# Define your project name
project(open_tempo)

# Target the application source code files
target_sources(app PRIVATE
    src/main.cpp
    src/GuiClock.cpp
    src/Threads.cpp

    src/Net/TimeApi.cpp
    src/Net/TimeSync.cpp

    src/Gui/GuiThread.cpp
    src/Gui/ScreenManager.cpp
    src/Gui/Screens/HomeScreen.cpp
    src/Gui/Screens/Birthday.cpp
    src/Gui/Screens/Flashlight.cpp
    src/Gui/Screens/WifiSetup.cpp

    # Generated
    src/Gui/Generated/lv_font_roboto_mono_30.c
    src/Gui/Assets/HappyBirthday.c
)

# Root certificates for timeapi.io
foreach(certificate UserTrustRsa SectigoRootR46)
    generate_inc_file_for_target(app
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Net/Certs/${certificate}.der
        ${ZEPHYR_BINARY_DIR}/include/generated/${certificate}.der.inc)
endforeach()
