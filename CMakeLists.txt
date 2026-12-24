cmake_minimum_required(VERSION 3.21...3.25)
set(CALLBACK_THUNK_VERSION "0.2.0" CACHE STRING "Numeric version for the CMake and ZIP packages")
project(CallbackThunk VERSION "${CALLBACK_THUNK_VERSION}"
    DESCRIPTION "Bind C++17 callables to plain function pointers"
    LANGUAGES CXX)

set(CALLBACK_THUNK_BACKEND "AUTO" CACHE STRING "Callback backend (AUTO, STATIC, NATIVE)")
set_property(CACHE CALLBACK_THUNK_BACKEND PROPERTY STRINGS AUTO STATIC NATIVE)
string(TOUPPER "${CALLBACK_THUNK_BACKEND}" callback_thunk_backend)
set(callback_thunk_native_available OFF)
if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8
   AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X64|AMD64)$")
    set(callback_thunk_native_available ON)
endif()
if(callback_thunk_backend STREQUAL "AUTO")
    if(callback_thunk_native_available)
        set(callback_thunk_backend NATIVE)
    else()
        set(callback_thunk_backend STATIC)
    endif()
endif()
message(STATUS "CallbackThunk backend: ${callback_thunk_backend}")

include(GNUInstallDirs)
option(CALLBACK_THUNK_BUILD_EXAMPLES "Build the callback example" ${PROJECT_IS_TOP_LEVEL})
option(CALLBACK_THUNK_INSTALL "Generate install and package rules" ${PROJECT_IS_TOP_LEVEL})

if(callback_thunk_backend STREQUAL "NATIVE")
    if(NOT callback_thunk_native_available)
        message(FATAL_ERROR "NATIVE requires the Windows x64 MSVC ABI. Select STATIC or AUTO.")
    endif()
    add_library(CallbackThunk STATIC src/thunk_win64.cpp)
    target_compile_options(CallbackThunk PRIVATE /W4 /permissive-)
    target_compile_definitions(CallbackThunk PUBLIC CALLBACK_THUNK_USE_NATIVE=1)
    set_target_properties(CallbackThunk PROPERTIES
        CXX_EXTENSIONS OFF
        DEBUG_POSTFIX d
        MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
    set(callback_thunk_scope PUBLIC)
elseif(callback_thunk_backend STREQUAL "STATIC")
    add_library(CallbackThunk INTERFACE)
    set(callback_thunk_scope INTERFACE)
else()
    message(FATAL_ERROR "CALLBACK_THUNK_BACKEND must be AUTO, STATIC or NATIVE")
endif()
add_library(CallbackThunk::CallbackThunk ALIAS CallbackThunk)
target_compile_features(CallbackThunk ${callback_thunk_scope} cxx_std_17)
target_include_directories(CallbackThunk ${callback_thunk_scope}
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")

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
