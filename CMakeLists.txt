cmake_minimum_required(VERSION 3.21)
project(shriek LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(PkgConfig REQUIRED)

pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib)
pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)

qt_standard_project_setup()

qt_add_executable(shriek
    src/main.cpp
    src/app/AppIcon.h
    src/app/AppIcon.cpp
    src/app/MainWindow.h
    src/app/MainWindow.cpp
    src/app/Settings.h
    src/app/Settings.cpp
    src/app/Theme.h
    src/app/Theme.cpp
    src/desktop/MprisService.h
    src/desktop/MprisService.cpp
    src/audio/AudioPlayer.h
    src/audio/AudioPlayer.cpp
    src/audio/PlaybackQueue.h
    src/audio/PlaybackQueue.cpp
    src/library/Track.h
    src/library/LibraryDb.h
    src/library/LibraryDb.cpp
    src/library/LibraryScanner.h
    src/library/LibraryScanner.cpp
    src/library/CoverCache.h
    src/library/CoverCache.cpp
    src/ui/TrackListModel.h
    src/ui/TrackListModel.cpp
    src/ui/LibraryTreeModel.h
    src/ui/LibraryTreeModel.cpp
    src/ui/SidebarTreeView.h
    src/ui/SidebarTreeView.cpp
    src/ui/AlbumTrackDelegate.h
    src/ui/AlbumTrackDelegate.cpp
    src/ui/PlaylistTracksModel.h
    src/ui/PlaylistTracksModel.cpp
    src/ui/TransportBar.h
    src/ui/TransportBar.cpp
    src/ui/EqualizerDialog.h
    src/ui/EqualizerDialog.cpp
    src/ui/FoldersDialog.h
    src/ui/FoldersDialog.cpp
)

target_include_directories(shriek PRIVATE src)

target_link_libraries(shriek
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::DBus
        PkgConfig::MPV
        PkgConfig::TAGLIB
        PkgConfig::SQLITE3
)

include(GNUInstallDirs)

install(TARGETS shriek
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES resources/shriek.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES resources/shriek.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)
