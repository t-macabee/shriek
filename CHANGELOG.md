# Changelog

All notable changes to Shriek are documented in this file.

## [0.3.0] - 2026-12-30

### Added
- **3-state repeat mode:** Replaced the 2-state repeat toggle with an `Off` / `All` / `One` button (with a `1` badge for single-track repeat) synced with MPRIS2 and persisted in settings.
- **Transport bar Now Playing readout:** Added an elided `Artist - Title` label beside the time display in the bottom transport bar (hidden when stopped).
- **Empty-view hints and multi-file open:** Added centered hints for empty library and playlist views, and enabled selecting multiple files in `Open Files...`.

### Changed
- **Top bar and transport bar alignment:** Centered the `340×30` search pill in the top bar (while keeping the stats label unclipped down to `760 px`), centered the Play button in the bottom transport bar with equal-stretch side containers, and adjusted the time label minimum width to `124 px`.
- **Sidebar polish:** Moved root section chevrons inside the selection pill (`10 px` left viewport padding, `18 px` indentation), cleared default branch selection highlights, and raised unselected section header contrast (`#8891a4`).
- **Idle seek and volume styling:** Hid the disabled seek knob and muted the disabled seek sub-page when stopped, and styled the volume slider in neutral slate (`#8e96a6`) at rest with ember hover.
- **Cleanup:** Removed dead legacy repeat APIs and duplicate TagLib tag-reading logic, and refreshed `docs/main-window.png`.

### Fixed
- **Playback, MPRIS2, and scanner:** Fixed repeat-one replay tracking, MPRIS navigation/seeking/artwork updates, scanner state handling, and queued rescans after folder drops.
- **IPC, sidebar, and playlists:** Fixed an IPC socket lifetime race, hardened sidebar expansion/selection preservation across reloads, enforced case-insensitive playlist name uniqueness, and expanded unit test coverage.

## [0.2.0] - 2026-12-29

### Added
- **Shortcuts and navigation:** `Space` play/pause (disabled while a button or input widget has focus), `Ctrl+F` to focus and select search, `Ctrl+J` to jump to the playing track (occurrence-aware for duplicates), and keyboard navigation in the sidebar.
- **Playlist context menu:** Added `Play` and `Add to Playlist` actions directly from playlist rows.
- **Persistence:** Saved sidebar width, search scope, last sidebar selection, and full repeat mode (`None`, `Track`, `Playlist`).
- **Tests and CI:** Expanded Qt Test coverage from 3 to 8 targets (`PlaybackQueue` pruning, overlapping folder removal, scanner hidden/symlink rules, `CoverCache` art URL resolution, `AudioFileFilter`, `Settings`, `LibraryTreeModel`/`TrackListModel`/`PlaylistTracksModel`, `MprisService`, and `AudioPlayer`), and updated Fedora CI to a GCC/Clang matrix with `-Werror`.

