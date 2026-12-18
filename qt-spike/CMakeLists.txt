cmake_minimum_required(VERSION 3.21)
project(qt_spike LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(qt-spike main.cpp)

# QML compiled ahead of time (Qt Quick Compiler), as the real player will be.
qt_add_qml_module(qt-spike
    URI Spike
    VERSION 1.0
    QML_FILES Main.qml
)

target_link_libraries(qt-spike PRIVATE Qt6::Gui Qt6::Quick)
install(TARGETS qt-spike RUNTIME DESTINATION bin)
install(PROGRAMS qt-spike.sh DESTINATION bin)
