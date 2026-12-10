cmake_minimum_required(VERSION 3.21)
project(riserbot-desktop VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Singleton.h, Palette.js, the icon table and the fonts are shared with the Pi UI through a git submodule
set(RB_UI_COMMON ${CMAKE_CURRENT_SOURCE_DIR}/external/ui-common)
if(NOT EXISTS ${RB_UI_COMMON}/src/Singleton.h)
    message(FATAL_ERROR "external/ui-common is missing. Run: git submodule update --init")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network WebSockets)
qt_standard_project_setup(REQUIRES 6.5)

add_compile_definitions(RISERBOT_VERSION="${PROJECT_VERSION}")

# agent-core: protocol and connection, no platform APIs
qt_add_library(agentcore STATIC
    agent-core/AgentClient.cpp
    agent-core/AgentClient.h
    agent-core/AgentController.cpp
    agent-core/AgentController.h
    agent-core/KeyCombo.cpp
    agent-core/KeyCombo.h
    agent-core/LauncherModel.cpp
    agent-core/LauncherModel.h
    agent-core/LauncherStore.cpp
    agent-core/LauncherStore.h
    platform/ISystemInfo.h
    platform/IControl.h
    platform/IAppLauncher.h
)
target_include_directories(agentcore PUBLIC agent-core platform)
target_link_libraries(agentcore PUBLIC Qt6::Core PRIVATE Qt6::Network Qt6::WebSockets)

# Fake riserbotd agent channel, shared by the tests and the manual tool
qt_add_library(fakeagent STATIC
    tools/fake-agent-server/FakeAgentServer.cpp
    tools/fake-agent-server/FakeAgentServer.h
)
target_include_directories(fakeagent PUBLIC tools/fake-agent-server)
target_link_libraries(fakeagent PUBLIC Qt6::Core PRIVATE Qt6::Network Qt6::WebSockets)

qt_add_executable(fake-agent-server tools/fake-agent-server/main.cpp)
target_link_libraries(fake-agent-server PRIVATE fakeagent)

