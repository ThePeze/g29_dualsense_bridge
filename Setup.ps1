[CmdletBinding()]
param(
    [switch]$SkipDriverSetup
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$ProjectRoot = $PSScriptRoot
$InstallRoot = Join-Path $env:LOCALAPPDATA 'Programs\G29-DualSense-Bridge'
$WorkRoot = Join-Path $env:LOCALAPPDATA 'G29-DualSense-Bridge-Setup'
$LogPath = Join-Path $env:TEMP ("G29-DualSense-Setup-{0}.log" -f (Get-Date -Format 'yyyyMMdd-HHmmss'))

function Write-Step([string]$Message) {
    Write-Host "`n==> $Message" -ForegroundColor Cyan
}

function Refresh-Path {
    $machinePath = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = "$machinePath;$userPath"
}

function Invoke-Native([string]$FilePath, [string[]]$Arguments, [string]$Label) {
    Write-Host "    $Label" -ForegroundColor DarkGray
    & $FilePath @Arguments | Out-Host
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        throw "$Label failed (exit code $code)."
    }
}

function Download-File([string]$Uri, [string]$Destination) {
    Write-Host "    Downloading $Uri" -ForegroundColor DarkGray
    Invoke-WebRequest -Uri $Uri -OutFile $Destination -UseBasicParsing -TimeoutSec 900
    if (!(Test-Path $Destination) -or (Get-Item $Destination).Length -lt 1024) {
        throw "Download did not produce a valid file: $Destination"
    }
}

function Get-CMakePath {
    Refresh-Path
    $cmd = Get-Command cmake.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    $paths = @(
        "$env:ProgramFiles\CMake\bin\cmake.exe",
        "$env:LOCALAPPDATA\Programs\CMake\bin\cmake.exe"
    )
    foreach ($candidate in $paths) {
        if (Test-Path $candidate) { return $candidate }
    }
    return $null
}

function Get-VSWherePath {
    $candidate = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $candidate) { return $candidate }
    return $null
}

function Ensure-BuildTools {
    Write-Step 'Checking Windows build tools'
    $wingetCommand = Get-Command winget.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$wingetCommand) {
        throw 'Windows Package Manager (winget) was not found. Install/update App Installer from the Microsoft Store, then run Install.bat again.'
    }
    $winget = $wingetCommand.Source

    $cmake = Get-CMakePath
    if (!$cmake) {
        Write-Host '    Installing CMake (one time)...' -ForegroundColor Yellow
        Invoke-Native $winget @('install', '--exact', '--id', 'Kitware.CMake', '--source', 'winget', '--silent', '--accept-package-agreements', '--accept-source-agreements') 'CMake installation'
        $cmake = Get-CMakePath
    }
    if (!$cmake) { throw 'CMake installation completed but cmake.exe could not be located.' }

    $vswhere = Get-VSWherePath
    $vsWithCpp = $null
    $vs2022Any = $null
    if ($vswhere) {
        # Use the VS 2022 generator explicitly, rather than accidentally detecting a newer IDE.
        $vs2022Any = (& $vswhere -latest -products '*' -version '[17.0,18.0)' -property installationPath 2>$null | Select-Object -First 1)
        $vsWithCpp = (& $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
    }

    if (!$vsWithCpp) {
        if ($vs2022Any) {
            Write-Host '    Adding the C++ workload to the existing Visual Studio 2022 installation...' -ForegroundColor Yellow
            $vsInstaller = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vs_installer.exe"
            if (!(Test-Path $vsInstaller)) { throw 'Visual Studio Installer was not found to add the C++ workload.' }
            Invoke-Native $vsInstaller @('modify', '--installPath', $vs2022Any, '--add', 'Microsoft.VisualStudio.Workload.VCTools', '--includeRecommended', '--quiet', '--norestart', '--wait') 'Adding Visual Studio C++ workload'
        }
        else {
            Write-Host '    Installing Visual Studio 2022 C++ Build Tools (one time; this is a large download)...' -ForegroundColor Yellow
            $override = '--wait --quiet --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
            Invoke-Native $winget @('install', '--exact', '--id', 'Microsoft.VisualStudio.2022.BuildTools', '--source', 'winget', '--silent', '--accept-package-agreements', '--accept-source-agreements', '--override', $override) 'Visual Studio C++ Build Tools installation'
        }

        $vswhere = Get-VSWherePath
        if ($vswhere) {
            $vsWithCpp = (& $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1)
        }
    }

    if (!$vsWithCpp) {
        throw 'Visual Studio C++ Build Tools were not detected. Re-run the installer after the Visual Studio Installer finishes or install the Desktop development with C++ workload.'
    }

    $devCmd = Join-Path $vsWithCpp 'Common7\Tools\VsDevCmd.bat'
    if (!(Test-Path $devCmd)) { throw "Visual Studio developer environment not found: $devCmd" }
    return @{ CMake = $cmake; VsInstall = $vsWithCpp; VsDevCmd = $devCmd }
}

