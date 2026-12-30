# Shriek

Shriek is a lean, native Linux desktop music player written in C++20 and Qt 6 Widgets. It is inspired by Winyl's minimalism and layout, and uses a fixed dark slate theme with ember (`#e06c4e`) accents.

![Shriek main window](docs/main-window.png)

## Features

- **Playback (`libmpv`):** Seek, pause/resume, stop, volume and mute, PipeWire/default audio output (identified as `Shriek`), gapless next-track advance, the `NOW PLAYING` queue, shuffle, a 3-state repeat toggle (`Off`, `All`, `One`), and an elided `Artist - Title` Now Playing readout in the transport bar.
- **10-band equalizer:** `31.5 Hz`–`16 kHz` with a preamp, live response curve, and center-zero faders (double-click a fader to reset it to `0.0 dB`). Settings persist, and the equalizer is applied with a `libmpv` `lavfi` filter.
- **SQLite library:** Single database with incremental background TagLib scanning that skips hidden folders, follows symlinks with cycle detection, and removes missing files from both the library and `NOW PLAYING` on rescan. Manage sources with `Add Folder...`, `Manage Folders...`, and `Rescan Library`.
- **Album-grouped view:** Centered `1100 px` layout with async cover art lookup (`*front*`/`*cover*`, embedded tag art across the album's tracks, `folder.*`, then first `.jpg`/`.jpeg`/`.png`, or `.webp` when supported by Qt, image in the folder) and empty-view hints when a library or playlist is empty.
- **Navigation and search:** Expandable sidebar with `NOW PLAYING`, `ARTISTS`, `GENRES` (splitting slash-separated tags), `FOLDERS`, and `PLAYLISTS`, plus a centered, debounced live search bar with `All`, `Artist`, `Album`, and `Track` scopes. Selecting a sidebar node clears any active search.
- **Playlists:** Create, rename, delete, add or remove tracks, and drag to reorder.
- **Desktop integration:** MPRIS2 over D-Bus (media keys, lock screen artwork, panel widgets), single-instance launch, `Open With` support, drag-and-drop for files and folders, custom icon, `.desktop` entry, and AppStream MetaInfo.
- **Supported audio extensions:** `mp3`, `flac`, `fla`, `ogg`, `oga`, `opus`, `m4a`, `m4b`, `m4r`, `aac`, `mp4`, `wav`, `aif`, `aiff`, `wv`, `ape`, `mpc`, `tta`, `wma`, `asf`, and `spx`.

![Shriek 10-band equalizer](docs/equalizer.png)

## Intentionally omitted

Shriek skips radios and streaming, smartlists, skin and theme engines, color configuration, lyrics fetching, Last.fm, visualizers, and CUE sheets.

## Minimum requirements

- **Qt 6.5+** (`Core`, `Gui`, `Widgets`, `DBus`, `Network`; `Test` when building unit tests)
- **TagLib 2.0+**
- **libmpv**
- **SQLite 3**
- **CMake 3.21+** and a **C++20** compiler (GCC or Clang)

> **Note:** Ubuntu 24.04 LTS (`libtag1-dev` 1.13.1) and Debian 12 (`libtag1-dev` 1.13) ship TagLib 1.13 and are not supported unless you build TagLib 2.0+ separately.

## Install dependencies

### Fedora

```bash
sudo dnf install cmake ninja-build gcc-c++ pkgconf-pkg-config qt6-qtbase-devel mpv-devel taglib-devel sqlite-devel
```

Use `mpv-devel`, not `mpv-libs-devel`.

### Arch Linux

```bash
sudo pacman -S cmake ninja gcc pkgconf qt6-base mpv taglib sqlite
```

### Debian 13+ (Trixie)

```bash
sudo apt install cmake ninja-build g++ pkg-config qt6-base-dev libmpv-dev libtag-dev libsqlite3-dev
```

`Qt6Svg` is not required. The UI uses `Inter`, `Inter Display`, and `JetBrains Mono` when installed, with automatic system fallbacks.

## Build, test, and install

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix ~/.local
```

The install step places:

- `~/.local/bin/shriek`
- `~/.local/share/applications/io.github.t_macabee.Shriek.desktop`
- `~/.local/share/icons/hicolor/scalable/apps/io.github.t_macabee.Shriek.svg`
- `~/.local/share/metainfo/io.github.t_macabee.Shriek.metainfo.xml`

Pass `-DSHRIEK_BUILD_TESTS=OFF` if you want to skip building the unit tests. You can also open the project in Qt Creator and run it directly with `Ctrl+R`.

## Usage

- Launch `shriek` from a terminal or from your desktop application menu.
- Print version and exit: `shriek --version`
- Print help and exit: `shriek --help`
- Open audio files directly: `shriek path/to/track1.flac path/to/track2.mp3` (or via your file manager's **Open With → Shriek** menu).
- **Single-instance launch:** Running `shriek` while it is already open forwards the files to the existing window and raises it instead of starting a second instance.
- **Drag-and-drop:** Drag supported audio files onto the window to replace the queue and start playing from the first file. Drag a folder onto the window to add it to your library after confirmation.
- **About Shriek:** Open the top-left menu and choose **About Shriek** to check the app version, license, repository URL, and runtime versions of Qt, `libmpv`, TagLib, and SQLite.

## Uninstall

Remove the installed files:

```bash
rm -f ~/.local/bin/shriek \
      ~/.local/share/applications/io.github.t_macabee.Shriek.desktop \
      ~/.local/share/icons/hicolor/scalable/apps/io.github.t_macabee.Shriek.svg \
      ~/.local/share/metainfo/io.github.t_macabee.Shriek.metainfo.xml
```

To also remove your library database, settings, and cover cache:

```bash
rm -rf ~/.local/share/shriek ~/.config/shriek ~/.cache/shriek
```

## Where Shriek stores data

- Library database: `~/.local/share/shriek/library.db`
- Settings: `~/.config/shriek/shriek.conf`
- MPRIS embedded cover cache: `~/.cache/shriek/`

## Shortcuts

- `Space` — Play/Pause (when no button or input widget has focus)
- `Ctrl+F` — focus and select the search field
- `Ctrl+J` — Jump to the playing track
- `Ctrl+O` — Open Files
- `Ctrl+Q` — Quit
- `Delete` — remove the selected track in a playlist

## Credits and license

Inspired by the UX and minimalism of [Winyl](https://github.com/winyl-player/winyl) (GPL-3.0). Shriek is written independently from scratch and contains no Winyl code or assets.

Licensed under the [MIT License](LICENSE).
