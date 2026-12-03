# Logitech G29 -> virtual DualSense bridge

A Windows-first bridge that reads a Logitech G29 through SDL2 and feeds its input into a virtual Sony DualSense created by VIIPER.

## Easiest install (Windows 10/11, x64)

1. Extract the project ZIP to a normal folder.
2. Connect the G29 and run **`Install.bat`**.
3. Approve the Windows prompts when asked. The installer sets up the C++ build tools and SDL2, downloads the official VIIPER library, builds the app, and runs the official VIIPER installer for the required USB/IP driver.
4. Reboot Windows if the USB/IP installer requests it.
5. Run **Calibrate G29** from the desktop once. Move the wheel/pedals and press buttons to identify the input indices. Edit `mapping.ini` only if the detected indices do not match the defaults.
6. Run **G29 DualSense Bridge** from the desktop when you want to use it.

The installer creates desktop and Start Menu shortcuts. It preserves an existing `mapping.ini` when updating the app.

### What gets installed

- Visual Studio 2022 C++ Build Tools and CMake (only if missing), via Windows Package Manager (`winget`).
- SDL2, installed locally by vcpkg for the one-time build.
- The latest published Windows x64 `libVIIPER` release from the official VIIPER GitHub releases. Note that the `DualSenseClient/VIIPER` repository was archived on October 25, 2026; the installer therefore uses its last published release rather than expecting ongoing updates.
- The VIIPER/USBIP prerequisite through the official VIIPER PowerShell installer. Its Windows setup requires signed `usbip-win2` **0.9.8.1**; Windows may display a UAC prompt and require a reboot.
- The bridge executable and its runtime DLLs, installed under `%LOCALAPPDATA%\Programs\G29-DualSense-Bridge`.

The vcpkg downloads and intermediate build files are removed after a successful build. Visual Studio Build Tools and CMake are left installed because they are machine-wide development tools that other software may use.

**Security note:** the VIIPER installer installs a kernel-mode USB/IP driver and may add its signing certificate to the Windows trust store. Only continue if you trust the official VIIPER and usbip-win2 projects. The upstream installer is downloaded from the official VIIPER stable installer URL at setup time. The upstream bootstrap may also register/start the standalone VIIPER server; this bridge uses `libVIIPER` in-process and does not require you to manage that server manually.

If the correct USB/IP driver is already installed, you can omit that part on a later setup run with `powershell -ExecutionPolicy Bypass -File .\Setup.ps1 -SkipDriverSetup`.

### Requirements / limitations

- Windows 10 or Windows 11, 64-bit.
- Internet access during installation.
- `winget` (Windows Package Manager / App Installer).
- Administrator approval may be required for Visual Studio Build Tools and the USB/IP driver.
- Reboot may be required after driver installation.
- Connect the G29 directly and ensure Windows/Logitech software recognizes it.

The application itself does not need to run as administrator after installation.

## Default input mapping

| Logitech G29 input | Virtual DualSense output |
|---|---|
| Steering wheel | Left stick X |
| Accelerator | R2 (analog) |
| Brake | L2 (analog) |
| Clutch | Circle (digital handbrake by default) |
| G29 buttons | Cross, Circle, Square, Triangle, L1/R1, Create, Options, L3/R3, PS, touchpad click |
| G29 D-pad / hat | DualSense D-pad |

A DualSense has no separate analog handbrake axis, so the clutch is converted into a digital button. Change `clutch_handbrake_button` in `mapping.ini` to `l1`, `r1`, `cross`, `circle`, etc. if the game expects a different handbrake button.

SDL axis and button numbering can vary between driver stacks. The included defaults are a starting point, not a pre-calibrated profile for every G29/driver combination.

## Manual setup / troubleshooting

- **No G29 detected:** make sure the wheel is connected, recognized by Windows, and visible in `joy.cpl` (Windows Game Controllers). Close other remapping utilities and try reconnecting it.
- **Wrong wheel or pedal axes:** run `Calibrate G29` or `g29_dualsense_bridge.exe --monitor`, note the raw axis numbers, and adjust `wheel_axis`, `gas_axis`, `brake_axis`, and `clutch_axis` in `mapping.ini`.
- **Steering backwards:** set `wheel_invert=true`.
- **A pedal is backwards:** set the corresponding `*_invert=true`. If the pedal range does not cover the signed 16-bit range, adjust `pedal_raw_min` / `pedal_raw_max`.
- **Steering does not reach full lock:** adjust `wheel_left`, `wheel_center`, and `wheel_right` using the raw monitor values.
- **Buttons are wrong:** use the monitor and change the `*_button` indices. Set an unused mapping to `-1`.
- **Driver installation failed:** rerun `Install.bat`, or install the required USB/IP components from the official VIIPER installation guide. Use usbip-win2 0.9.8.1; do not substitute older builds.
- **The virtual DualSense does not appear:** reboot after USB/IP driver installation, then start the bridge again. See the VIIPER/USBIP driver logs if it still fails.
- **Game sees both the physical wheel and the virtual pad:** this bridge does not hide the physical G29. Disable duplicate mappings in other remapping utilities if they cause double input.

## Build manually (Windows)

The one-click installer performs these steps automatically. For manual builds, install Visual Studio 2022 Build Tools with the C++ workload, CMake, and vcpkg; install `sdl2:x64-windows`; download the matching x64 VIIPER release archive; generate `libVIIPER.lib` from `libVIIPER.def` using the Visual Studio `lib.exe`; then configure/build using CMake:

```powershell
cmake -S . -B build `
  -DCMAKE_TOOLCHAIN_FILE=C:\path\to\vcpkg\scripts\buildsystems\vcpkg.cmake `
  -DVIIPER_ROOT=C:\path\to\VIIPER
cmake --build build --config Release
```

Copy `libVIIPER.dll` and the vcpkg `SDL2.dll` next to `g29_dualsense_bridge.exe`.

## Linux

The C++ application can also be built on Linux with SDL2 development files and the VIIPER Linux shared library. USBIP and the `vhci-hcd` kernel module must be installed and loaded. The automatic installer included here is Windows-only.

```bash
cmake -S . -B build -DVIIPER_ROOT=/path/to/viiper
cmake --build build -j
```

Run with the permissions required by your distribution's USB/IP setup.

## Uninstall

Run `Uninstall.ps1` from the installed folder. It removes the bridge and its shortcuts. It intentionally leaves CMake, Visual Studio Build Tools, VIIPER and the USB/IP driver installed because they may be used by other applications. Remove those separately from Windows Installed Apps only when you are sure nothing else needs them.

## License

The project includes the GPL-3.0 license. Linking directly against `libVIIPER` requires the application to be distributed under GPL-3.0 or a compatible license.
