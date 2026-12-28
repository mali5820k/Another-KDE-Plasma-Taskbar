cmake_minimum_required(VERSION 3.22)
project(AKPT VERSION 0.1.0 LANGUAGES CXX)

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
  find_package(Qt6 6.8 QUIET COMPONENTS Core Gui Quick Qml DBus)
  if(Qt6_FOUND)
    if(COMMAND qt_policy)
      qt_policy(SET QTP0001 NEW)
      qt_policy(SET QTP0004 NEW)
    endif()
    qt_standard_project_setup(REQUIRES 6.8)
    add_library(akpt_layout STATIC src/config/LayoutFile.cpp)
    target_link_libraries(akpt_layout PUBLIC akpt_core Qt6::Core)
    qt_add_executable(akpt-manager src/manager/main.cpp src/manager/ManagerBridge.cpp src/manager/ManagerBridge.hpp src/runtime/Appearance.cpp src/runtime/Appearance.hpp src/runtime/WidgetStore.cpp src/runtime/WidgetStore.hpp src/runtime/WidgetProvider.cpp src/runtime/WidgetProvider.hpp src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
    qt_add_qml_module(akpt-manager URI AKPT.Manager VERSION 1.0
      QML_FILES qml/Main.qml qml/WidgetEditor.qml qml/WidgetNode.qml)
    target_link_libraries(akpt-manager PRIVATE akpt_layout Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::DBus)
    message(STATUS "Another KDE Plasma Taskbar Qt Quick region manager enabled")
    if(AKPT_BUILD_TESTS AND BUILD_TESTING)
      add_executable(akpt-layout-tests tests/test_layout_file.cpp)
      target_link_libraries(akpt-layout-tests PRIVATE akpt_layout)
      add_test(NAME akpt.layout COMMAND akpt-layout-tests)
      add_test(NAME akpt.manager.studio COMMAND akpt-manager --widget-studio --smoke-test)
      set_tests_properties(akpt.manager.studio PROPERTIES TIMEOUT 10 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config;DBUS_SESSION_BUS_ADDRESS=disabled:")
      add_executable(akpt-runtime-identity-tests tests/test_runtime_identity.cpp)
      target_include_directories(akpt-runtime-identity-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-runtime-identity-tests PRIVATE Qt6::Core)
      add_test(NAME akpt.runtime.identity COMMAND akpt-runtime-identity-tests)

      add_executable(akpt-application-catalog-tests
        tests/test_application_catalog.cpp
        src/runtime/ApplicationCatalog.cpp
        src/runtime/ApplicationCatalog.hpp)
      target_include_directories(akpt-application-catalog-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-application-catalog-tests PRIVATE Qt6::Core Qt6::DBus)
      add_test(NAME akpt.runtime.applications COMMAND akpt-application-catalog-tests)
      add_executable(akpt-status-notifier-icon-tests tests/test_status_notifier_icon.cpp src/runtime/StatusNotifierIcon.cpp src/runtime/StatusNotifierIcon.hpp)
      target_include_directories(akpt-status-notifier-icon-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-status-notifier-icon-tests PRIVATE Qt6::Core Qt6::Gui Qt6::DBus)
      add_test(NAME akpt.runtime.status-notifier-icon COMMAND akpt-status-notifier-icon-tests)
      add_executable(akpt-widget-provider-tests tests/test_widget_provider.cpp src/runtime/WidgetProvider.cpp src/runtime/WidgetProvider.hpp src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
      target_include_directories(akpt-widget-provider-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-widget-provider-tests PRIVATE Qt6::Core Qt6::DBus)
      add_test(NAME akpt.runtime.widget-provider COMMAND akpt-widget-provider-tests)
      add_executable(akpt-widget-store-tests tests/test_widget_store.cpp src/runtime/WidgetStore.cpp src/runtime/WidgetStore.hpp)
      target_include_directories(akpt-widget-store-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
      target_link_libraries(akpt-widget-store-tests PRIVATE Qt6::Core)
      add_test(NAME akpt.runtime.widget-store COMMAND akpt-widget-store-tests)
    endif()

    if(AKPT_BUILD_PANEL)
      find_package(LayerShellQt QUIET)
      if(LayerShellQt_FOUND)
  
        add_library(akpt_runtime STATIC
          src/runtime/ApplicationCatalog.cpp
          src/runtime/ApplicationCatalog.hpp
          src/runtime/PanelController.cpp
          src/runtime/PanelController.hpp
          src/runtime/StatusNotifierIcon.cpp
          src/runtime/StatusNotifierIcon.hpp
          src/runtime/TaskAdapter.cpp
          src/runtime/TaskAdapter.hpp
          src/runtime/WidgetStore.hpp src/runtime/WidgetStore.cpp
          src/runtime/TrayWatcher.hpp src/runtime/TrayWatcher.cpp
          src/runtime/TrayMenu.cpp
          src/runtime/Appearance.hpp src/runtime/Appearance.cpp
          src/runtime/WidgetProvider.cpp
          src/runtime/WidgetProvider.hpp src/runtime/ProviderBridge.cpp src/runtime/ProviderBridge.hpp)
        qt_add_executable(akpt-panel src/runtime/main.cpp)
        target_link_libraries(akpt-panel PRIVATE akpt_runtime)
        qt_add_qml_module(akpt-panel URI AKPT.Panel VERSION 1.0
          QML_FILES qml/Panel.qml qml/WidgetNode.qml)
        target_link_libraries(akpt_runtime PUBLIC
          akpt_layout Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::DBus
          LayerShellQt::Interface)
        find_path(WAYLAND_INCLUDE_DIR wayland-client.h REQUIRED)
        find_library(WAYLAND_CLIENT_LIBRARY wayland-client REQUIRED)
        target_include_directories(akpt_runtime PRIVATE ${WAYLAND_INCLUDE_DIR})
        target_link_libraries(akpt_runtime PRIVATE ${WAYLAND_CLIENT_LIBRARY})
        if(AKPT_BUILD_TESTS AND BUILD_TESTING)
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
          set_tests_properties(akpt.panel.preview akpt.panel.left akpt.panel.right akpt.panel.top PROPERTIES
            TIMEOUT 10 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config;DBUS_SESSION_BUS_ADDRESS=disabled:")
        endif()
        message(STATUS "Another KDE Plasma Taskbar standalone LayerShellQt panel enabled")
      elseif(AKPT_REQUIRE_PANEL)
        message(FATAL_ERROR "LayerShellQt development files are required for the standalone panel")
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
include(GNUInstallDirs)
install(TARGETS akpt-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(TARGET akpt-manager)
  install(TARGETS akpt-manager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES packaging/org.akpt.Manager.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
if(TARGET akpt-panel)
  install(TARGETS akpt-panel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
# Deliberately no automatic installation, service activation, or shell replacement.
if(TARGET akpt-widget-provider-tests)
  find_program(DBUS_RUN_SESSION dbus-run-session)
  if(DBUS_RUN_SESSION)
    if(TARGET akpt_runtime)
      add_executable(akpt-session-tests tests/test_session.cpp src/manager/ManagerBridge.cpp)
      target_link_libraries(akpt-session-tests PRIVATE akpt_runtime)
      add_test(NAME akpt.session.bus COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:akpt-session-tests>)
      set_tests_properties(akpt.session.bus PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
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
