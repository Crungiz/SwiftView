$ExePath = Join-Path (Split-Path $PSScriptRoot -Parent) "SwiftView.exe"
if (-not (Test-Path $ExePath)) { $ExePath = Join-Path $PSScriptRoot "SwiftView.exe" }
if (-not (Test-Path $ExePath)) {
    Write-Error "Could not find SwiftView.exe. Place this script in the SwiftView folder (or extras/) and run again."
    exit 1
}

$ExePath = (Resolve-Path $ExePath).Path
$AppKey = "HKCU:\Software\Classes\Applications\SwiftView.exe"
$Extensions = @(".png", ".jpg", ".jpeg", ".webp", ".gif", ".bmp", ".ico", ".svg", ".heic", ".avif", ".jxl", ".mp4", ".mkv", ".webm", ".avi", ".mov", ".wmv")

New-Item -Path "$AppKey\shell\open\command" -Force | Out-Null
Set-ItemProperty -Path $AppKey -Name "FriendlyAppName" -Value "SwiftView"
Set-ItemProperty -Path "$AppKey\DefaultIcon" -Force -Name "(Default)" -Value "`"$ExePath`",0"
Set-ItemProperty -Path "$AppKey\shell\open\command" -Name "(Default)" -Value "`"$ExePath`" `"%1`""

New-Item -Path "$AppKey\SupportedTypes" -Force | Out-Null
foreach ($ext in $Extensions) {
    New-ItemProperty -Path "$AppKey\SupportedTypes" -Name $ext -Value "" -PropertyType String -Force | Out-Null
}

Write-Host "SwiftView registered in Windows 'Open with' for: $ExePath" -ForegroundColor Green
