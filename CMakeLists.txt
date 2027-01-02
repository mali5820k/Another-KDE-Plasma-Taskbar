cmake_minimum_required(VERSION 3.22)
project(AKPT VERSION 1.0.4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(AKPT_BUILD_GUI "Build Qt Quick manager when Qt6 is present" ON)
option(AKPT_BUILD_PANEL "Build the standalone LayerShellQt panel runtime" ON)
option(AKPT_REQUIRE_GUI "Fail configuration if Qt GUI dependencies are unavailable" OFF)
option(AKPT_REQUIRE_PANEL "Fail configuration if LayerShellQt is unavailable" OFF)
option(AKPT_BUILD_TESTS "Build tests for enabled components" ON)
if(AKPT_REQUIRE_PANEL AND (NOT AKPT_BUILD_PANEL OR NOT AKPT_BUILD_GUI))
  message(FATAL_ERROR "AKPT_REQUIRE_PANEL needs AKPT_BUILD_PANEL and AKPT_BUILD_GUI")
endif()
if(AKPT_REQUIRE_GUI AND NOT AKPT_BUILD_GUI)
  message(FATAL_ERROR "AKPT_REQUIRE_GUI needs AKPT_BUILD_GUI")
endif()

add_library(akpt_core STATIC src/core/PanelState.cpp src/core/RegionLayout.cpp)
target_include_directories(akpt_core PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src> $<INSTALL_INTERFACE:include>)
target_compile_features(akpt_core PUBLIC cxx_std_23)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(akpt_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

add_executable(akpt-cli src/core/main.cpp)
target_link_libraries(akpt-cli PRIVATE akpt_core)

if(AKPT_BUILD_TESTS)
  include(CTest)
  if(BUILD_TESTING)
    add_executable(akpt-core-tests tests/test_panel_state.cpp)
    target_link_libraries(akpt-core-tests PRIVATE akpt_core)
    add_test(NAME akpt.core COMMAND akpt-core-tests)
    set_tests_properties(akpt.core PROPERTIES TIMEOUT 10)
  endif()
endif()

if(AKPT_BUILD_GUI)
  find_package(Qt6 6.8 QUIET COMPONENTS Core Gui Quick Qml DBus Network)
  if(Qt6_FOUND)
    if(COMMAND qt_policy)
      qt_policy(SET QTP0001 NEW)
      qt_policy(SET QTP0004 NEW)
    endif()
    qt_standard_project_setup(REQUIRES 6.8)
    add_library(akpt_layout STATIC src/runtime/ActionSequence.cpp src/runtime/WidgetPackage.cpp src/config/LayoutFile.cpp src/runtime/WidgetStore.cpp src/runtime/WidgetStore.hpp)
    target_link_libraries(akpt_layout PUBLIC akpt_core Qt6::Core Qt6::Gui)
    find_package(Qt6 REQUIRED COMPONENTS Concurrent)
    add_library(akpt_shortcut STATIC src/manager/LauncherShortcut.cpp src/manager/KdeShortcut.cpp)
    target_include_directories(akpt_shortcut PUBLIC src)
    target_link_libraries(akpt_shortcut PUBLIC Qt6::Core Qt6::DBus Qt6::Gui Qt6::Concurrent)
    function(akpt_add_shortcut target)
      target_link_libraries(${target} PRIVATE akpt_shortcut)
      qt_add_resources(${target} launcher_script PREFIX "/" FILES
        packaging/kwin-launcher/metadata.json packaging/kwin-launcher/contents/code/main.js)
    endfunction()
    qt_add_executable(akpt-manager
      src/manager/main.cpp src/manager/ManagerBridge.cpp src/manager/PlasmaBanners.cpp src/manager/ManagerBridge.hpp
      src/runtime/ApplicationCatalog.cpp src/runtime/ApplicationCatalog.hpp
      src/runtime/Appearance.cpp src/runtime/Appearance.hpp
      src/runtime/WidgetProvider.cpp src/runtime/WidgetProvider.hpp
      src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
    akpt_add_shortcut(akpt-manager)
    qt_add_resources(akpt-manager studio_icon PREFIX "/" FILES packaging/org.akpt.Manager.png)
    configure_file(packaging/org.akpt.Manager.png icons/org.akpt.Manager.png COPYONLY)
    # Keep Studio and the runtime on the same renderer and controls.
    set(akpt_shared_qml
        qml/BackgroundPicture.qml
        qml/FloatingAvatar.qml
        qml/IconLight.qml
        qml/LauncherView.qml
        qml/LayerHandle.qml
        qml/LevelSlider.qml
        qml/MenuStack.qml
        qml/PanelArtwork.qml
        qml/PanelGlass.qml
        qml/PopoverHeader.qml
        qml/Presentation.js
        qml/RegionSurface.qml
        qml/SessionActions.qml
        qml/StatusStrip.qml
        qml/StudioButton.qml
        qml/StudioCheck.qml
        qml/StudioCombo.qml
        qml/StudioField.qml
        qml/TaskFace.qml
        qml/TaskPager.qml
        qml/TrayDrag.qml
        qml/TrayHighlight.qml
        qml/TrayIcon.qml
        qml/WidgetNode.qml
    )
    qt_add_qml_module(akpt-manager URI AKPT.Manager VERSION 1.0
      QML_FILES ${akpt_shared_qml}
        qml/AppImageRecovery.qml
        qml/HoverGallery.qml
        qml/InspectorControls.qml
        qml/InspectorField.qml
        qml/InspectorOptions.qml
        qml/InspectorAnchorPad.qml
        qml/InspectorSequenceEditor.qml
        qml/InspectorPicturePicker.qml
        qml/InspectorHeaderEditor.qml
        qml/InspectorPanel.qml
        qml/InspectorDesktop.qml
        qml/InspectorMenu.qml
        qml/PlasmaBannerSettings.qml
        qml/InspectorLayout.qml
        qml/LauncherShortcutEditor.qml
        qml/InspectorStyle.qml
        qml/InspectorData.qml
        qml/InspectorActions.qml
        qml/InspectorReuse.qml
        qml/LibraryManager.qml
        qml/Main.qml
        qml/ShortcutEditor.qml
        qml/ShortcutSettings.qml
        qml/StudioCanvas.qml
        qml/StudioInspector.qml
        qml/StudioLibrary.qml
        qml/StudioSpin.qml)
    target_link_libraries(akpt-manager PRIVATE akpt_layout Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::DBus)
    message(STATUS "Another KDE Plasma Taskbar Qt Quick region manager enabled")
    if(AKPT_BUILD_TESTS AND BUILD_TESTING)
      add_executable(akpt-sequence-tests tests/test_action_sequence.cpp)
      target_link_libraries(akpt-sequence-tests PRIVATE akpt_layout)
      add_test(NAME akpt.runtime.sequence COMMAND akpt-sequence-tests ${PROJECT_SOURCE_DIR}/examples/counter-sequence.akptwidget)
      add_executable(akpt-layout-tests tests/test_layout_file.cpp)
      target_link_libraries(akpt-layout-tests PRIVATE akpt_layout)
      add_test(NAME akpt.layout COMMAND akpt-layout-tests)
      qt_add_resources(akpt-manager studioFlow PREFIX "/" FILES tests/StudioFlow.qml tests/GuideFlow.qml)
      target_compile_definitions(akpt-manager PRIVATE AKPT_STUDIO_TESTS)
      add_test(NAME akpt.manager.flow COMMAND akpt-manager --smoke-test --exercise --compact)
      add_test(NAME akpt.manager.studio COMMAND akpt-manager --widget-studio --smoke-test)
      add_test(NAME akpt.manager.relocate COMMAND akpt-manager --smoke-test --relocate-appimage unavailable)
      add_test(NAME akpt.manager.shortcut COMMAND akpt-manager --smoke-test --compact --add-shortcut)
      # Check both the production components and the QML test drivers.
      if(TARGET Qt6::qmllint)
        file(GLOB akpt_lint_sources CONFIGURE_DEPENDS
          "${PROJECT_SOURCE_DIR}/qml/*.qml" "${PROJECT_SOURCE_DIR}/tests/*.qml")
        add_test(NAME akpt.qml.lint COMMAND Qt6::qmllint --max-warnings 0 ${akpt_lint_sources})
      endif()
      find_program(AKPT_QMLTESTRUNNER NAMES qmltestrunner-qt6 qmltestrunner6 HINTS "${QT6_INSTALL_PREFIX}/bin")
      if(AKPT_QMLTESTRUNNER)
        add_test(NAME akpt.shortcut.record COMMAND ${AKPT_QMLTESTRUNNER} -input ${PROJECT_SOURCE_DIR}/tests/tst_launcher_shortcut.qml)
        add_test(NAME akpt.icon.hover COMMAND ${AKPT_QMLTESTRUNNER} -input ${PROJECT_SOURCE_DIR}/tests/tst_iconlight.qml)
        add_test(NAME akpt.status.view COMMAND ${AKPT_QMLTESTRUNNER} -input ${PROJECT_SOURCE_DIR}/tests/tst_statusview.qml)
        add_test(NAME akpt.panel.artwork COMMAND ${AKPT_QMLTESTRUNNER} -input ${PROJECT_SOURCE_DIR}/tests/tst_artwork.qml)
        set_tests_properties(akpt.shortcut.record akpt.icon.hover akpt.status.view akpt.panel.artwork PROPERTIES TIMEOUT 10 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic;DBUS_SESSION_BUS_ADDRESS=disabled:")
      endif()
      add_test(NAME akpt.manager.tasks COMMAND akpt-manager --smoke-test --wide --tasks-preview)
      add_test(NAME akpt.manager.menu COMMAND akpt-manager --smoke-test --wide --menu-preview --grid-preview)
      set_tests_properties(akpt.manager.tasks akpt.manager.relocate akpt.manager.shortcut akpt.manager.menu akpt.manager.studio akpt.manager.flow PROPERTIES TIMEOUT 10 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config;DBUS_SESSION_BUS_ADDRESS=disabled:")
      set_tests_properties(akpt.manager.flow PROPERTIES TIMEOUT 15)
      add_executable(akpt-runtime-identity-tests tests/test_runtime_identity.cpp)
      target_include_directories(akpt-runtime-identity-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-runtime-identity-tests PRIVATE Qt6::Core)
      add_test(NAME akpt.runtime.identity COMMAND akpt-runtime-identity-tests)

      add_executable(akpt-application-catalog-tests
        tests/test_application_catalog.cpp
        src/runtime/ApplicationCatalog.cpp
        src/runtime/ApplicationCatalog.hpp)
      target_include_directories(akpt-application-catalog-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-application-catalog-tests PRIVATE Qt6::Core Qt6::Gui Qt6::DBus)
      add_test(NAME akpt.runtime.applications COMMAND akpt-application-catalog-tests)
      add_executable(akpt-status-notifier-icon-tests tests/test_status_notifier_icon.cpp src/runtime/StatusNotifierIcon.cpp src/runtime/StatusNotifierIcon.hpp)
      target_include_directories(akpt-status-notifier-icon-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-status-notifier-icon-tests PRIVATE Qt6::Core Qt6::Gui Qt6::DBus)
      add_test(NAME akpt.runtime.status-notifier-icon COMMAND akpt-status-notifier-icon-tests)
      add_executable(akpt-widget-provider-tests tests/test_widget_provider.cpp src/runtime/WidgetProvider.cpp src/runtime/WidgetProvider.hpp src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
      target_include_directories(akpt-widget-provider-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-widget-provider-tests PRIVATE Qt6::Core Qt6::Gui Qt6::DBus)
      add_test(NAME akpt.runtime.widget-provider COMMAND akpt-widget-provider-tests)
      add_executable(akpt-widget-store-tests tests/test_widget_store.cpp)
      target_include_directories(akpt-widget-store-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-widget-store-tests PRIVATE akpt_layout)
      add_test(NAME akpt.runtime.widget-store COMMAND akpt-widget-store-tests)
      add_executable(akpt-package-tests tests/test_widget_package.cpp)
      target_link_libraries(akpt-package-tests PRIVATE akpt_layout)
      add_test(NAME akpt.runtime.package COMMAND akpt-package-tests)
    endif()

    if(AKPT_BUILD_PANEL)
      find_package(LayerShellQt QUIET)
      if(LayerShellQt_FOUND)
  
        add_library(akpt_runtime STATIC
          src/runtime/ApplicationCatalog.cpp
          src/runtime/ApplicationCatalog.hpp
          src/runtime/PanelController.cpp
          src/runtime/PlasmaWorkArea.cpp
          src/runtime/BackgroundApps.cpp
          src/runtime/DesktopStatus.cpp src/runtime/DesktopStatus.hpp
          src/runtime/NotificationPortal.cpp src/runtime/NotificationPortal.hpp
          src/runtime/NotificationServer.cpp src/runtime/NotificationServer.hpp
          src/runtime/PanelController.hpp
          src/runtime/StatusNotifierIcon.cpp
          src/runtime/StatusNotifierIcon.hpp
          src/runtime/TaskAdapter.cpp
          src/runtime/TaskAdapter.hpp
          src/runtime/TrayWatcher.hpp src/runtime/TrayWatcher.cpp
          src/runtime/TrayMenu.cpp
          src/runtime/Appearance.hpp src/runtime/Appearance.cpp
          src/runtime/WidgetProvider.cpp
          src/runtime/WidgetProvider.hpp src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
        qt_add_executable(akpt-panel src/runtime/main.cpp)
        qt_add_executable(akpt-service src/service/main.cpp)
        target_link_libraries(akpt-service PRIVATE akpt_layout Qt6::DBus)
        add_dependencies(akpt-manager akpt-service)
        target_link_libraries(akpt-panel PRIVATE akpt_runtime)
        target_compile_definitions(akpt_runtime PRIVATE AKPT_VERSION="${PROJECT_VERSION}")
        qt_add_qml_module(akpt-panel URI AKPT.Panel VERSION 1.0
          QML_FILES ${akpt_shared_qml}
            qml/MenuSurface.qml
            qml/PanelFlyout.qml
            qml/ActionRow.qml
            qml/WindowPreviews.qml
            qml/TaskContextMenu.qml
            qml/TrayOverflow.qml
            qml/BackgroundAppMenu.qml
            qml/PanelElement.qml
            qml/PanelRegions.qml
            qml/CalendarView.qml
            qml/NotificationDrawer.qml qml/NotificationBanners.qml qml/NotificationActions.qml
            qml/Panel.qml
            qml/StatusView.qml)
        target_link_libraries(akpt_runtime PUBLIC
          akpt_layout Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::DBus Qt6::Network
          LayerShellQt::Interface)
        find_path(WAYLAND_INCLUDE_DIR wayland-client.h REQUIRED)
        find_library(WAYLAND_CLIENT_LIBRARY wayland-client REQUIRED)
        target_include_directories(akpt_runtime PRIVATE ${WAYLAND_INCLUDE_DIR})
        target_link_libraries(akpt_runtime PRIVATE ${WAYLAND_CLIENT_LIBRARY})
        find_program(WAYLAND_SCANNER wayland-scanner)
        find_file(ACTIVATION_XML xdg-activation-v1.xml
          PATH_SUFFIXES share/wayland-protocols/staging/xdg-activation share/qt6/wayland/protocols/xdg-activation)
        if(WAYLAND_SCANNER AND ACTIVATION_XML)
          enable_language(C)
          add_custom_command(OUTPUT xdg-activation-client.h xdg-activation-protocol.c
            COMMAND ${WAYLAND_SCANNER} client-header ${ACTIVATION_XML} xdg-activation-client.h
            COMMAND ${WAYLAND_SCANNER} private-code ${ACTIVATION_XML} xdg-activation-protocol.c
            DEPENDS ${ACTIVATION_XML} VERBATIM)
          target_sources(akpt_runtime PRIVATE src/runtime/LaunchFeedback.cpp
            xdg-activation-client.h xdg-activation-protocol.c)
          target_include_directories(akpt_runtime PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
          target_compile_definitions(akpt_runtime PRIVATE AKPT_XDG_ACTIVATION)
        elseif(AKPT_REQUIRE_PANEL)
          message(FATAL_ERROR "Full panel builds require wayland-scanner and xdg-activation-v1.xml")
        else()
          message(STATUS "Building without native launch feedback (missing wayland-scanner or xdg-activation-v1.xml)")
        endif()
        if(AKPT_BUILD_TESTS AND BUILD_TESTING)
          qt_add_resources(akpt-panel panelFlow PREFIX "/" FILES tests/PanelFlow.qml tests/GuideHover.qml)
          target_compile_definitions(akpt-panel PRIVATE AKPT_PANEL_TESTS)
          add_executable(akpt-preview-client tests/preview_client.cpp)
          target_link_libraries(akpt-preview-client PRIVATE Qt6::Quick)
          add_executable(akpt-panel-icon-tests tests/test_panel_icons.cpp)
          target_include_directories(akpt-panel-icon-tests PRIVATE src)
          target_link_libraries(akpt-panel-icon-tests PRIVATE Qt6::Gui)
          add_test(NAME akpt.panel.icons COMMAND akpt-panel-icon-tests
            $<TARGET_FILE:akpt-panel> ${PROJECT_SOURCE_DIR}/tests/runtime-layout.json)
          add_test(NAME akpt.panel.preview COMMAND akpt-panel
            --preview-window --check-render
            --layout ${PROJECT_SOURCE_DIR}/tests/runtime-layout.json
            --panel-id integration-panel
            --exit-after-ms 150)
          file(READ "${PROJECT_SOURCE_DIR}/tests/runtime-layout.json" preview_layout)
          foreach(edge IN ITEMS left right top)
            string(JSON rotated SET "${preview_layout}" panels 0 edge "\"${edge}\"")
            string(JSON rotated SET "${rotated}" panels 0 regions 1 alignment "\"stretch\"")
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/preview-${edge}.json" "${rotated}")
            add_test(NAME akpt.panel.${edge} COMMAND akpt-panel --preview-window --check-render
              --layout ${CMAKE_CURRENT_BINARY_DIR}/preview-${edge}.json --panel-id integration-panel --exit-after-ms 200)
          endforeach()
          set_tests_properties(akpt.panel.icons akpt.panel.preview akpt.panel.left akpt.panel.right akpt.panel.top PROPERTIES
            TIMEOUT 10 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config;DBUS_SESSION_BUS_ADDRESS=disabled:")
        endif()
        message(STATUS "Another KDE Plasma Taskbar standalone LayerShellQt panel enabled")
      elseif(AKPT_REQUIRE_PANEL)
        message(FATAL_ERROR
          "Building AKPT from source requires LayerShellQt development files. "
          "Look for LayerShellQtConfig.cmake in your distribution's development packages. For a custom prefix, "
          "set LayerShellQt_DIR to the directory containing LayerShellQtConfig.cmake. "
          "To skip compilation, run install.sh inside the extracted binary archive.")
      else()
        message(STATUS "LayerShellQt not found; standalone panel runtime disabled")
      endif()
    endif()
  elseif(AKPT_REQUIRE_GUI OR AKPT_REQUIRE_PANEL)
    message(FATAL_ERROR "Qt6 Core/Gui/Quick/Qml/DBus development packages are required for GUI")
  else()
    message(STATUS "Qt6 not found; building headless core/tests. Install Qt6 dev packages to enable the region manager.")
  endif()
endif()
foreach(tool IN ITEMS akpt-cli akpt-manager akpt-panel akpt-service)
  if(TARGET ${tool})
    target_compile_definitions(${tool} PRIVATE AKPT_VERSION="${PROJECT_VERSION}")
  endif()
endforeach()
include(GNUInstallDirs)
install(FILES LICENSE ExternalLicenses.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/akpt)
install(TARGETS akpt-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(TARGET akpt-manager)
  install(TARGETS akpt-manager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES packaging/org.akpt.Manager.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
  install(FILES packaging/org.akpt.Manager.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
if(TARGET akpt-panel)
  install(TARGETS akpt-panel akpt-service RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  set(launcher_dir "${CMAKE_CURRENT_SOURCE_DIR}/packaging/kwin-launcher")
  set(launcher_package "${CMAKE_CURRENT_BINARY_DIR}/akpt-launcher.kwinscript")
  add_custom_command(OUTPUT "${launcher_package}"
    COMMAND ${CMAKE_COMMAND} -E tar cf "${launcher_package}" --format=zip metadata.json contents/code/main.js
    WORKING_DIRECTORY "${launcher_dir}"
    DEPENDS "${launcher_dir}/metadata.json" "${launcher_dir}/contents/code/main.js" VERBATIM)
  add_custom_target(akpt-launcher-package ALL DEPENDS "${launcher_package}")
  add_dependencies(akpt-panel akpt-launcher-package)
  # Only a complete build can certify that all four programs are current.
  # A single relink must not hide stale binaries from the user installer.
  add_custom_target(akpt-install-ready ALL
    COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_CURRENT_BINARY_DIR}/akpt-install-ready.stamp"
    DEPENDS akpt-cli akpt-manager akpt-panel akpt-service akpt-launcher-package
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/akpt-install-ready.stamp" VERBATIM)
  install(FILES "${launcher_package}" DESTINATION ${CMAKE_INSTALL_DATADIR}/akpt)
  install(FILES packaging/org.akpt.Panel.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
# Optional desktop entries for running directly from a single-config build.
# The portal searches its own PATH, which may not contain the build directory.
if(NOT CMAKE_CONFIGURATION_TYPES)
  foreach(role IN ITEMS Manager Panel)
    string(TOLOWER "${role}" tool)
    if(TARGET akpt-${tool})
      set(entry "org.akpt.${role}.desktop")
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/packaging/${entry}")
      file(READ "${PROJECT_SOURCE_DIR}/packaging/${entry}" contents)
      string(REPLACE "Exec=akpt-${tool}" "Exec=\"$<TARGET_FILE:akpt-${tool}>\"" contents "${contents}")
      file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/applications/${entry}" CONTENT "${contents}")
    endif()
  endforeach()
endif()
# Deliberately no automatic installation, service activation, or shell replacement.
if(TARGET akpt-widget-provider-tests)
  find_program(DBUS_RUN_SESSION dbus-run-session)
  if(DBUS_RUN_SESSION)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(akpt-shortcut-tests tests/test_launcher_shortcut.cpp)
    akpt_add_shortcut(akpt-shortcut-tests)
    target_link_libraries(akpt-shortcut-tests PRIVATE Qt6::Test)
    add_test(NAME akpt.shortcut.bus COMMAND ${DBUS_RUN_SESSION} -- ${CMAKE_COMMAND} -E env
             AKPT_PRIVATE_SHORTCUT_BUS=1 $<TARGET_FILE:akpt-shortcut-tests>)
    set_tests_properties(akpt.shortcut.bus PROPERTIES TIMEOUT 20)
    if(TARGET akpt_runtime)
      find_program(AKPT_PYTHON python3)
      find_program(AKPT_GDBUS gdbus)
      if(TARGET akpt-service AND AKPT_PYTHON AND AKPT_GDBUS)
        add_test(NAME akpt.supervisor COMMAND ${DBUS_RUN_SESSION} -- ${AKPT_PYTHON}
                 ${PROJECT_SOURCE_DIR}/tests/supervisor.py $<TARGET_FILE:akpt-service>)
        set_tests_properties(akpt.supervisor PROPERTIES TIMEOUT 30)
      endif()
      add_executable(akpt-status-tests tests/test_desktop_status.cpp)
      target_link_libraries(akpt-status-tests PRIVATE akpt_runtime)
      add_test(NAME akpt.status.bus COMMAND ${DBUS_RUN_SESSION} -- ${CMAKE_COMMAND} -E env AKPT_PRIVATE_STATUS_BUS=1 $<TARGET_FILE:akpt-status-tests>)
      set_tests_properties(akpt.status.bus PROPERTIES TIMEOUT 10 ENVIRONMENT "DBUS_SYSTEM_BUS_ADDRESS=disabled:")
      add_executable(akpt-session-tests tests/test_session.cpp src/manager/ManagerBridge.cpp src/manager/PlasmaBanners.cpp)
      akpt_add_shortcut(akpt-session-tests)
      target_link_libraries(akpt-session-tests PRIVATE akpt_runtime)
      add_test(NAME akpt.session.bus COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:akpt-session-tests>)
      set_tests_properties(akpt.session.bus PROPERTIES TIMEOUT 35 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
    add_executable(akpt-test-provider sdk/provider-example/main.cpp)
    target_link_libraries(akpt-test-provider PRIVATE Qt6::Core Qt6::DBus)
    add_executable(akpt-provider-bus-tests tests/test_provider_bus.cpp src/runtime/ProviderBridge.cpp)
    target_link_libraries(akpt-provider-bus-tests PRIVATE akpt_core Qt6::Core Qt6::DBus)
    add_test(NAME akpt.provider.bus COMMAND ${DBUS_RUN_SESSION} --
      $<TARGET_FILE:akpt-provider-bus-tests> $<TARGET_FILE:akpt-test-provider>
      ${PROJECT_SOURCE_DIR}/sdk/provider-example/example.json)
    set_tests_properties(akpt.provider.bus PROPERTIES TIMEOUT 16)
  endif()
endif()
