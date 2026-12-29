@echo off
set "EXE=%~dp0..\SwiftView.exe"
if not exist "%EXE%" set "EXE=%~dp0SwiftView.exe"
if not exist "%EXE%" (
    echo Could not find SwiftView.exe! Place the extras folder inside the SwiftView folder and run again.
    pause
    exit /b 1
)
for %%I in ("%EXE%") do set "EXE=%%~fI"
set "KEY=HKCU\Software\Classes\Applications\SwiftView.exe"

reg add "%KEY%" /v "FriendlyAppName" /t REG_SZ /d "SwiftView" /f >nul
reg add "%KEY%\DefaultIcon" /ve /t REG_SZ /d "\"%EXE%\",0" /f >nul
reg add "%KEY%\shell\open\command" /ve /t REG_SZ /d "\"%EXE%\" \"%%1\"" /f >nul

for %%E in (.png .jpg .jpeg .webp .gif .bmp .ico .svg .heic .avif .jxl .mp4 .mkv .webm .avi .mov .wmv) do (
    reg add "%KEY%\SupportedTypes" /v "%%E" /t REG_SZ /d "" /f >nul
)

echo SwiftView added to Windows "Open with" menu!
pause
