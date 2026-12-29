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

shriek_add_test(test_audio_file_filter
    test_audio_file_filter.cpp
    ${PROJECT_SOURCE_DIR}/src/library/AudioFileFilter.h
    ${PROJECT_SOURCE_DIR}/src/library/AudioFileFilter.cpp
)
target_link_libraries(test_audio_file_filter PRIVATE
    Qt6::Core
    Qt6::Test
)

shriek_add_test(test_settings
    test_settings.cpp
    ${PROJECT_SOURCE_DIR}/src/app/Settings.h
    ${PROJECT_SOURCE_DIR}/src/app/Settings.cpp
)
target_link_libraries(test_settings PRIVATE
    Qt6::Core
    Qt6::Test
)

shriek_add_test(test_models
    test_models.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/LibraryTreeModel.h
    ${PROJECT_SOURCE_DIR}/src/ui/LibraryTreeModel.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/TrackListModel.h
    ${PROJECT_SOURCE_DIR}/src/ui/TrackListModel.cpp
    ${PROJECT_SOURCE_DIR}/src/ui/PlaylistTracksModel.h
    ${PROJECT_SOURCE_DIR}/src/ui/PlaylistTracksModel.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Track.h
)
target_link_libraries(test_models PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
)
set_tests_properties(test_models PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

shriek_add_test(test_mpris_service
    test_mpris_service.cpp
    ${PROJECT_SOURCE_DIR}/src/desktop/MprisService.h
    ${PROJECT_SOURCE_DIR}/src/desktop/MprisService.cpp
    ${PROJECT_SOURCE_DIR}/src/library/Track.h
)
target_link_libraries(test_mpris_service PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Test
)

shriek_add_test(test_audio_player
    test_audio_player.cpp
    ${PROJECT_SOURCE_DIR}/src/audio/AudioPlayer.h
    ${PROJECT_SOURCE_DIR}/src/audio/AudioPlayer.cpp
)
target_link_libraries(test_audio_player PRIVATE
    Qt6::Core
    Qt6::Test
    PkgConfig::MPV
)
