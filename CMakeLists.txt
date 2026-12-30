cmake_minimum_required(VERSION 3.21)
project(lumen VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ZLIB REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Svg OpenGL Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

# Every QML file, icon and catalog in src/ goes into the binary without a line
# here or in a hand-kept .qrc: the list is regenerated whenever a file is added.
file(GLOB lumen_qml CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR}/src src/*.qml src/icons/*.svg src/i18n/*.json src/fonts/*.ttf)
set(lumen_qrc_body "<RCC>\n  <qresource prefix=\"/\">\n    <file alias=\"lumen.svg\">${CMAKE_SOURCE_DIR}/share/lumen.svg</file>\n    <file alias=\"lumen.png\">${CMAKE_SOURCE_DIR}/share/icons/256x256/lumen.png</file>\n    <file alias=\"lumen-64.png\">${CMAKE_SOURCE_DIR}/share/icons/64x64/lumen.png</file>\n")
foreach(f ${lumen_qml})
  string(APPEND lumen_qrc_body "    <file alias=\"${f}\">${CMAKE_SOURCE_DIR}/src/${f}</file>\n")
endforeach()
string(APPEND lumen_qrc_body "  </qresource>\n</RCC>\n")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/lumen.qrc CONTENT "${lumen_qrc_body}")

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB lumen_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM lumen_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(lumen_core STATIC ${lumen_sources})
target_include_directories(lumen_core PUBLIC src)
target_link_libraries(lumen_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Svg Qt6::OpenGL
  PkgConfig::MPV ZLIB::ZLIB)
target_compile_options(lumen_core PUBLIC -Wall -Wextra)
target_compile_definitions(lumen_core PUBLIC LUMEN_VERSION="${PROJECT_VERSION}")

add_executable(lumen src/main.cpp ${CMAKE_BINARY_DIR}/lumen.qrc)
target_link_libraries(lumen PRIVATE lumen_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
# Every tests/*_tests.cpp is its own test binary, registered by itself, so a
# new test file needs no line here. They load the real QML, so they carry the
# resources too.
file(GLOB lumen_test_sources CONFIGURE_DEPENDS tests/*_tests.cpp)
foreach(test_source ${lumen_test_sources})
  get_filename_component(test_name ${test_source} NAME_WE)
  add_executable(${test_name} ${test_source} ${CMAKE_BINARY_DIR}/lumen.qrc)
  target_link_libraries(${test_name} PRIVATE lumen_core Qt6::Test)
  add_test(NAME ${test_name} COMMAND ${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endforeach()

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS lumen RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/lumen.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/lumen.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
# Raster sizes too: the logo's glow is an SVG blur filter, which some icon
# renderers (Qt's own among them) skip.
foreach(size 16 24 32 48 64 128 256 512)
  install(FILES share/icons/${size}x${size}/lumen.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/lumen)
