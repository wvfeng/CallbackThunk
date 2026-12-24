include(CMakePackageConfigHelpers)
set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/CallbackThunk")
install(TARGETS CallbackThunk EXPORT CallbackThunkTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES README.md README.en.md LICENSE.txt DESTINATION "${CMAKE_INSTALL_DOCDIR}")
install(FILES examples/CMakeLists.txt examples/sort.cpp DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples")
install(EXPORT CallbackThunkTargets
    DESTINATION "${package_dir}"
    NAMESPACE CallbackThunk::)
configure_package_config_file(cmake/CallbackThunkConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/CallbackThunkConfig.cmake"
    INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/CallbackThunkConfigVersion.cmake"
    COMPATIBILITY SameMinorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/CallbackThunkConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/CallbackThunkConfigVersion.cmake"
    DESTINATION "${package_dir}")

if(PROJECT_IS_TOP_LEVEL)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_VENDOR "wvfeng")
    set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE.txt")
    set(CPACK_PACKAGE_CHECKSUM SHA256)
    set(CALLBACK_THUNK_PACKAGE_SUFFIX "" CACHE STRING "Optional runtime and configuration suffix for binary ZIPs")
    set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-windows-x64-msvc-v${MSVC_TOOLSET_VERSION}${CALLBACK_THUNK_PACKAGE_SUFFIX}")
    set(CPACK_SOURCE_GENERATOR ZIP)
    set(CPACK_SOURCE_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-source")
    set(CPACK_SOURCE_IGNORE_FILES
        "/[.]git/" "/[.]vs/" "/[.]idea/" "/[.]cache/" "/out/" "/dist/"
        "/(cmake-)?build[^/]*/" "/CMakeUserPresets[.]json$" "/compile_commands[.]json$")
    include(CPack)
endif()
