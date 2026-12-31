# scripts/build.py calls this. It also gets GenTL.h and yaml-cpp first.
cmake_minimum_required(VERSION 3.25)

# No DLL of Visual C++ is needed next to the .cti file.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(camera_fault_lab VERSION 0.2.0 LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Only 64 bits are supported.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(GENTL_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/build/gentl"
  CACHE PATH "The folder of GenTL.h")

find_package(Threads REQUIRED)

# scripts/get_yaml_cpp.py gets it. Before the options below, which are not for
# the code of others, and with SYSTEM, so that its headers give no warnings.
set(YAML_CPP_BUILD_CONTRIB OFF)
set(YAML_CPP_BUILD_TOOLS OFF)
set(BUILD_TESTING OFF)
add_subdirectory("${CMAKE_SOURCE_DIR}/build/yaml-cpp/source" yaml-cpp
  EXCLUDE_FROM_ALL SYSTEM)
if(MSVC)
  target_compile_options(yaml-cpp PRIVATE /w)  # nor its own code
endif()

if(MSVC)
  add_compile_options(/W4 /WX /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# The camera. It must not see GenTL, so that it can be tested without it.
add_library(camera STATIC
  src/camera/camera.cpp
  src/camera/description.cpp
  src/camera/fault_log.cpp
  src/camera/faults.cpp
  src/camera/pattern.cpp
  src/camera/settings.cpp
  src/camera/video.cpp)
target_include_directories(camera PUBLIC src)
target_link_libraries(camera PRIVATE yaml-cpp::yaml-cpp)

add_library(gentl OBJECT
  src/gentl/call.cpp
  src/gentl/device.cpp
  src/gentl/event.cpp
  src/gentl/library.cpp
  src/gentl/module_description.cpp
  src/gentl/not_implemented.cpp
  src/gentl/port.cpp
  src/gentl/producer.cpp
  src/gentl/stay_loaded.cpp
  src/gentl/stream.cpp)
target_compile_definitions(gentl PUBLIC GCTLIDLL)
target_include_directories(gentl SYSTEM PUBLIC "${GENTL_INCLUDE_DIR}")
target_link_libraries(gentl PUBLIC camera Threads::Threads)

add_library(camera_fault_lab MODULE)
target_link_libraries(camera_fault_lab PRIVATE gentl)
set_target_properties(camera_fault_lab PROPERTIES PREFIX "" SUFFIX ".cti")
if(NOT WIN32)
  # Keep it in memory. src/gentl/stay_loaded.h says why.
  target_link_options(camera_fault_lab PRIVATE LINKER:-z,nodelete)
endif()

enable_testing()

add_executable(camera_test tests/camera_test.cpp)
target_link_libraries(camera_test PRIVATE camera)
add_test(NAME camera COMMAND camera_test)

add_executable(faults_test tests/faults_test.cpp)
target_link_libraries(faults_test PRIVATE camera)
add_test(NAME faults COMMAND faults_test)

add_executable(settings_test tests/settings_test.cpp)
target_link_libraries(settings_test PRIVATE camera)
add_test(NAME settings COMMAND settings_test)

add_executable(video_test tests/video_test.cpp)
target_link_libraries(video_test PRIVATE camera)
add_test(NAME video COMMAND video_test)

add_executable(formats_test tests/formats_test.cpp)
target_link_libraries(formats_test PRIVATE camera)
add_test(NAME formats COMMAND formats_test
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/formats)

add_executable(gentl_test tests/gentl_test.cpp)
target_link_libraries(gentl_test PRIVATE gentl)
add_test(NAME gentl COMMAND gentl_test)