function Ensure-Vcpkg {
    Write-Step 'Preparing SDL2 (automatic dependency setup)'
    $vcpkgRoot = Join-Path $WorkRoot 'vcpkg'
    $vcpkgExe = Join-Path $vcpkgRoot 'vcpkg.exe'
    if (!(Test-Path $vcpkgExe)) {
        $zip = Join-Path $WorkRoot 'vcpkg-master.zip'
        $extract = Join-Path $WorkRoot 'vcpkg-extract'
        New-Item -ItemType Directory -Force -Path $WorkRoot | Out-Null
        if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
        Download-File 'https://github.com/microsoft/vcpkg/archive/refs/heads/master.zip' $zip
        Expand-Archive -Path $zip -DestinationPath $extract -Force
        $source = Join-Path $extract 'vcpkg-master'
        if (!(Test-Path $source)) { throw 'Could not unpack the vcpkg source archive.' }
        if (Test-Path $vcpkgRoot) { Remove-Item $vcpkgRoot -Recurse -Force }
        Move-Item $source $vcpkgRoot
        $bootstrap = Join-Path $vcpkgRoot 'bootstrap-vcpkg.bat'
        Invoke-Native $env:ComSpec @('/d', '/c', "`"$bootstrap`" -disableMetrics") 'vcpkg bootstrap'
    }

    if (!(Test-Path $vcpkgExe)) { throw 'vcpkg bootstrap did not create vcpkg.exe.' }
    Invoke-Native $vcpkgExe @('install', 'sdl2:x64-windows', '--disable-metrics') 'SDL2 installation'
    return $vcpkgRoot
}

function Get-ViiperLibrary([string]$Destination) {
    Write-Step 'Downloading the official VIIPER library'
    $headers = @{ 'User-Agent' = 'G29-DualSense-Bridge-Installer'; 'Accept' = 'application/vnd.github+json' }
    $release = Invoke-RestMethod -Uri 'https://api.github.com/repos/DualSenseClient/VIIPER/releases/latest' -Headers $headers -TimeoutSec 60
    $asset = $release.assets | Where-Object { $_.name -eq 'libVIIPER-windows-amd64.zip' } | Select-Object -First 1
    if (!$asset) {
        throw "The latest VIIPER release ($($release.tag_name)) did not contain libVIIPER-windows-amd64.zip. Check the VIIPER release page before retrying."
    }

    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    $archive = Join-Path $WorkRoot $asset.name
    Download-File $asset.browser_download_url $archive

    if ($asset.digest -and $asset.digest -match '^sha256:(.+)$') {
        $expected = $Matches[1].ToLowerInvariant()
        $actual = (Get-FileHash -Path $archive -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actual -ne $expected) { throw 'VIIPER download SHA-256 validation failed; the archive was rejected.' }
    }

    $extract = Join-Path $WorkRoot 'viiper-extract'
    if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
    Expand-Archive -Path $archive -DestinationPath $extract -Force
    foreach ($fileName in @('libVIIPER.h', 'libVIIPER.dll', 'libVIIPER.def')) {
        $file = Get-ChildItem -Path $extract -Filter $fileName -File -Recurse | Select-Object -First 1
        if (!$file) { throw "The VIIPER archive is missing $fileName." }
        Copy-Item $file.FullName (Join-Path $Destination $fileName) -Force
    }
    return $Destination
}

function Build-ViiperImportLibrary([string]$VsDevCmd, [string]$ViiperRoot) {
    Write-Step 'Preparing the VIIPER import library'
    $definition = Join-Path $ViiperRoot 'libVIIPER.def'
    $importLibrary = Join-Path $ViiperRoot 'libVIIPER.lib'
    if (Test-Path $importLibrary) { return $importLibrary }

    $cmdFile = Join-Path $WorkRoot 'make-viiper-import-lib.cmd'
    @"
@echo off
call "$VsDevCmd" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b %errorlevel%
lib.exe /def:"$definition" /machine:x64 /out:"$importLibrary"
exit /b %errorlevel%
"@ | Set-Content -Path $cmdFile -Encoding ASCII
    Invoke-Native $env:ComSpec @('/d', '/c', "`"$cmdFile`"") 'Creating the VIIPER import library'
    if (!(Test-Path $importLibrary)) { throw 'lib.exe did not produce libVIIPER.lib.' }
    return $importLibrary
}

function Install-Shortcuts([string]$AppDirectory) {
    $desktop = [Environment]::GetFolderPath('Desktop')
    $programs = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\G29 DualSense Bridge'
    New-Item -ItemType Directory -Force -Path $programs | Out-Null
    $shell = New-Object -ComObject WScript.Shell

    foreach ($entry in @(
        @{ Name = 'G29 DualSense Bridge'; File = 'Start Bridge.bat' },
        @{ Name = 'Calibrate G29'; File = 'Calibrate G29.bat' }
    )) {
        $target = Join-Path $AppDirectory $entry.File
        foreach ($folder in @($desktop, $programs)) {
            $shortcutPath = Join-Path $folder ($entry.Name + '.lnk')
            $shortcut = $shell.CreateShortcut($shortcutPath)
            $shortcut.TargetPath = $target
            $shortcut.WorkingDirectory = $AppDirectory
            $shortcut.IconLocation = (Join-Path $AppDirectory 'g29_dualsense_bridge.exe') + ',0'
            $shortcut.Save()
        }
    }
}

try {
    Start-Transcript -Path $LogPath -Force | Out-Null
    Write-Host 'G29 -> virtual DualSense automatic setup' -ForegroundColor Green
    Write-Host "Install location: $InstallRoot"

    if ($env:OS -ne 'Windows_NT' -or [Environment]::Is64BitOperatingSystem -ne $true) {
        throw 'This one-click installer currently supports 64-bit Windows 10/11 only.'
    }

    New-Item -ItemType Directory -Force -Path $WorkRoot, $InstallRoot | Out-Null
    $tools = Ensure-BuildTools
    $vcpkgRoot = Ensure-Vcpkg

    $viiperRoot = Join-Path $WorkRoot 'viiper'
    Get-ViiperLibrary $viiperRoot | Out-Null
    Build-ViiperImportLibrary $tools.VsDevCmd $viiperRoot | Out-Null

    Write-Step 'Building the bridge application'
    $buildRoot = Join-Path $WorkRoot 'build'
    if (Test-Path $buildRoot) { Remove-Item $buildRoot -Recurse -Force }
    $toolchain = Join-Path $vcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
    Invoke-Native $tools.CMake @(
        '-S', $ProjectRoot,
        '-B', $buildRoot,
        '-G', 'Visual Studio 17 2022',
        '-A', 'x64',
        "-DCMAKE_TOOLCHAIN_FILE=$toolchain",
        "-DVIIPER_ROOT=$viiperRoot"
    ) 'CMake configuration'
    Invoke-Native $tools.CMake @('--build', $buildRoot, '--config', 'Release', '--parallel') 'C++ build'

    $builtExe = Join-Path $buildRoot 'Release\g29_dualsense_bridge.exe'
    if (!(Test-Path $builtExe)) { throw "Build completed, but the executable was not found: $builtExe" }

    Write-Step 'Installing the bridge files'
    Copy-Item $builtExe (Join-Path $InstallRoot 'g29_dualsense_bridge.exe') -Force
    Copy-Item (Join-Path $viiperRoot 'libVIIPER.dll') $InstallRoot -Force

    $sdlRuntime = Join-Path $vcpkgRoot 'installed\x64-windows\bin\SDL2.dll'
    if (!(Test-Path $sdlRuntime)) {
        $sdlRuntime = (Get-ChildItem (Join-Path $vcpkgRoot 'installed\x64-windows') -Filter 'SDL2.dll' -File -Recurse | Select-Object -First 1).FullName
    }
    if (!$sdlRuntime -or !(Test-Path $sdlRuntime)) { throw 'SDL2.dll was not found in the installed vcpkg package.' }
    Copy-Item $sdlRuntime $InstallRoot -Force

    $defaultConfig = Join-Path $InstallRoot 'mapping.ini'
    if (!(Test-Path $defaultConfig)) { Copy-Item (Join-Path $ProjectRoot 'mapping.ini') $defaultConfig }
    Copy-Item (Join-Path $ProjectRoot 'LICENSE') (Join-Path $InstallRoot 'LICENSE') -Force
    Copy-Item (Join-Path $ProjectRoot 'README.md') (Join-Path $InstallRoot 'README.md') -Force
    Copy-Item (Join-Path $ProjectRoot 'Uninstall.ps1') (Join-Path $InstallRoot 'Uninstall.ps1') -Force

    @'
@echo off
cd /d "%~dp0"
"%~dp0g29_dualsense_bridge.exe" --config "%~dp0mapping.ini"
if errorlevel 1 (
  echo.
  echo The bridge stopped with an error. Check the message above and README.md.
  pause
)
'@ | Set-Content -Path (Join-Path $InstallRoot 'Start Bridge.bat') -Encoding ASCII

    @'
@echo off
cd /d "%~dp0"
echo Move the steering wheel and each pedal, then press the G29 buttons.
echo Note the axis and button indices, then edit mapping.ini.
echo Press Ctrl+C to close the monitor.
echo.
"%~dp0g29_dualsense_bridge.exe" --config "%~dp0mapping.ini" --monitor
pause
'@ | Set-Content -Path (Join-Path $InstallRoot 'Calibrate G29.bat') -Encoding ASCII

    if (!$SkipDriverSetup) {
        Write-Step 'Installing the required USB/IP driver through the official VIIPER release'
        Write-Host '    VIIPER installs the matching signed usbip-win2 driver (0.9.8.1).' -ForegroundColor Yellow
        Write-Host '    Windows may show a UAC prompt and may require a reboot.' -ForegroundColor Yellow

        # Do not use the old hosted install.ps1 endpoint or Winget: both have
        # proven unreliable. Download the signed installer executable directly
        # from the official GitHub Releases API and let its own installer manage USBIP.
        $viiperExe = Join-Path $WorkRoot 'viiper-windows-amd64.exe'
        $headers = @{
            'User-Agent' = 'G29-DualSense-Bridge-Installer'
            'Accept' = 'application/vnd.github+json'
        }
        $release = Invoke-RestMethod -Uri 'https://api.github.com/repos/Alia5/VIIPER/releases/latest' -Headers $headers -TimeoutSec 60
        $asset = $release.assets | Where-Object { $_.name -eq 'viiper-windows-amd64.exe' } | Select-Object -First 1
        if (!$asset) {
            throw "The official VIIPER release ($($release.tag_name)) does not contain viiper-windows-amd64.exe. See https://github.com/Alia5/VIIPER/releases. No unverified driver was installed."
        }

        Download-File $asset.browser_download_url $viiperExe
        if ($asset.digest -and $asset.digest -match '^sha256:(.+)$') {
            $expected = $Matches[1].ToLowerInvariant()
            $actual = (Get-FileHash -Path $viiperExe -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($actual -ne $expected) {
                Remove-Item $viiperExe -Force -ErrorAction SilentlyContinue
                throw 'VIIPER executable SHA-256 validation failed. The download was rejected.'
            }
        }

        # Validate the Authenticode signature when present; reject explicitly invalid signatures.
        $signature = Get-AuthenticodeSignature -FilePath $viiperExe
        if ($signature.Status -eq 'NotSigned' -or $signature.Status -eq 'Valid') {
            if ($signature.Status -eq 'Valid') {
                Write-Host "    Verified signed VIIPER executable: $($signature.SignerCertificate.Subject)" -ForegroundColor Green
            }
        }
        else {
            throw "VIIPER executable signature validation failed: $($signature.Status). Download rejected."
        }

        Invoke-Native $viiperExe @('install', '--quiet') 'Installing VIIPER and its required usbip-win2 driver'

        $installedViiper = Join-Path $env:LOCALAPPDATA 'VIIPER\viiper.exe'
        if (!(Test-Path $installedViiper)) {
            throw "VIIPER installer returned success, but its expected executable was not found at $installedViiper. Check the VIIPER installation log and rerun Setup.ps1 -SkipDriverSetup only if the driver is already installed."
        }
    }

    Install-Shortcuts $InstallRoot

    Write-Step 'Setup complete'
    Write-Host "Installed to: $InstallRoot" -ForegroundColor Green
    Write-Host 'Desktop shortcuts created: G29 DualSense Bridge and Calibrate G29.' -ForegroundColor Green
    Write-Host 'Connect the G29, run Calibrate G29 once, and correct mapping.ini if your axis/button indices differ.'
    Write-Host "Setup log: $LogPath"
    Write-Host 'A Windows reboot may be required after the USB/IP driver installation.' -ForegroundColor Yellow
    # Temporary source archives, vcpkg and intermediate build files are no longer needed.
    Remove-Item $WorkRoot -Recurse -Force -ErrorAction SilentlyContinue
}
catch {
    Write-Host "`nSETUP FAILED: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "Log file: $LogPath" -ForegroundColor Yellow
    exit 1
}
finally {
    try { Stop-Transcript | Out-Null } catch { }
}
