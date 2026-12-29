# Changelog

All notable changes to Shriek are documented in this file.

## [Unreleased]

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
