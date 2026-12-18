cmake_minimum_required(VERSION 3.20)
project(school_timetable LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(school_timetable_enable_msvc_debug_info target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /EHsc "$<$<CONFIG:Debug>:/Zi>")
  endif()
endfunction()

function(school_timetable_enable_msvc_executable_debugging target)
  school_timetable_enable_msvc_debug_info(${target})
  if(MSVC)
    target_link_options(${target} PRIVATE "$<$<CONFIG:Debug>:/DEBUG:FULL>")
    set_target_properties(${target} PROPERTIES
      VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
  endif()
endfunction()

add_subdirectory(cpp)
if(NOT SKBUILD)
  install(TARGETS school_timetable_core ARCHIVE DESTINATION lib)
  install(DIRECTORY cpp/school_timetable DESTINATION include FILES_MATCHING PATTERN "*.hpp")

  add_executable(school_timetable_demo main.cpp demo/demo_generator.cpp)
  target_include_directories(school_timetable_demo PRIVATE demo)
  target_link_libraries(school_timetable_demo PRIVATE school_timetable_core)
  school_timetable_enable_msvc_executable_debugging(school_timetable_demo)
  set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT school_timetable_demo)
endif()

option(SCHOOL_TIMETABLE_BUILD_PYTHON_BINDINGS "Build the optional pybind11 interface" OFF)
if(SCHOOL_TIMETABLE_BUILD_PYTHON_BINDINGS)
  find_package(Python 3.10 COMPONENTS Interpreter Development.Module REQUIRED)
  find_package(pybind11 CONFIG REQUIRED)
  pybind11_add_module(_core cpp/school_timetable/bindings.cpp)
  target_link_libraries(_core PRIVATE school_timetable_core)
  school_timetable_enable_msvc_executable_debugging(_core)
  install(TARGETS _core DESTINATION school_timetable)
endif()
