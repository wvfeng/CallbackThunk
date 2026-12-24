cmake_minimum_required(VERSION 3.21)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(CallbackThunkExample LANGUAGES CXX)
    find_package(CallbackThunk CONFIG REQUIRED)
endif()

add_executable(callback_thunk_example sort.cpp)
target_link_libraries(callback_thunk_example PRIVATE CallbackThunk::CallbackThunk)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    enable_testing()
    add_test(NAME installed.qsort COMMAND callback_thunk_example)
endif()
