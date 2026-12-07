# Standalone build of the mod's pure C++ core (Domain and Application layers).
# Unreal builds the same sources through the mod plugin; this build exists so the
# core compiles and its tests run outside the engine, in seconds.
cmake_minimum_required(VERSION 3.28)
project(FieldSurveyorCore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no C++20 modules here; skips a scan step per file

option(FS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

# Unreal compiles plugin code with exceptions and RTTI off, so the core must too.
function(fs_set_compile_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /GR- $<$<BOOL:${FS_WARNINGS_AS_ERRORS}>:/WX>)
  else()
    # -Wno-missing-field-initializers: value structs have default member initializers,
    # so leaving trailing fields out of an aggregate initializer is intended.
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow
      -Wno-missing-field-initializers
      $<$<BOOL:${FS_WARNINGS_AS_ERRORS}>:-Werror>)
  endif()
endfunction()

# --- Core library -----------------------------------------------------------
file(GLOB_RECURSE FS_CORE_SOURCES CONFIGURE_DEPENDS
  Source/FieldSurveyorCore/Domain/*.cpp
  Source/FieldSurveyorCore/Application/*.cpp)

add_library(FieldSurveyorCore STATIC ${FS_CORE_SOURCES})
target_include_directories(FieldSurveyorCore PUBLIC Source/FieldSurveyorCore)
fs_set_compile_options(FieldSurveyorCore)
if(MSVC)
  target_compile_options(FieldSurveyorCore PRIVATE /EHs-c-)
else()
  target_compile_options(FieldSurveyorCore PRIVATE -fno-exceptions -fno-rtti)
endif()

# --- Tests ------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
  # Fedora: catch-devel. Source download as fallback.
  find_package(Catch2 3 QUIET)
  if(NOT Catch2_FOUND)
    include(FetchContent)
    FetchContent_Declare(Catch2
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.16.0
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
  endif()

  file(GLOB_RECURSE FS_TEST_SOURCES CONFIGURE_DEPENDS Tests/*.cpp)
  add_executable(FieldSurveyorCoreTests ${FS_TEST_SOURCES})
  target_include_directories(FieldSurveyorCoreTests PRIVATE Tests)
  target_link_libraries(FieldSurveyorCoreTests PRIVATE FieldSurveyorCore Catch2::Catch2WithMain)
  fs_set_compile_options(FieldSurveyorCoreTests)

  include(Catch)
  catch_discover_tests(FieldSurveyorCoreTests)
endif()
