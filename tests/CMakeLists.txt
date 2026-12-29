function(shriek_add_test target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_compile_options(${target} PRIVATE
        $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>:-Wall -Wextra -Wpedantic>
    )
    add_test(NAME ${target} COMMAND ${target})
endfunction()

shriek_add_test(test_playback_queue
    test_playback_queue.cpp
    ${PROJECT_SOURCE_DIR}/src/audio/PlaybackQueue.h
    ${PROJECT_SOURCE_DIR}/src/audio/PlaybackQueue.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Track.h
)
target_link_libraries(test_playback_queue PRIVATE
    Qt6::Core
    Qt6::Test
)

shriek_add_test(test_library_db
    test_library_db.cpp
    ${PROJECT_SOURCE_DIR}/src/library/LibraryDb.h
    ${PROJECT_SOURCE_DIR}/src/library/LibraryDb.cpp
    ${PROJECT_SOURCE_DIR}/src/library/LibraryScanner.h
    ${PROJECT_SOURCE_DIR}/src/library/LibraryScanner.cpp
    ${PROJECT_SOURCE_DIR}/src/library/AudioFileFilter.h
    ${PROJECT_SOURCE_DIR}/src/library/AudioFileFilter.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Track.h
)
target_link_libraries(test_library_db PRIVATE
    Qt6::Core
    Qt6::Test
    PkgConfig::TAGLIB
    PkgConfig::SQLITE3
)

shriek_add_test(test_cover_cache
    test_cover_cache.cpp
    ${PROJECT_SOURCE_DIR}/src/library/CoverCache.h
    ${PROJECT_SOURCE_DIR}/src/library/CoverCache.cpp
)
target_link_libraries(test_cover_cache PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    PkgConfig::TAGLIB
)
set_tests_properties(test_cover_cache PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
