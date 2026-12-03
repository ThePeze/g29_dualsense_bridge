$ErrorActionPreference = 'Stop'
$installRoot = Join-Path $env:LOCALAPPDATA 'Programs\G29-DualSense-Bridge'
$startMenu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\G29 DualSense Bridge'
$desktop = [Environment]::GetFolderPath('Desktop')

Remove-Item (Join-Path $desktop 'G29 DualSense Bridge.lnk') -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $desktop 'Calibrate G29.lnk') -Force -ErrorAction SilentlyContinue
Remove-Item $startMenu -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $installRoot -Recurse -Force -ErrorAction SilentlyContinue

Write-Host 'G29 DualSense Bridge application files and shortcuts have been removed.' -ForegroundColor Green
Write-Host 'Shared build tools and the VIIPER/USB-IP driver were left installed because other applications may use them.' -ForegroundColor Yellow
Write-Host 'Remove VIIPER/USB-IP separately from Windows Installed Apps only if you no longer need it.'
