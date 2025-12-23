cmake_minimum_required(VERSION 3.19)

# Set vcpkg toolchain BEFORE project() (if not already set)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    if(EXISTS "C:/vcpkg/scripts/buildsystems/vcpkg.cmake")
        set(CMAKE_TOOLCHAIN_FILE "C:/vcpkg/scripts/buildsystems/vcpkg.cmake"
            CACHE STRING "vcpkg toolchain file")
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/vcpkg/scripts/buildsystems/vcpkg.cmake")
        set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/vcpkg/scripts/buildsystems/vcpkg.cmake"
            CACHE STRING "vcpkg toolchain file")
    endif()
endif()

project(Map_Spec VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Qt6
if(WIN32)
    list(APPEND CMAKE_PREFIX_PATH "C:/Qt/6.9.3/msvc2022_64")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets PrintSupport)

if(NOT DEFINED ENV{CI})
    find_package(Qt6 COMPONENTS LinguistTools)
endif()

# Qt setup
qt_standard_project_setup()

# ==================== Blosc Detection (Cross-Platform) ====================

if(WIN32)
    # Windows: vcpkg installation
    if(DEFINED CMAKE_TOOLCHAIN_FILE)
        # Check vcpkg build directory first (CI builds)
        if(EXISTS "${CMAKE_BINARY_DIR}/vcpkg_installed/x64-windows")
            set(BLOSC_ROOT "${CMAKE_BINARY_DIR}/vcpkg_installed/x64-windows")
        elseif(EXISTS "${_VCPKG_INSTALLED_DIR}/x64-windows")
            set(BLOSC_ROOT "${_VCPKG_INSTALLED_DIR}/x64-windows")
        elseif(EXISTS "C:/vcpkg/installed/x64-windows")
            set(BLOSC_ROOT "C:/vcpkg/installed/x64-windows")
        else()
            message(FATAL_ERROR "Blosc not found. Install with: vcpkg install blosc:x64-windows")
        endif()

        set(BLOSC_INCLUDE_DIR "${BLOSC_ROOT}/include")
        set(BLOSC_LIBRARY "${BLOSC_ROOT}/lib/blosc.lib")
        set(BLOSC_DLL "${BLOSC_ROOT}/bin/blosc.dll")

        if(NOT EXISTS "${BLOSC_INCLUDE_DIR}/blosc.h")
            message(FATAL_ERROR "Blosc header not found at ${BLOSC_INCLUDE_DIR}/blosc.h")
        endif()
        if(NOT EXISTS "${BLOSC_LIBRARY}")
            message(FATAL_ERROR "Blosc library not found at ${BLOSC_LIBRARY}")
        endif()

        message(STATUS "Found Blosc (vcpkg):")
        message(STATUS "  Include: ${BLOSC_INCLUDE_DIR}")
        message(STATUS "  Library: ${BLOSC_LIBRARY}")
        message(STATUS "  DLL: ${BLOSC_DLL}")
    else()
        message(FATAL_ERROR "On Windows, please use vcpkg toolchain to install Blosc")
    endif()

elseif(UNIX)
    # Linux/macOS: system package manager
    find_path(BLOSC_INCLUDE_DIR blosc.h
        PATHS
            /usr/include
            /usr/local/include
            /opt/homebrew/include
            /usr/local/opt/c-blosc/include
    )

    find_library(BLOSC_LIBRARY
        NAMES blosc libblosc
        PATHS
            /usr/lib
            /usr/local/lib
            /opt/homebrew/lib
            /usr/local/opt/c-blosc/lib
            /usr/lib/x86_64-linux-gnu
    )

    if(NOT BLOSC_INCLUDE_DIR)
        message(FATAL_ERROR "Blosc not found. Install with:\n"
                            "  Ubuntu/Debian: sudo apt install libblosc-dev\n"
                            "  Fedora/RHEL:   sudo dnf install blosc-devel\n"
                            "  macOS:         brew install c-blosc")
    endif()

    if(NOT BLOSC_LIBRARY)
        message(FATAL_ERROR "Blosc library not found")
    endif()

    message(STATUS "Found Blosc (system):")
    message(STATUS "  Include: ${BLOSC_INCLUDE_DIR}")
    message(STATUS "  Library: ${BLOSC_LIBRARY}")

else()
    message(FATAL_ERROR "Unsupported platform")
endif()

# ===========================================================================

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/external/qcustomplot)
include_directories(${BLOSC_INCLUDE_DIR})

# QCustomPlot from external directory
set(QCUSTOMPLOT_SOURCES
    ${CMAKE_SOURCE_DIR}/external/qcustomplot/qcustomplot.cpp
)
set(QCUSTOMPLOT_HEADERS
    ${CMAKE_SOURCE_DIR}/external/qcustomplot/qcustomplot.h
)

