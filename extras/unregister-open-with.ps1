$AppKey = "HKCU:\Software\Classes\Applications\SwiftView.exe"
if (Test-Path $AppKey) {
    Remove-Item -Path $AppKey -Recurse -Force
    Write-Host "SwiftView removed from Windows 'Open with'." -ForegroundColor Yellow
} else {
    Write-Host "SwiftView was not registered."
}
