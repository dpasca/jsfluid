cmake_minimum_required(VERSION 3.24)

project(jsfluid VERSION 1.0.0 LANGUAGES C CXX)

# A plain single-config configure should produce the build people actually want to run.
# Explicit -DCMAKE_BUILD_TYPE values and multi-config generators remain untouched.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

option(JSFLUID_BUILD_VIEWER "Build the interactive GLFW/OpenGL viewer" ON)
option(JSFLUID_BUILD_TESTS "Build the headless numerical test suite" ON)
option(JSFLUID_BUILD_LEGACY "Build the preserved Windows-only GLUT sample" OFF)
option(JSFLUID_WARNINGS_AS_ERRORS "Treat warnings in project-owned code as errors" OFF)
option(JSFLUID_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

add_library(jsfluid_project_options INTERFACE)
target_compile_features(jsfluid_project_options INTERFACE cxx_std_20)

if(MSVC)
    target_compile_options(jsfluid_project_options INTERFACE /W4 /permissive-)
    if(JSFLUID_WARNINGS_AS_ERRORS)
        target_compile_options(jsfluid_project_options INTERFACE /WX)
    endif()
else()
    target_compile_options(jsfluid_project_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
    )
    if(JSFLUID_WARNINGS_AS_ERRORS)
        target_compile_options(jsfluid_project_options INTERFACE -Werror)
    endif()
endif()

if(JSFLUID_ENABLE_SANITIZERS)
    if(MSVC)
        message(FATAL_ERROR "JSFLUID_ENABLE_SANITIZERS currently requires Clang or GCC")
    endif()
    target_compile_options(jsfluid_project_options INTERFACE
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
    )
    target_link_options(jsfluid_project_options INTERFACE -fsanitize=address,undefined)
endif()

add_library(jsfluid_cpu STATIC
    src/jsfluid/app_config.cpp
    src/jsfluid/cpu_solver.cpp
    src/jsfluid/fluid_grid.cpp
    src/jsfluid/scenario.cpp
)
add_library(jsfluid::cpu ALIAS jsfluid_cpu)
target_include_directories(jsfluid_cpu
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(jsfluid_cpu PUBLIC jsfluid_project_options)
set_target_properties(jsfluid_cpu PROPERTIES CXX_EXTENSIONS NO)

add_executable(jsfluid_headless apps/jsfluid_headless.cpp)
target_link_libraries(jsfluid_headless PRIVATE jsfluid::cpu jsfluid_project_options)
set_target_properties(jsfluid_headless PROPERTIES CXX_EXTENSIONS NO)

add_executable(jsfluid_benchmark apps/jsfluid_benchmark.cpp)
target_link_libraries(jsfluid_benchmark PRIVATE jsfluid::cpu jsfluid_project_options)
set_target_properties(jsfluid_benchmark PROPERTIES CXX_EXTENSIONS NO)

if(JSFLUID_BUILD_VIEWER)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/externals/glfw/CMakeLists.txt")
        message(FATAL_ERROR
            "The GLFW submodule is missing. From the repository root run: "
            "git submodule update --init --recursive"
        )
    endif()

    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(externals/glfw EXCLUDE_FROM_ALL)

    find_package(OpenGL REQUIRED)

    add_library(jsfluid_glad STATIC third_party/glad/src/gl.c)
    target_include_directories(jsfluid_glad PUBLIC third_party/glad/include)
    set_target_properties(jsfluid_glad PROPERTIES
        C_STANDARD 11
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )

    add_executable(jsfluid_viewer
        apps/jsfluid_viewer.cpp
        src/viewer/app.cpp
        src/viewer/renderer_gl.cpp
    )
    target_include_directories(jsfluid_viewer PRIVATE src)
    target_link_libraries(jsfluid_viewer PRIVATE
        jsfluid::cpu
        jsfluid_glad
        glfw
        OpenGL::GL
        jsfluid_project_options
    )
    if(APPLE)
        target_compile_definitions(jsfluid_viewer PRIVATE GL_SILENCE_DEPRECATION)
    endif()
    target_compile_definitions(jsfluid_viewer PRIVATE
        $<$<CONFIG:Debug>:JSFLUID_DEBUG_OPENGL=1>
    )
    set_target_properties(jsfluid_viewer PROPERTIES CXX_EXTENSIONS NO)
endif()

if(JSFLUID_BUILD_LEGACY)
    if(NOT WIN32)
        message(FATAL_ERROR
            "JSFLUID_BUILD_LEGACY is preserved for Windows reference builds only. "
            "Use JSFLUID_BUILD_LEGACY=OFF for the portable modern build."
        )
    endif()

    find_package(OpenGL REQUIRED)
    add_executable(jsfluid_legacy
        JSFluid_Original/jsfluid_demo.cpp
        JSFluid_Original/jsfluid_solver.cpp
    )
    target_include_directories(jsfluid_legacy PRIVATE externals/glut)
    target_link_libraries(jsfluid_legacy PRIVATE
        OpenGL::GL
        OpenGL::GLU
        "${CMAKE_CURRENT_SOURCE_DIR}/externals/glut/glut32.lib"
    )
endif()

if(JSFLUID_BUILD_TESTS)
    include(CTest)
    add_executable(jsfluid_tests tests/solver_tests.cpp)
    target_link_libraries(jsfluid_tests PRIVATE jsfluid::cpu jsfluid_project_options)
    set_target_properties(jsfluid_tests PROPERTIES CXX_EXTENSIONS NO)
    add_test(NAME jsfluid_solver_tests COMMAND jsfluid_tests)
    set_tests_properties(jsfluid_solver_tests PROPERTIES TIMEOUT 120)
endif()
