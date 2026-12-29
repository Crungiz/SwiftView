# SwiftView

A fast, borderless image, GIF, and video viewer for Windows built with C++17 and Qt6.

Inspired by **qView**—I loved its zero-UI feel, but wanted proper video and animated WebP support in the same window. Mostly, I got tired of Windows Photos: slow startup, bloated UI, and bugs when flipping through mixed folders of videos, GIFs, and images. So I made my own.

## What it does

- **Fast folder browsing:** Arrow keys or mouse wheel step through the whole folder seamlessly, with background preloading for the next and previous files so flipping feels instant.
- **Wide format support:** Handles standard images (`PNG`, `JPG`, `WebP`, `BMP`, `ICO`, `SVG`), animated `GIF` and animated `WebP` (automatically sniffed on a background thread so static WebPs don't waste overhead), plus `HEIC`, `AVIF`, and `JXL` via Windows Imaging Component (WIC) fallbacks when system codecs are installed.
- **Built-in video playback:** Plays `MP4`, `MKV`, `WEBM`, `AVI`, `MOV`, and `WMV` directly in the same window with scrubbing, playback speed cycling (`0.25x` up to `2.0x`), volume/mute, and frame-by-frame stepping (`,` and `.` while paused).
- **A-B loop & crop:** Set `[` and `]` markers to loop any section of a video or GIF, or hit `C` to drag-select a region and save a cropped PNG straight to disk.
- **Filter bar & favorites:** Filter a folder down to only images, only animations (GIF + animated WebP), only videos, and Fullscreen (`F`).
- **Auto-hiding HUD & tray mode:** Borderless dark UI with custom Win32 edge resizing, zoom/pan (`1:1` or fit-to-window), slideshow mode (`Space` / `S`), `Always on Top` (`P`), and optional minimize-to-tray behavior.

## A couple of quirks to know

- **Cold-boot GIF/animation filtering:** When you switch the filter to animations in a massive folder for the first time, SwiftView has to scan file headers on background threads to tell static WebPs apart from animated ones. Give it a second on a cold cache.
- **Fast-flipping videos:** If you spam the arrow keys through a bunch of large video files back-to-back, the preview frame might lag behind for a split second while the media backend catches up.
- **Opinionated defaults:** The layout, shortcuts, and styling reflect my own personal preferences for how a viewer should feel. Feel free to fork it and tweak the code to your liking.

## Installation (Windows)

1. Grab the latest `SwiftView-win64.zip` from the [Releases](../../releases) page.
2. Extract it anywhere you like and run `SwiftView.exe`.

### Adding SwiftView to Windows "Open with" (Optional)

Instead of cluttering your right-click menu with custom submenus, you can register SwiftView into Windows' built-in **Open with** list:

1. Place `SwiftView.exe` in its permanent folder.
2. Open PowerShell in the `extras/` folder and run `.\register-open-with.ps1` (it automatically detects `SwiftView.exe` next to it or in the parent folder and writes only to `HKCU`, no admin required).
3. Right-click any image or video -> **Open with** -> pick **SwiftView** (and hit **Always** if you want it as your default).

Run `.\unregister-open-with.ps1` anytime to cleanly remove the registry entries.

## Keyboard Shortcuts

- `Left` / `Right` or `Mouse Wheel`: Previous / Next file
- `Home` / `End`: First / Last file in folder
- `Space`: Play / Pause (video/GIF) or toggle Slideshow (static images)
- `,` / `.`: Step backward / forward one frame while paused
- `[` / `]` / `\`: Set A-B loop start, end, or clear loop
- `C`: Crop image
- `F`: Toggle favorite | `T`: Edit tags/notes
- `R`: Rotate 90° | `I`: Toggle file info overlay | `P`: Pin always on top
- `F11` / `Alt+Enter` / `Double-click`: Fullscreen | `Esc`: Exit fullscreen or close

## Building from Source

Requires Windows 10/11 (x64), **CMake 3.16+**, **MSVC (Visual Studio 2022)**, and **Qt 6** (`Widgets`, `Multimedia`, `MultimediaWidgets`).

```powershell
git clone https://github.com/Crungiz/SwiftView.git
cd SwiftView
cmake -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.8.1/msvc2022_64"
cmake --build build --config Release
windeployqt build/Release/SwiftView.exe
```

## License

MIT — see `LICENSE` for details.

