<h1>
  <img src="icon.ico" alt="SwiftView icon" width="36" height="36" align="absmiddle" />
  SwiftView
</h1>

![Windows](https://img.shields.io/badge/Windows-x64-0078D4?style=for-the-badge&logo=windows&logoColor=white) ![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white) ![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?style=for-the-badge&logo=qt&logoColor=white) [![Download](https://img.shields.io/badge/Download-v1.0.0-ff7eb6?style=for-the-badge)](../../releases/latest)

A fast, borderless image, GIF, and video viewer for Windows built with C++17 and Qt6.

Inspired by qView's minimal UI—I wanted that same clean feel with proper video and animated WebP support in one place, instead of dealing with Windows Photos' bloated UI shoving unneeded features down my throat.

### Demo

*(Quick showcase: launching from Explorer, flipping between images/GIFs/videos, pausing & stepping frame-by-frame with `Q`/`E`—yes, that's intentional, not lag :D—scrubbing the timeline, switching accent colors, and toggling the frameless titlebar with `Tab`.)*

https://github.com/user-attachments/assets/6f0ecf7d-50ac-4563-ae27-7549eaa375ae

## What it does

- **Fast folder browsing & Explorer sync:** Step through folders with `A`/`D`, arrow keys, or mouse wheel, with background preloading for neighboring files. If you open a file from an active Windows Explorer window, it follows that exact sort order and selection.
- **Wide format support:** Handles standard images (`PNG`, `JPG`, `WebP`, `BMP`, `ICO`, `SVG`), animated `GIF` and animated `WebP` (sniffed on background threads so static WebPs don't waste overhead), plus `HEIC`, `AVIF`, and `JXL` via Windows Imaging Component (WIC) when system codecs are installed.
- **Built-in video & GIF controls:** Plays `MP4`, `MKV`, `WEBM`, `AVI`, `MOV`, and `WMV` directly in the same window with live timeline scrubbing, playback speed cycling (`1x`–`2x`), volume/mute popup, and frame-by-frame stepping (`Q` / `E`) for both videos and animated GIFs/WebPs.
- **A-B loop & quick filtering:** Set `[` and `]` markers (or right-click/drag on the timeline) to loop any section of a video, and switch instantly between All Media (`1`), Images (`2`), Animated (`3`), and Videos (`4`).
- **Minimal auto-hiding UI:** Frameless dark window with custom Win32 edge resizing, toggleable titlebar (`Tab`), `1:1` pixel zoom (`Z`), rotate/mirror (`R` / `H`), slideshow mode, `Always on Top`, and custom canvas/accent colors.

## A couple of quirks to know

- **Cold-boot GIF/animation filtering:** Switching to the Animated filter (`3`) in a massive folder for the first time scans file headers on background threads to separate static WebPs from animated ones, so give it a second on a cold cache.
- **Fast-flipping videos:** Spamming next/previous through a bunch of large video files back-to-back might leave the frame blank for a split second while the media backend catches up.
- **Opinionated defaults:** The layout, WASD-friendly shortcuts, and styling reflect my own personal taste. Feel free to fork it and tweak whatever you want.

## Installation (Windows)

1. Grab the latest `SwiftView-win64.zip` from the [Releases](../../releases) page.
2. Extract it anywhere you like and run `SwiftView.exe`.

### Adding SwiftView to Windows "Open with" (Optional)

Instead of cluttering your right-click menu with custom submenus, you can register SwiftView into Windows' built-in **Open with** list:

1. Place `SwiftView.exe` in its permanent folder.
2. Double-click `extras\Register-Open-With.bat` (writes only to `HKCU`, no admin required).
3. Right-click any image or video -> **Open with** -> pick **SwiftView** (and hit **Always** if you want it as your default).

> Double-click `extras\Unregister-Open-With.bat` anytime to cleanly remove the registry entries.

## Keyboard Shortcuts

- `A` / `D` or `Left` / `Right` or `Mouse Wheel`: Previous / Next file
- `X`: Jump to random file
- `U`: Toggle shuffle order on/off | `P`: Re-shuffle playlist
- `1` / `2` / `3` / `4`: Filter All / Images / Animated / Videos
- `Space`: Play / Pause video or GIF
- `Q` / `E`: Step backward / forward one frame (video & GIF)
- `W` / `S`: Seek video forward / backward (hold to live-scrub)
- `[` / `]` / `\`: Set / clear A-B loop markers (you can also right-click the timeline bar to drop a loop section and drag its edges to resize it)
- `C`: Cycle playback speed (`1x`–`2x`) | `M`: Mute / Unmute | `L`: Toggle loop vs. auto-next video
- `R` / `H`: Rotate 90° / Mirror horizontally
- `Z`: Toggle `1:1` pixel zoom | `Left Shift` / `0` / `Middle-Click`: Reset zoom / fit to window
- `Tab`: Toggle titlebar | `F`: Fullscreen / Fit-to-Screen / Windowed (each press cycles through them in order :D)
- `O`: Open file | `Esc`: Exit fullscreen or quit

## Building from Source

Requires Windows 10/11 (x64), **CMake 3.16+**, **MinGW-w64 (GCC 13+)**, and **Qt 6** (`Widgets`, `Concurrent`, `Multimedia`, `MultimediaWidgets`).

```powershell
git clone https://github.com/Crungiz/SwiftView
cd SwiftView
cmake -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.8.1/mingw_64"
cmake --build build --config Release
windeployqt build/SwiftView.exe
```
## Donations

Keep your money, drop a kind word (or a star) if you like it. Here is a very serious cat in the viewer for your trouble:

<p align="center">
  <img src="https://github.com/user-attachments/assets/1ed859d1-d2e5-43d4-af15-2a68becf0aa8" alt="KITTY" width="680" />
</p>


## License

MIT — see [`LICENSE`](LICENSE) for details.
