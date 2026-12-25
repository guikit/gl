cmake_minimum_required(VERSION 3.21)
project(guikit_gl VERSION 1.0.0 LANGUAGES CXX)

if (PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

option(GUIKIT_GL_BUILD_TESTS "Build GuiKit GLES3 Canvas unit tests" ${PROJECT_IS_TOP_LEVEL})
option(GUIKIT_GL_INSTALL "Enable CMake install targets for guikit_gl" ${PROJECT_IS_TOP_LEVEL})

if (GUIKIT_GL_BUILD_TESTS)
    enable_testing()
endif()

if (NOT TARGET guikit::core)
    if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/guikit/CMakeLists.txt")
        add_subdirectory(third_party/guikit EXCLUDE_FROM_ALL)
    elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../guikit/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../guikit" "${CMAKE_CURRENT_BINARY_DIR}/guikit" EXCLUDE_FROM_ALL)
    else()
        find_package(guikit REQUIRED)
    endif()
endif()

set(GUIKIT_GL_HAS_TEXT OFF)
if (TARGET guikit::text)
    set(GUIKIT_GL_HAS_TEXT ON)
elseif (NOT KEEL_FREESTANDING AND NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    find_package(guikit_text QUIET)
    if (TARGET guikit::text)
        set(GUIKIT_GL_HAS_TEXT ON)
    endif()
endif()

add_library(guikit_gl STATIC
    src/guikit/gl/gl_es3_canvas.cpp
)
add_library(guikit::gl ALIAS guikit_gl)
set_target_properties(guikit_gl PROPERTIES EXPORT_NAME gl)

target_compile_features(guikit_gl PUBLIC cxx_std_20)
target_include_directories(guikit_gl
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(guikit_gl PUBLIC GUIKIT_GL_HAS_ES3=1)
target_link_libraries(guikit_gl PUBLIC guikit::core)
if (GUIKIT_GL_HAS_TEXT AND TARGET guikit::text)
    target_link_libraries(guikit_gl PUBLIC guikit::text)
endif()

set(_GL_STANDALONE_HEADERS ${GUIKIT_GL_BUILD_TESTS})
if (KEEL_FREESTANDING OR CMAKE_SYSTEM_NAME STREQUAL "Generic")
    set(_GL_STANDALONE_HEADERS OFF)
endif()

if (COMMAND keel_enforce_guidelines)
    keel_enforce_guidelines(guikit_gl
        HEADERS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include"
        STANDALONE_HEADERS ${_GL_STANDALONE_HEADERS}
        TEST_NAME guikit_gl_header_purity_scan
    )
endif()

if (GUIKIT_GL_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    install(TARGETS guikit_gl
        EXPORT guikitGlTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/guikit"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(EXPORT guikitGlTargets
        FILE guikitGlTargets.cmake
        NAMESPACE guikit::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/guikit_gl"
    )
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/guikit_glConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/guikit_glConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/guikit_gl"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/guikit_glConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/guikit_glConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/guikit_glConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/guikit_gl"
    )
endif()

if (GUIKIT_GL_BUILD_TESTS AND NOT KEEL_FREESTANDING AND NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    add_executable(test_gl tests/test_gl.cpp)
    target_link_libraries(test_gl PRIVATE guikit::gl)
    if (COMMAND guikit_enforce_guidelines)
        guikit_enforce_guidelines(test_gl)
    endif()
    add_test(NAME gl COMMAND test_gl)
endif()
