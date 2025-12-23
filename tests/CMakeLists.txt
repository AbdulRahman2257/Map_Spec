cmake_minimum_required(VERSION 3.19)
if(WIN32)
    list(APPEND CMAKE_PREFIX_PATH "C:/Qt/6.9.3/msvc2022_64") # change the Qt path as needed
endif()
# Find Qt Test module
find_package(Qt6 REQUIRED COMPONENTS Test Core)

enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${BLOSC_INCLUDE_DIR}
)

macro(add_qt_test TEST_NAME)
    add_executable(${TEST_NAME} ${ARGN})

    target_link_libraries(${TEST_NAME}
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})

    set_tests_properties(${TEST_NAME} PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    )

    # On Windows, copy Blosc DLL to test directory
    if(WIN32 AND BLOSC_DLL)
        add_custom_command(TARGET ${TEST_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${BLOSC_DLL}"
                "$<TARGET_FILE_DIR:${TEST_NAME}>"
            COMMENT "Copying Blosc DLL to test directory"
        )
    endif()
endmacro()

add_subdirectory(core)
# add_subdirectory(ui)  # future UI tests can be added here


