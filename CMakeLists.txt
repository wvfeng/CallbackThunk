cmake_minimum_required(VERSION 3.21...3.25)
set(CALLBACK_THUNK_VERSION "0.1.0" CACHE STRING "Numeric version for the CMake and ZIP packages")
project(CallbackThunk VERSION "${CALLBACK_THUNK_VERSION}"
    DESCRIPTION "Bind C++ callables to plain function pointers on Windows x64"
    LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
   OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X64|AMD64)$")
    message(FATAL_ERROR "CallbackThunk requires Windows x64 and the MSVC ABI. Use an x64 toolchain.")
endif()

include(GNUInstallDirs)
option(CALLBACK_THUNK_BUILD_EXAMPLES "Build the callback example" ${PROJECT_IS_TOP_LEVEL})
option(CALLBACK_THUNK_INSTALL "Generate install and package rules" ${PROJECT_IS_TOP_LEVEL})

add_library(CallbackThunk STATIC
    src/thunk_win64.cpp
    include/callback_thunk/callback.hpp
    include/Delegate.hpp)
add_library(CallbackThunk::CallbackThunk ALIAS CallbackThunk)
target_compile_features(CallbackThunk PUBLIC cxx_std_17)
target_compile_options(CallbackThunk PRIVATE /W4 /permissive-)
target_include_directories(CallbackThunk PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(CallbackThunk PROPERTIES
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX d
    MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

if(CALLBACK_THUNK_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()

if(CALLBACK_THUNK_INSTALL)
    include(cmake/install.cmake)
endif()
