<h1>
  <img src="icon.ico" alt="SwiftView icon" width="36" height="36" align="absmiddle" />
  SwiftView
</h1>

![Windows](https://img.shields.io/badge/Windows-x64-0078D4?style=for-the-badge&logo=windows&logoColor=white) ![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white) ![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?style=for-the-badge&logo=qt&logoColor=white) [![Download](https://img.shields.io/badge/Download-v1.0.0-ff7eb6?style=for-the-badge)](../../releases/latest)

A fast, borderless image, GIF, and video viewer for Windows built with C++17 and Qt6.<br><br>
Built this cause windows photos shoves unneeded features down my throat and other apps were either 2000s UI or pure image or pure video players, so i made this for personal use first then decided some people might like this so i released it. hope you enjoy it. Rant over.

### Demo

*(Quick showcase: launching from Explorer, flipping between images/GIFs/videos, pausing & stepping frame-by-frame with `Q`/`E`yes, that's intentional, not lag :D scrubbing the timeline, switching accent colors, and toggling the frameless titlebar with `Tab`.)*

https://github.com/user-attachments/assets/6f0ecf7d-50ac-4563-ae27-7549eaa375ae

## What it does

- Fast & respects your explorers order: Flip through files with `A`/`D`, with background preloading for neighboring files. If you open a file from an active Windows Explorer window, it follows that exact sort order and selection so no more weird ordering ;D.
- Wide format support (Mostly): Handles standard images (`PNG`, `JPG`, `WebP`, `BMP`, `ICO`, `SVG`), animated `GIF` and animated `WebP`, plus `HEIC`, `AVIF`, and `JXL` via Windows Imaging Component (WIC) when system codecs are installed.
- Video player & Gif "player: Plays `MP4`, `MKV`, `WEBM`, `AVI`, `MOV`, and `WMV` directly in the same window (so no more having 2 apps for videos and images) with live timeline scrubbing, playback speed cycling (`1x`–`2x`), volume/mute popup, and frame-by-frame stepping (`Q` / `E`) for both videos and animated GIFs/WebPs.
- Looping & FULL on freaking media filtering: Set `[` and `]` markers (or right-click/resize the loop) to loop any section of a video, and switch instantly between all files (`1`), Images (`2`), GIFs/WebP (`3`), and Videos (`4`).
- Minimal UI: Frameless dark window with custom Win32 edge resizing, toggleable titlebar (`Tab`), `1:1` pixel zoom (`Z`), rotate/mirror (`R` / `H`), slideshow mode, `Always on Top`, and custom canvas/accent colors with wacky names for the goofy flair HEHEHE.

## A couple of quirks to know

- Flipping Fast as HELL: Spamming next/previous through a bunch of large video files back-to-back may or may not load the thumbnails a bit late.
- Default keybinds: The layout, WASD-friendly shortcuts, and styling are my own taste soo... Feel free to fork it and tweak whatever you want, or give some suggestions and i will add it. (If I'm not too lazy lol).

## Installation (Windows)

1. Grab the latest `SwiftView-win64.zip` from the [Releases](../../releases) page.
2. Extract it anywhere you like and run `SwiftView.exe`.

### Adding SwiftView to Windows "Open with" (Optional)

You can also register SwiftView into Windows' built-in **Open with** list with our new and improved .bat files order one now get another one for COMPLETELY FREE!!!:

1. Place `SwiftView.exe` in its permanent folder.
2. Double-click `extras\Register-Open-With.bat` (writes only to `HKCU`, no admin required).
3. Right-click any image or video -> **Open with** -> pick **SwiftView** (and hit **Always** if you want it as your default).

> Double-click `extras\Unregister-Open-With.bat` anytime to cleanly remove the registry entries.

## Keyboard Shortcuts

Now here is the juicy stuff. I made this app for full keyboard only build and also you can only use mouse if you'll like to. ALSO IF THIS IS TOO HARD TO REMEMBER KEYBIND TAB ALSO EXISTS IN RIGHT-CLICK MENU TO GET A REFRESHER ;)

| Key | Action |
| --- | --- |
| `A` - `D` | Left / Right (aka flip through images. You can also do this with the mouse by clicking the right and left edge of the window) |
| `W` - `S` | Seek forward / Seek backwards (press it for a set time seeking and hold for scrub style smooth draggin BOY) |
| `Q` - `E` | Step back / step forward (1 Frame) |
| `U` - `P` | Toggle shuffle / Re-shuffle |
| `R` - `H` | Rotate 90° / Mirror |
| `[` / `]` / `\` | Set loop / Clear loop (or right-click timeline and resize it to loop whatever part ye wanna loop) |
| `LShift` - `0`  | Reset zoom |
| `C` - `M` - `L` | Speed (1x-2x) / Mute / Loop OR auto-next |
| `1` - `2` - `3` - `4` | All files / Images / Animated (Gifs/animated Webp) / Videos (Which app has this kinda feature HUH HUH? hehehe <3) |
| `Space` | Play / Pause ofc |
| `Z` | 1:1 zoom |
| `F` | Fullscreen / Fit-To-Screen / windowed (each time you press F, it cycles between the modes) |
| `X` | Jump to a random file in your selected folder |
| `Tab` | Toggle Titlebar |


## Building from Source

Requires Windows 10/11 (x64), **CMake 3.16+**, **MinGW-w64 (GCC 13+)**, and **Qt 6** (`Widgets`, `Concurrent`, `Multimedia`, `MultimediaWidgets`).

```powershell
git clone https://github.com/Crungiz/SwiftView
cd SwiftView
cmake -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.8.1/mingw_64"
cmake --build build --config Release
windeployqt build/SwiftView.exe
```

 ### Credits
 The app icon was taken from <a href="https://www.flaticon.com/free-icons/pixel" title="pixel icons">Pixel icons created by Magnific - Flaticon</a> kewl site, check em out!<br>
 Inspired by <a href="https://github.com/jurplel/qview" title="Inspiration">Jurplel's QView</a> Check em out aswell <3
 
 ## Donations

 "DON'T NEED MONEY DON'T NEED NO CREDIT CARD TO RIDE THIS TRAIN"<br>
 "THAT'S THE POWER OF LOVE"<br>
  Just have this kitty cat inside the image viewer for ye troubles matey :D

<p align="center">
  <img src="https://github.com/user-attachments/assets/1ed859d1-d2e5-43d4-af15-2a68becf0aa8" alt="KITTY" width="680" />
</p>


## License

MIT ---> see [`LICENSE`](LICENSE) for details.
