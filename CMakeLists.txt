cmake_minimum_required(VERSION 3.21)
project(hon VERSION 0.4.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)
option(HON_BUILD_CATALOG "Validate and export the template catalog after linking" ON)
set(HON_DEPLOY_RUNTIME_DEFAULT OFF)
if(APPLE)
  set(HON_DEPLOY_RUNTIME_DEFAULT ON)
endif()
option(HON_DEPLOY_RUNTIME "Bundle Qt/QML dependencies when installing" ${HON_DEPLOY_RUNTIME_DEFAULT})
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HON_DEPLOY_RUNTIME)
  find_program(QT_DEPLOY_PATCHELF_EXECUTABLE patchelf REQUIRED)
  set(QT_DEPLOY_USE_PATCHELF ON)
  set(QT_DEPLOY_FORCE_ADJUST_RPATHS ON)
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick Qml QuickControls2 Network)
qt_add_library(hon_core STATIC src/document.cpp src/document_storage.cpp src/document.h src/fonts.cpp src/templates.cpp src/typography.cpp src/illustrations.cpp src/technicalbook.cpp src/library.cpp src/codeframe.cpp src/i18n.cpp src/i18n.h)
include(cmake/BundledFonts.cmake)
file(GLOB_RECURSE HON_LIBRARY_FILES CONFIGURE_DEPENDS
  resources/templates/*.json resources/blocks/*.json resources/assets/*.json resources/assets/*.png resources/assets/*.jpg resources/assets/*.jpeg resources/assets/*.webp resources/assets/*.bmp)
qt_add_resources(hon_core authoring_library PREFIX "/library" BASE resources FILES ${HON_LIBRARY_FILES})
file(GLOB_RECURSE HON_BOOK_FILES CONFIGURE_DEPENDS resources/technical-book/*.json resources/technical-book/assets/*.png resources/technical-book/assets/*.jpg resources/technical-book/assets/*.jpeg)
qt_add_resources(hon_core technical_book PREFIX "/book" BASE resources/technical-book FILES ${HON_BOOK_FILES})
# All UI text. Add <language>.json next to ja.json to translate the editor.
file(GLOB HON_I18N_FILES CONFIGURE_DEPENDS resources/i18n/*.json)
qt_add_resources(hon_core i18n PREFIX "/i18n" BASE resources/i18n FILES ${HON_I18N_FILES})
target_link_libraries(hon_core PUBLIC Qt6::Core Qt6::Gui)
target_include_directories(hon_core PUBLIC src)
qt_add_library(hon_editor STATIC src/editor.cpp src/editorassets.cpp src/editor.h src/layoutguide.cpp src/layoutguide.h src/mcpserver.cpp src/mcpserver.h src/imagegenerator.cpp src/imagegenerator.h)
target_link_libraries(hon_editor PUBLIC hon_core Qt6::Network)
qt_add_executable(hon WIN32 src/main.cpp src/pageitem.cpp src/pageitem.h src/qmlhost.cpp src/qmlhost.h)
# Keep qrc:/qml/Main.qml and hot reload unchanged while exposing imports to Qt's deployer.
qt_add_qml_module(hon URI HonUi VERSION 1.0
  RESOURCE_PREFIX "/" NO_RESOURCE_TARGET_PATH NO_CACHEGEN NO_GENERATE_QMLTYPES
  QML_FILES qml/Main.qml qml/ActionIcon.qml qml/ActionMenuItem.qml qml/ActionButton.qml qml/EntryField.qml qml/ChoiceBox.qml qml/FormatRibbon.qml qml/AssetLibrary.qml)
target_link_libraries(hon PRIVATE hon_editor Qt6::Quick Qt6::Qml Qt6::QuickControls2)
if(APPLE)
  # Finder launches the bundle; CLI exports use Contents/MacOS/hon directly.
  set_target_properties(hon PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.webxr-jp.hon
    MACOSX_BUNDLE_BUNDLE_NAME hon
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/Info.plist.in")
  set(HON_MACOS_MIN_VERSION_ENTRY "")
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    set(HON_MACOS_MIN_VERSION_ENTRY
      "<key>LSMinimumSystemVersion</key><string>${CMAKE_OSX_DEPLOYMENT_TARGET}</string>")
  endif()
endif()
set(HON_QPA_PLATFORM offscreen)
set(HON_CATALOG_ENV)
set(HON_TEST_ENV)
if(WIN32)
  # The offscreen plugin does not use the Windows system font database.
  # Catalog export creates no windows, but needs the same fonts as the editor.
  set(HON_QPA_PLATFORM windows)
  # POST_BUILD runs before build.ps1 deploys the Qt runtime on a fresh build.
  list(APPEND HON_CATALOG_ENV "PATH=$<TARGET_FILE_DIR:Qt6::Core>"
    "QT_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::Core>/../plugins")
elseif(APPLE AND TARGET Qt6::QOffscreenIntegrationPlugin)
  # Keg-only Homebrew Qt builds may advertise a shared plugin directory which
  # is absent. Imported targets retain the actual location of the platform.
  set(HON_QPA_PLUGIN_ENV
    "QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>"
    "QT_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>/..")
  list(APPEND HON_CATALOG_ENV ${HON_QPA_PLUGIN_ENV})
  list(APPEND HON_TEST_ENV ${HON_QPA_PLUGIN_ENV})
endif()
list(APPEND HON_TEST_ENV "QT_QPA_PLATFORM=${HON_QPA_PLATFORM}" "QT_FORCE_STDERR_LOGGING=1")
if(HON_BUILD_CATALOG)
add_custom_command(TARGET hon POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E env ${HON_CATALOG_ENV}
    "QT_QPA_PLATFORM=${HON_QPA_PLATFORM}" QT_QUICK_BACKEND=software QT_FORCE_STDERR_LOGGING=1
    "$<TARGET_FILE:hon>" --export-catalog "${CMAKE_CURRENT_BINARY_DIR}/catalog"
  COMMENT "Generating the technical-book template catalog"
  VERBATIM)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set_target_properties(hon PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
  install(TARGETS hon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES README.md docs/third-party.md docs/fonts.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/hon)
  install(DIRECTORY licenses/ DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/hon/licenses)
  install(FILES examples/visual-explanation.hon.json examples/visual-explanation-README.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/hon/examples)
  install(DIRECTORY examples/assets/explanation DESTINATION ${CMAKE_INSTALL_DATADIR}/hon/examples/assets)
  install(FILES packaging/hon.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  if(HON_DEPLOY_RUNTIME)
    # The normal desktop plugin set excludes offscreen, needed by CLI PDF exports.
    qt_import_plugins(hon INCLUDE Qt6::QOffscreenIntegrationPlugin)
    qt_generate_deploy_qml_app_script(TARGET hon OUTPUT_SCRIPT hon_deploy_script NO_TRANSLATIONS)
    install(SCRIPT ${hon_deploy_script})
  endif()
endif()

if(APPLE)
  install(TARGETS hon BUNDLE DESTINATION .)
  set(HON_MACOS_DOC_DIR hon.app/Contents/Resources/doc/hon)
  install(FILES README.md docs/third-party.md docs/fonts.md DESTINATION ${HON_MACOS_DOC_DIR})
  install(DIRECTORY licenses/ DESTINATION ${HON_MACOS_DOC_DIR}/licenses)
  install(DIRECTORY examples/ DESTINATION hon.app/Contents/Resources/examples)
  # Set up QML imports in the build bundle as well, for dev.sh and Finder.
  # Installation makes a separate, relocatable copy with the Qt runtime inside.
  set(HON_MACOS_PLUGIN_FILES "")
  if(HON_DEPLOY_RUNTIME AND QT6_IS_SHARED_LIBS_BUILD)
    # Some split SDKs advertise a shared plugin directory that does not exist.
    # Use imported targets for the desktop/headless platforms and image codecs.
    get_property(HON_QT_IMPORTED_TARGETS DIRECTORY PROPERTY IMPORTED_TARGETS)
    foreach(hon_plugin IN LISTS HON_QT_IMPORTED_TARGETS)
      if(hon_plugin MATCHES "^Qt6::")
        get_target_property(hon_plugin_type ${hon_plugin} QT_PLUGIN_TYPE)
        if(hon_plugin_type STREQUAL "imageformats"
            OR hon_plugin STREQUAL "Qt6::QCocoaIntegrationPlugin"
            OR hon_plugin STREQUAL "Qt6::QOffscreenIntegrationPlugin")
          qt_import_plugins(hon INCLUDE ${hon_plugin})
          install(FILES "$<TARGET_FILE:${hon_plugin}>"
            DESTINATION "hon.app/Contents/PlugIns/${hon_plugin_type}")
          string(APPEND HON_MACOS_PLUGIN_FILES
            "\n  \"hon.app/Contents/PlugIns/${hon_plugin_type}/$<TARGET_FILE_NAME:${hon_plugin}>\"")
        endif()
      endif()
    endforeach()
  endif()
  qt_generate_deploy_qml_app_script(TARGET hon OUTPUT_SCRIPT hon_deploy_script
    MACOS_BUNDLE_POST_BUILD NO_TRANSLATIONS)
  if(QT6_IS_SHARED_LIBS_BUILD AND TARGET Qt6::QOffscreenIntegrationPlugin)
    # A build bundle uses the installed SDK's plugins. Resolve their location
    # from the imported target so split/keg-only SDKs work in Finder and dev.sh
    # without shell environment variables. macdeployqt replaces this qt.conf
    # with relative paths in the installed, self-contained bundle.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/hon-build-qt-$<CONFIG>.conf"
      CONTENT "[Paths]\nPlugins = $<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>/..\nQmlImports = Resources/qml\n")
    add_custom_command(TARGET hon POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:hon>/Resources"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/hon-build-qt-$<CONFIG>.conf"
        "$<TARGET_BUNDLE_CONTENT_DIR:hon>/Resources/qt.conf"
      VERBATIM)
  endif()
  if(HON_DEPLOY_RUNTIME)
    # Do not carry the build SDK's absolute plugin path into the distribution.
    # Leave macdeployqt to write its standard, relocatable bundle configuration.
    install(CODE [[
      file(REMOVE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/hon.app/Contents/Resources/qt.conf")
    ]])
    if(QT6_IS_SHARED_LIBS_BUILD)
      # ADDITIONAL_MODULES also fixes the load paths of plugins we installed
      # explicitly, including on Qt 6.5 which has no DEPLOY_TOOL_OPTIONS option.
      qt6_generate_deploy_script(TARGET hon OUTPUT_SCRIPT hon_bundle_deploy_script
        CONTENT "
qt_deploy_qml_imports(TARGET hon PLUGINS_FOUND plugins_found)
qt_deploy_runtime_dependencies(
  EXECUTABLE \"$<TARGET_FILE_NAME:hon>.app\"
  ADDITIONAL_MODULES \${plugins_found}${HON_MACOS_PLUGIN_FILES}
  NO_TRANSLATIONS)
")
      install(SCRIPT ${hon_bundle_deploy_script})
    else()
      install(SCRIPT ${hon_deploy_script})
    endif()
  endif()
endif()

if(MSVC)
  target_compile_options(hon_core PUBLIC /utf-8 /W4)
endif()
include(CTest)
if(BUILD_TESTING)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  qt_add_executable(hon-tests tests/document_test.cpp)
  target_link_libraries(hon-tests PRIVATE hon_core Qt6::Test)
  qt_add_executable(hon-editor-tests tests/editor_test.cpp)
  target_link_libraries(hon-editor-tests PRIVATE hon_editor Qt6::Test)
  add_test(NAME editor COMMAND hon-editor-tests)
  set_tests_properties(editor PROPERTIES ENVIRONMENT "${HON_TEST_ENV}")
  qt_add_executable(hon-imagegenerator-tests tests/imagegenerator_test.cpp)
  target_link_libraries(hon-imagegenerator-tests PRIVATE hon_editor Qt6::Test)
  add_test(NAME imagegenerator COMMAND hon-imagegenerator-tests)
  set_tests_properties(imagegenerator PROPERTIES ENVIRONMENT "${HON_TEST_ENV}")
  qt_add_executable(hon-layoutguide-tests tests/layoutguide_test.cpp)
  target_link_libraries(hon-layoutguide-tests PRIVATE hon_editor Qt6::Test)
  add_test(NAME layoutguide COMMAND hon-layoutguide-tests)
  qt_add_executable(hon-block-assets-tests tests/block_assets_test.cpp src/pageitem.cpp)
  target_link_libraries(hon-block-assets-tests PRIVATE hon_editor Qt6::Quick Qt6::Qml Qt6::Test)
  add_test(NAME block-assets COMMAND hon-block-assets-tests)
  set_tests_properties(block-assets PROPERTIES ENVIRONMENT "${HON_TEST_ENV}")
  add_test(NAME document COMMAND hon-tests)
  set_tests_properties(document PROPERTIES ENVIRONMENT "${HON_TEST_ENV}")
  qt_add_executable(hon-navigation-tests tests/navigation_test.cpp src/pageitem.cpp src/qmlhost.cpp)
  target_include_directories(hon-navigation-tests PRIVATE src)
  target_compile_definitions(hon-navigation-tests PRIVATE HON_QML_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/qml")
  target_link_libraries(hon-navigation-tests PRIVATE hon_editor Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Test)
  add_test(NAME navigation COMMAND hon-navigation-tests)
  set(HON_NAVIGATION_ENV ${HON_TEST_ENV} "QT_QUICK_BACKEND=software")
  if(APPLE)
    add_dependencies(hon-navigation-tests hon)
    list(APPEND HON_NAVIGATION_ENV "QML_IMPORT_PATH=$<TARGET_BUNDLE_CONTENT_DIR:hon>/Resources/qml")
  endif()
  set_tests_properties(navigation PROPERTIES ENVIRONMENT "${HON_NAVIGATION_ENV}")
endif()