### Changed
- **Cover art:** Added `.webp` support (when Qt's image plugin is available), album-wide fallback when looking up embedded art, and deterministic SHA-1 + file size/mtime temp filenames written atomically via `QSaveFile`.
- **Genres and scanner:** Split slash-separated genre tags into individual `GENRES` entries, skipped hidden directories before descending, followed symlinks with canonical-path cycle detection, and switched scan progress updates to 100 ms throttling.
- **Layout and polish:** Fixed search bar width (`340×30`), centered the album view at `1100 px` max width, widened the sidebar chevron-to-pill gap and minimum window width (`760 px`), raised resting scrollbar contrast, widened the time label minimum width (`140 px`), refreshed `docs/main-window.png`, and cleared active search when selecting a sidebar node.
- **Performance and cleanup:** Cached delegate fonts/colors, reused the prepared SQLite upsert statement, dropped three unused track indexes, avoided synchronous TagLib reads for indexed track labels, used `beginMoveRows()` for playlist reordering, and removed dead parameters and redundant code.

### Fixed
- **Audio and queue:** Tracked `mpv` `playlist_entry_id` across gapless transitions, cleared queued entries from the live `mpv` playlist instead of a stale index, pruned deleted tracks from `NOW PLAYING` on rescan, stopped playback and cleared `currentFile` when the active track is removed, reset window title on stop/end, and fixed seek bar keyboard/wheel seeking to read `sliderPosition()`.
- **Single-instance IPC:** Replaced blocking `waitForReadyRead()` loops with non-blocking `readyRead` handling, bounded reads, a 5 s connection deadline, and shutdown cleanup.
- **MPRIS2:** Reported live `CanGoNext`/`CanGoPrevious`/`CanPlay`/`CanPause`/`CanSeek` capabilities (with `CanPause` false while stopped), supported `LoopStatus="Track"`, validated `SetPosition` track IDs, wired `OpenUri` for local files, populated metadata for external tracks, and fixed `Raise()` so it no longer un-maximizes the window.
- **Library and UI bugs:** Preserved pending MPRIS art lookups across `CoverCache::clear()`, preserved sidebar expansion/selection across rescans, routed `Ctrl+O` and fallback activation through full metadata/art/queue handling, read TagLib metadata for external files, started audio files before folder confirmation dialogs on mixed drops, used track `artist` over `albumArtist` in flat playlists, tracked duplicate occurrences for playing/selected/hovered rows, skipped mid-scan deleted files instead of counting errors, and returned friendly SQLite errors for duplicate/missing playlists.

### Removed
- Removed the 5-star track rating system from the library view and database schema.

## [0.1.0] - 2026-12-29

Initial public release of Shriek, a lean native Linux desktop music player written in C++20 and Qt 6 Widgets.

### Added
- **Playback (`libmpv`):** Seek, play/pause, stop, volume/mute, PipeWire/default output with `Shriek` audio client name, gapless next-track preload, `NOW PLAYING` queue, shuffle, and repeat.
- **10-band equalizer:** Center-zero faders (`31.5 Hz`–`16 kHz`), preamp, live response curve, enable toggle, and double-click-to-reset, applied through `libmpv`'s `lavfi` filter and persisted across sessions.
- **Library database and scanner:** Single SQLite database (`~/.local/share/shriek/library.db`) using WAL mode, incremental background TagLib scanner that skips hidden folders and prunes missing files on rescan, and folder management (`Add Folder...`, `Manage Folders...`, `Rescan Library`).
- **Library views and ratings:** Album-grouped main view with async cover art lookup (`*front*`/`*cover*`, embedded tag art, `folder.*`, then first image in folder), clickable 5-star ratings saved to SQLite, expandable sidebar (`NOW PLAYING`, `ARTISTS`, `GENRES`, `FOLDERS`, `PLAYLISTS`), and debounced live search (`All`, `Artist`, `Album`, `Track`).
- **Playlists:** Create, rename, delete, add/remove tracks, and drag-to-reorder.
- **Linux desktop integration:**
  - App ID `io.github.t_macabee.Shriek` with matching `.desktop` entry, scalable SVG icon, and AppStream MetaInfo.
  - MPRIS2 D-Bus service for media keys, lock screen artwork, and panel widgets.
  - Single-instance launch over a per-user `QLocalServer` Unix socket (`shriek-<uid>`).
  - CLI options (`--help`, `--version`, and positional `[files...]`) and `Open With` support (`Exec=shriek %F`).
  - Drag-and-drop for audio files and folders using one shared extension filter across scanning, drag-and-drop, and the file picker.
  - `About Shriek` dialog showing version, MIT license notice, repository URL, and runtime versions of Qt, `libmpv`, TagLib, and SQLite.
- **Testing and CI:** Qt Test unit tests for `PlaybackQueue`, `LibraryDb` (including scanner pruning), and `CoverCache`, plus a GitHub Actions workflow on `fedora:latest` that builds, tests, stages install, and validates desktop and AppStream metadata.
- **UI and theme:** Fixed dark slate theme with ember accents, native Wayland/KDE window frame, click-to-jump seek and volume bars, and persistent window geometry and audio state.
