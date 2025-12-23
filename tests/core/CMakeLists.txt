# ==================== Test: ZarrMetadata ====================
add_qt_test(test_ZarrMetadata
    test_ZarrMetadata.cpp
)

# ==================== Test: ZarrChunkReader ====================
add_qt_test(test_ZarrChunkReader
    test_ZarrChunkReader.cpp
    ${CMAKE_SOURCE_DIR}/src/core/ZarrChunkReader.cpp
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/ZarrChunkReader.h
)

target_include_directories(test_ZarrChunkReader
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${BLOSC_INCLUDE_DIR}
)

set_property(TARGET test_ZarrChunkReader PROPERTY AUTOMOC ON)

target_link_libraries(test_ZarrChunkReader
    PRIVATE
        ${BLOSC_LIBRARY}
)

# ==================== Test: ZarrManager ====================
add_qt_test(test_ZarrManager
    test_ZarrManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/ZarrManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/ZarrChunkReader.cpp
    ${CMAKE_SOURCE_DIR}/src/core/HeatmapLoadWorker.cpp
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/ZarrManager.h
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/ZarrChunkReader.h
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/HeatmapLoadWorker.h
)

target_include_directories(test_ZarrManager
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${BLOSC_INCLUDE_DIR}
)

set_property(TARGET test_ZarrManager PROPERTY AUTOMOC ON)

target_link_libraries(test_ZarrManager
    PRIVATE
        ${BLOSC_LIBRARY}
)

# ==================== Test: HeatmapLoadWorker ====================
add_qt_test(test_HeatmapLoadWorker
    test_HeatmapLoadWorker.cpp
    ${CMAKE_SOURCE_DIR}/src/core/HeatmapLoadWorker.cpp
    ${CMAKE_SOURCE_DIR}/src/core/ZarrManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/ZarrChunkReader.cpp
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/HeatmapLoadWorker.h
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/ZarrManager.h
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/ZarrChunkReader.h
)

target_include_directories(test_HeatmapLoadWorker
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${BLOSC_INCLUDE_DIR}
)

set_property(TARGET test_HeatmapLoadWorker PROPERTY AUTOMOC ON)

target_link_libraries(test_HeatmapLoadWorker
    PRIVATE
        ${BLOSC_LIBRARY}
)