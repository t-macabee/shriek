# Shriek

Shriek is a lean, native Linux desktop music player written in C++20 and Qt 6 Widgets. It is inspired by Winyl's minimalism and layout, and uses a fixed dark slate theme with ember (`#e06c4e`) accents.

## Features

- Playback through `libmpv`: seek, pause/resume, stop, volume and mute,
  PipeWire/default audio output, gapless next-track advance, the `NOW PLAYING`
  queue, shuffle, and repeat.
- 10-band equalizer (`31.5 Hz`–`16 kHz`) with a preamp, live response curve,
  and center-zero faders (double-click a fader to reset it to `0.0 dB`).
  Settings persist, and the equalizer is applied with a `libmpv` `lavfi` filter.
- Library stored in a single SQLite database. Incremental background TagLib
  scanning skips hidden folders and removes missing files on rescan. Use
  `Add Folder...`, `Manage Folders...`, and `Rescan Library`.
- Album-grouped view with asynchronous cover art lookup: folder names containing
  `front` or `cover`, embedded tag art, `folder.*`, then the first image in the
  folder. Clickable 5-star ratings are saved to SQLite.
- Expandable sidebar with `NOW PLAYING`, `ARTISTS`, `GENRES`, `FOLDERS`, and
  `PLAYLISTS`. Debounced live search supports `All`, `Artist`, `Album`, and
  `Track` scopes.
- Simple playlists: create, rename, delete, add or remove tracks, and drag to
  reorder.
- Linux desktop integration: MPRIS2 over D-Bus for KDE Plasma media keys, lock
  screen, and panel widgets with cover art, plus a custom icon and `.desktop`
  entry.
- Supported audio extensions: `mp3`, `flac`, `fla`, `ogg`, `oga`, `opus`, `m4a`,
  `m4b`, `m4r`, `aac`, `mp4`, `wav`, `aif`, `aiff`, `wv`, `ape`, `mpc`, `tta`,
  `wma`, `asf`, and `spx`.

## Intentionally omitted

Shriek skips radios and streaming, smartlists, skin and theme engines, color configuration, lyrics fetching, Last.fm, visualizers, and CUE sheets.

## Build requirements (Fedora)

```bash
sudo dnf install cmake ninja-build gcc-c++ pkgconf-pkg-config qt6-qtbase-devel mpv-devel taglib-devel sqlite-devel
```

Use `mpv-devel`, not `mpv-libs-devel`. `qt6-qtbase-devel` includes `Core`, `Gui`, `Widgets`, `DBus`, and `Network`. `Qt6Svg` is not required. The UI uses `Inter`, `Inter Display`, and `JetBrains Mono` when installed, with automatic system fallbacks.

## Build and install

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix ~/.local
```

The install step places:

- `~/.local/bin/shriek`
- `~/.local/share/applications/io.github.t_macabee.Shriek.desktop`
- `~/.local/share/icons/hicolor/scalable/apps/io.github.t_macabee.Shriek.svg`
- `~/.local/share/metainfo/io.github.t_macabee.Shriek.metainfo.xml`

You can also open the project in Qt Creator and run it directly with `Ctrl+R`. Launch `shriek` from a terminal or from KDE's application menu.

## Where Shriek stores data

- Library database: `~/.local/share/shriek/library.db`
- Settings: `~/.config/shriek/shriek.conf`
- MPRIS embedded cover cache: `~/.cache/shriek/`

## Shortcuts

- `Ctrl+O` — Open File
- `Ctrl+Q` — Quit
- `Delete` — remove the selected track in a playlist

## Credits and license

Inspired by the UX and minimalism of [Winyl](https://github.com/winyl-player/winyl) (GPL-3.0). Shriek is written independently from scratch and contains no Winyl code or assets.

Licensed under the [MIT License](LICENSE).
