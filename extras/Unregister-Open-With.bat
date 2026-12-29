@echo off
reg delete "HKCU\Software\Classes\Applications\SwiftView.exe" /f >nul 2>&1
echo SwiftView removed from Windows "Open with" menu.
pause
