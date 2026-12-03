# Logitech G29 → Virtual PlayStation 5 DualSense Controller

A lightweight controller bridge that translates inputs from a Logitech G29 racing wheel into a virtual PlayStation 5 DualSense controller.

The project allows racing wheels to be used in games that support PlayStation controllers but do not natively support the Logitech G29 or require a gamepad instead of a steering wheel.

## Features

- Translates Logitech G29 steering wheel input into the DualSense left analog stick.
- Maps accelerator and brake pedals to the DualSense analog triggers.
- Maps the clutch pedal to a digital handbrake button.
- Maps steering wheel buttons to DualSense face buttons, shoulder buttons, and D-pad directions.
- Supports configurable button and axis mappings.
- Provides an input monitoring mode for identifying axes and buttons.
- Uses a virtual DualSense device rather than requiring a physical controller.
- Includes an automated Windows installation process.

## How It Works

The application acts as a bridge between the Logitech G29 and a virtual DualSense controller.

It consists of three main components:

1. **SDL2** – Detects and reads input from the physical Logitech G29.
2. **G29 DualSense Bridge** – Processes the wheel, pedal, and button inputs and translates them into DualSense-compatible values.
3. **VIIPER** – Provides the virtual USB DualSense controller interface.

### Input processing

The program continuously reads the G29's input state, including:

- Steering wheel rotation
- Accelerator pedal position
- Brake pedal position
- Clutch pedal position
- Steering wheel buttons
- D-pad or hat-switch input

These values are translated into the corresponding virtual controller state and sent to VIIPER.

For example, rotating the G29 steering wheel changes the horizontal position of the virtual DualSense left analog stick. Pressing the accelerator gradually increases the virtual R2 trigger value.

This allows games to interpret the wheel as a PlayStation controller.

## Controller Mapping

The default configuration is designed for racing games.

| Logitech G29 Input | Virtual DualSense Input | Function |
|---|---|---|
| Steering wheel | Left Stick X | Steering |
| Accelerator pedal | R2 | Throttle |
| Brake pedal | L2 | Braking |
| Clutch pedal | Cross (X) | Handbrake |
| G29 L1 button | D-pad Left | Left indicator |
| G29 R1 button | D-pad Right | Right indicator |
| G29 L2 button | L1 | Left shoulder |
| G29 R2 button | R1 | Right shoulder |
| G29 button 0 | Cross (X) | Face button |
| G29 button 1 | Circle (O) | Face button |
| G29 button 2 | Square | Face button |
| G29 button 3 | Triangle | Face button |

Additional buttons can be configured through `mapping.ini`.

**Note:** The clutch pedal is mapped to a digital button because the DualSense does not have a dedicated analog handbrake input.

## Installation

### Requirements

- Windows 10 or Windows 11 (64-bit)
- Logitech G29 racing wheel and pedals
- Logitech G29 drivers
- Internet connection during initial installation
- Administrator permissions for driver installation

The software uses:

- SDL2 for input detection
- VIIPER for virtual DualSense emulation
- usbip-win2 for the virtual USB device infrastructure
- C++ for the input translation program

### Automatic Installation

The project includes an automated Windows installer.

1. Download the latest project release or clone this repository.
2. Extract the ZIP archive.
3. Run `Install.bat`.
4. Follow any Windows security or administrator prompts.
5. Restart Windows if requested.
6. Connect the Logitech G29.
7. Launch the G29 DualSense Bridge.

The installer handles the required development dependencies, downloads the necessary libraries, builds the application, and creates the required shortcuts.

The initial installation requires an internet connection.

### Manual Installation

Advanced users can build the application manually using the provided CMake configuration.

Required dependencies:

- CMake
- C++ compiler
- SDL2
- VIIPER development libraries

See the build instructions in the project documentation.

## Usage

### Starting the Bridge

After installation:

1. Connect the Logitech G29.
2. Make sure Windows recognizes the wheel.
3. Start `G29 DualSense Bridge`.
4. Wait for the virtual controller to initialize.
5. Launch your game.

