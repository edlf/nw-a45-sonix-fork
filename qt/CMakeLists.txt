# Sonix Player, Qt Quick interface.
#
# The backend (src/system: audio, decoders, library, Bluetooth, Wi-Fi, power)
# is the same C the LVGL player is built from; this adds a Qt Quick front end
# drawn by the GPU through eglfs on the device.
#
# Host (a PC, for working on the interface; needs a Qt 6 with Quick, such as
# Buildroot's host Qt):
#   cmake -B build-host -S qt -DCMAKE_PREFIX_PATH=<buildroot>/host
#   cmake --build build-host
#   ./build-host/sonix-qt --shot out.png      (renders one frame to a file)
# Device: Buildroot's sonix-qt package.

cmake_minimum_required(VERSION 3.21)
project(sonix_qt LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SONIX_HOST "Build for a PC (no device paths touched)" OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui GuiPrivate Qml Quick QuickControls2 Svg)
find_package(PkgConfig REQUIRED)

set(BACKEND_PKGS freetype2 opusfile wavpack openssl fdk-aac sndfile zlib sqlite3 alsa)
if(NOT SONIX_HOST)
    list(APPEND BACKEND_PKGS speexdsp libdrm)
endif()
pkg_check_modules(BACKEND REQUIRED IMPORTED_TARGET ${BACKEND_PKGS})

set(TOP ${CMAKE_CURRENT_SOURCE_DIR}/..)

# --- The backend: src/system, C, no interface code ----------------------------
file(GLOB_RECURSE BACKEND_SRCS CONFIGURE_DEPENDS ${TOP}/src/system/*.c)

add_library(sonixbackend STATIC ${BACKEND_SRCS})
target_include_directories(sonixbackend PUBLIC ${TOP})
target_compile_definitions(sonixbackend PUBLIC _FILE_OFFSET_BITS=64)
if(SONIX_HOST)
    target_compile_definitions(sonixbackend PUBLIC HOST_BUILD=1 SONIX_HOST=1)
endif()
target_compile_options(sonixbackend PRIVATE -Wall -Wno-unused-function -Wno-format-truncation -Wno-stringop-truncation)
find_package(Threads REQUIRED)
target_link_libraries(sonixbackend PUBLIC PkgConfig::BACKEND Threads::Threads m dl)

# --- The interface -------------------------------------------------------------
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(sonix-qt
    src/main.cpp
    src/app.cpp src/app.h
    src/uihooks.cpp
    src/display.cpp
    src/screenshot.cpp
    src/services.cpp src/services.h
    src/player.cpp src/player.h
    src/library.cpp src/library.h
    src/librarymodel.cpp src/librarymodel.h
    src/settings.cpp src/settings.h
    src/status.cpp src/status.h
    src/artprovider.cpp src/artprovider.h
    src/translator.cpp src/translator.h
)

file(GLOB QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/*.qml)
set_source_files_properties(qml/Look.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# At the module's root in the resources, beside its qmldir: from a
# subdirectory the files would import that directory (no qmldir, so Look
# would not be a singleton there) instead of the module.
foreach(f ${QML_FILES})
    get_filename_component(name ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

qt_add_qml_module(sonix-qt
    URI Sonix
    VERSION 1.0
    QML_FILES ${QML_FILES}
)

# The icons (Lucide, monochrome): Qt Quick Controls tint them with icon.color.
file(GLOB ICON_FILES CONFIGURE_DEPENDS ${TOP}/assets/icons/*.svg)
qt_add_resources(sonix-qt icons
    PREFIX /icons
    BASE ${TOP}/assets/icons
    FILES ${ICON_FILES}
)

target_link_libraries(sonix-qt PRIVATE sonixbackend
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::GuiPrivate)
# On a PC the resource tree is found relative to the working directory, as
# usr/resource/sonix (src/system/core/respath.h).
if(SONIX_HOST)
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/usr/resource)
    file(CREATE_LINK ${TOP}/assets/sonix ${CMAKE_BINARY_DIR}/usr/resource/sonix SYMBOLIC)
endif()

install(TARGETS sonix-qt RUNTIME DESTINATION bin)