# Source files
qt_add_executable(Map_Spec
    WIN32 MACOSX_BUNDLE
    # Main application files
    main.cpp
    mainwindow.cpp
    mainwindow.h

    # Core headers
    include/Map_Spec/core/ZarrMetadata.h
    include/Map_Spec/core/ZarrChunkReader.h
    include/Map_Spec/core/ZarrManager.h
    include/Map_Spec/core/HeatmapLoadWorker.h

    # Core implementations
    src/core/ZarrChunkReader.cpp
    src/core/ZarrManager.cpp
    src/core/HeatmapLoadWorker.cpp

    # UI headers
    include/Map_Spec/ui/HeatmapWidget.h
    include/Map_Spec/ui/SpectrumWidget.h
    include/Map_Spec/ui/VoltageLineEdit.h
    include/Map_Spec/ui/Polygon.h

    # UI implementations
    src/ui/HeatmapWidget.cpp
    src/ui/SpectrumWidget.cpp
    src/ui/VoltageLineEdit.cpp
    src/ui/Polygon.cpp

    # QCustomPlot (from external directory)
    ${QCUSTOMPLOT_SOURCES}
    ${QCUSTOMPLOT_HEADERS}
)

# Translations (skip in CI to avoid path issues with qt_add_translations)
if(NOT DEFINED ENV{CI})
    if(TARGET Qt6::LinguistTools)
        qt_add_translations(
            TARGETS Map_Spec
            TS_FILES Map_Spec_en_DE.ts
        )
    else()
        message(STATUS "Qt6::LinguistTools not found, skipping translations")
    endif()
else()
    message(STATUS "Skipping qt_add_translations in CI environment")
endif()

# Link libraries
target_link_libraries(Map_Spec
    PRIVATE
        Qt6::Core
        Qt6::Widgets
        Qt6::PrintSupport  # Required for QCustomPlot
        ${BLOSC_LIBRARY}
)

# Copy Blosc DLL to build directory (Windows only)
if(WIN32 AND DEFINED BLOSC_DLL)
    add_custom_command(TARGET Map_Spec POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BLOSC_DLL}"
            "$<TARGET_FILE_DIR:Map_Spec>"
        COMMENT "Copying Blosc DLL to output directory"
    )
endif()

# Copy stylesheet to build directory
add_custom_command(TARGET Map_Spec POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/dark_theme.qss"
        "$<TARGET_FILE_DIR:Map_Spec>/dark_theme.qss"
    COMMENT "Copying stylesheet to output directory"
)

# Deploy Qt dependencies after build (for development/testing)
if(WIN32)
    find_program(WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt
        HINTS "${Qt6_DIR}/../../../bin"
    )

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET Map_Spec POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --debug
                --no-compiler-runtime
                --no-translations
                "$<TARGET_FILE:Map_Spec>"
            COMMENT "Deploying Qt libraries to build directory..."
            VERBATIM
        )
        message(STATUS "windeployqt will run automatically after build")
    else()
        message(WARNING "windeployqt not found at ${Qt6_DIR}/../../../bin")
    endif()
endif()

# Enable warnings
if(MSVC)
    target_compile_options(Map_Spec PRIVATE /W3)
else()
    target_compile_options(Map_Spec PRIVATE -Wall -Wextra)
endif()

# Installation
include(GNUInstallDirs)

install(TARGETS Map_Spec
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Install stylesheet
install(FILES "${CMAKE_SOURCE_DIR}/dark_theme.qss"
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Qt deployment for install
if(Qt6_VERSION VERSION_LESS "6.5.0")
    # Qt 6.4 and below uses FILENAME_VARIABLE
    qt6_generate_deploy_app_script(
        TARGET Map_Spec
        FILENAME_VARIABLE deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
else()
    # Qt 6.5+ uses OUTPUT_SCRIPT
    qt6_generate_deploy_app_script(
        TARGET Map_Spec
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
endif()
install(SCRIPT ${deploy_script})

# ============================================
#  TESTING CONFIGURATION
# ============================================

option(BUILD_TESTING "Build the testing tree" ON)

if(BUILD_TESTING)
    enable_testing()

    # Find Qt Test module for tests
    find_package(Qt6 REQUIRED COMPONENTS Test)

    # Add tests subdirectory
    add_subdirectory(tests)

    message(STATUS "")
    message(STATUS "========================================")
    message(STATUS "Testing enabled!")
    message(STATUS "  Build tests: cmake --build . --target all")
    message(STATUS "  Run tests:   ctest --output-on-failure")
    message(STATUS "========================================")
    message(STATUS "")
endif()

# ============================================
# CPACK PACKAGING (Built into CMake)
# ============================================

set(CPACK_PACKAGE_NAME "Map_Spec")
set(CPACK_PACKAGE_VENDOR "Your Name")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Advanced scientific data analysis tool for Map_Spec mapping")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Map_Spec")

if(WIN32)
    # Creates ZIP package
    set(CPACK_GENERATOR "ZIP")
    set(CPACK_PACKAGE_FILE_NAME "Map_Spec_v${PROJECT_VERSION}_Windows_x64")
endif()

include(CPack)

message(STATUS "")
message(STATUS "========================================")
message(STATUS "To create distributable package:")
message(STATUS "  1. cmake --build . --config Release")
message(STATUS "  2. cd build")
message(STATUS "  3. cpack -C Release")
message(STATUS "========================================")
message(STATUS "")