The bridge continuously translates wheel and pedal inputs while running.

Keep the application running while playing.

### Input Monitoring and Calibration

Different drivers and operating systems can report slightly different axis and button indices.

To inspect the inputs reported by your G29, run:

```bash
g29_dualsense_bridge.exe --monitor
```

Move the steering wheel and press each pedal and button individually.

The monitor displays the corresponding axis values and button states.

Use this information to adjust the configuration if necessary.

## Configuration

The controller mapping is stored in:

```text
mapping.ini
```

This file allows users to change the input assignments without modifying the C++ source code.

### Example configuration

```ini
# Steering and pedal axes
wheel_axis=0
gas_axis=1
brake_axis=2
clutch_axis=3

# G29 wheel buttons
dpad_left_button=4
dpad_right_button=5

# DualSense shoulder buttons
l1_button=6
r1_button=7

# Face buttons
cross_button=0
circle_button=1
square_button=2
triangle_button=3
```

The example values are defaults and may need adjustment based on the input indices reported by SDL2.

Other configurable parameters include:

- Steering inversion
- Pedal inversion
- Steering center and range
- Pedal deadzones
- Clutch activation threshold
- D-pad configuration
- Button assignments

Always save a backup of your configuration before making changes.

## Troubleshooting

### The virtual controller does not appear

- Make sure VIIPER is installed correctly.
- Check whether the required USB/IP driver is installed.
- Restart Windows if the driver installation requested it.
- Restart the bridge application.

### The steering wheel moves in the wrong direction

Check the steering inversion setting in `mapping.ini`.

### The pedals behave incorrectly

Use monitor mode to identify the correct axis indices and check whether pedal inversion is required.

### Buttons are mapped incorrectly

Check the SDL button indices using monitor mode and update `mapping.ini`.

### The game does not recognize the virtual controller

- Make sure the bridge is running before starting the game.
- Check that the virtual DualSense is visible to Windows.
- Check whether the game supports DualSense or virtual PlayStation controllers.
- Check for conflicts with other controller-emulation applications.

## Project Structure

```text
G29-DualSense-Bridge/
│
├── main.cpp
├── mapping.ini
├── CMakeLists.txt
│
├── Install.bat
├── Setup.ps1
├── Uninstall.ps1
│
└── README.md
```

| File | Description |
|---|---|
| `main.cpp` | Main C++ input translation program |
| `mapping.ini` | Configurable controller mappings |
| `CMakeLists.txt` | CMake build configuration |
| `Install.bat` | Windows installation launcher |
| `Setup.ps1` | Automated dependency installation and build |
| `Uninstall.ps1` | Uninstallation script |
| `README.md` | Project documentation |

## Compatibility

The project is primarily designed for:

- Logitech G29 Driving Force
- Windows 10 and Windows 11
- Games supporting PlayStation controllers(can be used with Remote Play)
- My only purpose was to play GTA 6 with my Logitech G29

Other SDL2-compatible racing wheels may work, but their axis and button mappings may need adjustment.

## Limitations

- A virtual controller must be created successfully before games can receive its inputs.
- The clutch-to-handbrake mapping is digital rather than analog.
- The default button indices may differ depending on the installed Logitech driver.
- Game compatibility depends on how the game detects virtual PlayStation controllers.
- VIIPER and its USB/IP driver are external dependencies.

## Contributing

Contributions, bug reports, and suggestions are welcome, although I don't plan on updating this repository.

If you encounter an issue, please include:

- Windows version
- Logitech G29 driver version
- Error messages
- Relevant input-monitor output
- Game in which the issue occurs

## License

See the `LICENSE` file included in this repository for licensing information.

---

**Disclaimer:** This is an independent community project. Logitech, Sony, PlayStation, DualSense, and VIIPER are trademarks or products of their respective owners. This project is not affiliated with or endorsed by Logitech or Sony.
