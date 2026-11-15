cmake_minimum_required(VERSION 3.25)
project(ground-station LANGUAGES CXX)

# Without a build type CMake compiles with no optimization at all, which makes the
# chart drawing several times slower. Override with -DCMAKE_BUILD_TYPE=Debug when needed.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.9 REQUIRED COMPONENTS Widgets SerialPort)

set(UAV_PROTOCOL_DIR ${CMAKE_SOURCE_DIR}/../uav-protocol CACHE PATH "uav-protocol checkout")
add_subdirectory(${UAV_PROTOCOL_DIR} uav-protocol)
qt_standard_project_setup()          # turns on AUTOMOC

file(GLOB_RECURSE SRC CONFIGURE_DEPENDS src/*.cpp src/*.hpp)

# Native window chrome (glass, transparent title bar) is AppKit code in Objective-C++
if(APPLE)
  enable_language(OBJCXX)
  list(APPEND SRC src/platform/NativeWindow_mac.mm src/platform/Gamepad_mac.mm)
endif()

qt_add_executable(ground-station ${SRC})
target_include_directories(ground-station PRIVATE src)
target_compile_options(ground-station PRIVATE -Wall -Wextra)

set_target_properties(ground-station PROPERTIES MACOSX_BUNDLE ON)

target_link_libraries(ground-station PRIVATE Qt6::Widgets Qt6::SerialPort uav::protocol)
if(APPLE)
  target_link_libraries(ground-station PRIVATE "-framework AppKit" "-framework GameController")
endif()