if(WIN32)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Widgets LinguistTools)

    # Windows sampling: PDH for the GPU engine counter, IP Helper for network counters (CPU uses GetSystemTimes)
    qt_add_library(platformwin STATIC
        platform-win/WinSystemInfo.cpp
        platform-win/WinSystemInfo.h
        platform-win/WinControl.cpp
        platform-win/WinControl.h
        platform-win/WinAppLauncher.cpp
        platform-win/WinAppLauncher.h
        platform/ISystemInfo.h
        platform/IControl.h
        platform/IAppLauncher.h
    )
    target_include_directories(platformwin PUBLIC platform-win platform)
    # WinAppLauncher: ShellExecuteExW (shell32), URI handler lookup in the registry (advapi32)
    # WinControl: Core Audio (ole32), DDC/CI brightness (dxva2), power (powrprof, advapi32), SendInput (user32)
    target_link_libraries(platformwin PUBLIC Qt6::Core pdh iphlpapi ole32 oleaut32 dxva2 powrprof advapi32 user32 shell32)

    # Desktop GUI. The view models use Singleton.h from ui-common; Palette.js is shared, not copied.
    # Widgets is used only for QSystemTrayIcon / QMenu (QApplication is needed for them).
    qt_add_executable(riserbot-desktop
        app/main.cpp
        app/Fonts.h
        app/Fonts.cpp
        app/SingleInstance.h
        app/SingleInstance.cpp
        app/TrayIcon.h
        app/TrayIcon.cpp
    )
    set_target_properties(riserbot-desktop PROPERTIES WIN32_EXECUTABLE TRUE)
    target_include_directories(riserbot-desktop PRIVATE app ${RB_UI_COMMON}/src)

    # Palette.js is a plain resource (not a QML file): it sits outside this folder, so it is not compiled
    # as QML. Its alias puts it next to Main.qml, so `import "Palette.js"` resolves.
    set(RB_APP_PALETTE ${RB_UI_COMMON}/qml/Palette.js)
    set_source_files_properties(${RB_APP_PALETTE} PROPERTIES QT_RESOURCE_ALIAS Palette.js)

    # Fonts and the icon table are embedded from external/ui-common (not copied here); aliases put them at the module root.
    # Fonts.cpp loads the .ttf files by these names. Licence texts are embedded alongside them.
    set(RB_UI_FONTS ${RB_UI_COMMON}/fonts)
    set(RB_APP_ICONS ${RB_UI_COMMON}/qml/IconGlyphs.js)
    set(RB_APP_RES
        ${RB_APP_PALETTE}
        ${RB_UI_FONTS}/GoogleSansFlex.ttf
        ${RB_UI_FONTS}/MaterialSymbolsRounded.ttf
        ${RB_UI_FONTS}/licenses/GoogleSansFlex_OFL.txt
        ${RB_UI_FONTS}/licenses/MaterialSymbols_Apache2_LICENSE.txt
        ${RB_APP_ICONS})
    set_source_files_properties(${RB_UI_FONTS}/GoogleSansFlex.ttf PROPERTIES QT_RESOURCE_ALIAS GoogleSansFlex.ttf)
    set_source_files_properties(${RB_UI_FONTS}/MaterialSymbolsRounded.ttf PROPERTIES QT_RESOURCE_ALIAS MaterialSymbolsRounded.ttf)
    set_source_files_properties(${RB_UI_FONTS}/licenses/GoogleSansFlex_OFL.txt PROPERTIES QT_RESOURCE_ALIAS GoogleSansFlex_OFL.txt)
    set_source_files_properties(${RB_UI_FONTS}/licenses/MaterialSymbols_Apache2_LICENSE.txt PROPERTIES QT_RESOURCE_ALIAS MaterialSymbols_Apache2_LICENSE.txt)
    set_source_files_properties(${RB_APP_ICONS} PROPERTIES QT_RESOURCE_ALIAS IconGlyphs.js)

    # QML files are also placed at the module root (no folder), so they import each other by file name
    set(RB_APP_QML
        app/qml/Main.qml
        app/qml/NavRail.qml
        app/qml/SettingRow.qml
        app/qml/ConnectionPage.qml
        app/qml/PcPage.qml
        app/qml/PcInfoCard.qml
        app/qml/GeneralPage.qml
        app/qml/LauncherPage.qml
        app/qml/LauncherEditDialog.qml
        app/qml/IconButton.qml
        app/qml/FieldBox.qml
        app/qml/FilledComboBox.qml
        app/qml/UsageBar.qml
        app/qml/AppDialog.qml
        app/qml/LanguageDialog.qml
        app/qml/StatusPanel.qml
        app/qml/DebugPage.qml
        app/qml/Icon.qml)
    foreach(f ${RB_APP_QML})
        get_filename_component(n ${f} NAME)
        set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${n})
    endforeach()

    qt_add_qml_module(riserbot-desktop
        URI RiserBotDesktop
        VERSION 1.0
        QML_FILES
            ${RB_APP_QML}
        RESOURCES
            ${RB_APP_RES}
        SOURCES
            app/ConnectionViewModel.h
            app/ConnectionViewModel.cpp
            app/StatusViewModel.h
            app/StatusViewModel.cpp
            app/LocaleManager.h
            app/LocaleManager.cpp
            app/LauncherQml.h
            app/TrafficLog.h
            app/TrafficLog.cpp
    )

    qt_add_translations(riserbot-desktop
        TS_FILES app/i18n/riserbot_desktop_zh_TW.ts
        RESOURCE_PREFIX /i18n
    )

    # user32: AllowSetForegroundWindow in SingleInstance.cpp
    target_link_libraries(riserbot-desktop PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Widgets agentcore platformwin user32)

    # 字型授權文字也複製到執行檔旁的 licenses/ 資料夾，讓使用者可直接閱讀（資源內仍保留一份）
    set(RB_FONT_LICENSES ${RB_UI_FONTS}/licenses)
    add_custom_command(TARGET riserbot-desktop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:riserbot-desktop>/licenses"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${RB_FONT_LICENSES}/GoogleSansFlex_OFL.txt"
            "${RB_FONT_LICENSES}/MaterialSymbols_Apache2_LICENSE.txt"
            "$<TARGET_FILE_DIR:riserbot-desktop>/licenses"
        VERBATIM)
else()
    message(STATUS "riserbot-desktop: Windows only, the GUI app and platform-win are skipped here")
endif()

option(RISERBOT_BUILD_TESTS "Build unit tests" OFF)
if(RISERBOT_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    qt_add_executable(tst_agentclient tests/tst_agentclient.cpp)
    target_link_libraries(tst_agentclient PRIVATE agentcore fakeagent Qt6::Test)
    add_test(NAME tst_agentclient COMMAND tst_agentclient)

    qt_add_executable(tst_agentcontroller tests/tst_agentcontroller.cpp)
    target_link_libraries(tst_agentcontroller PRIVATE agentcore fakeagent Qt6::Test)
    add_test(NAME tst_agentcontroller COMMAND tst_agentcontroller)

    qt_add_executable(tst_launcher tests/tst_launcher.cpp)
    target_link_libraries(tst_launcher PRIVATE agentcore Qt6::Test)
    add_test(NAME tst_launcher COMMAND tst_launcher)

    if(WIN32)
        qt_add_executable(tst_systeminfo tests/tst_systeminfo.cpp)
        target_link_libraries(tst_systeminfo PRIVATE platformwin Qt6::Test)
        add_test(NAME tst_systeminfo COMMAND tst_systeminfo)
    endif()
endif()
