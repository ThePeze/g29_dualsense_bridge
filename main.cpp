// G29 -> virtual Sony DualSense bridge
// Requires SDL2 and libVIIPER. See README.md for setup and licensing.

#include <SDL.h>
#include "libVIIPER.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <csignal>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

namespace {
volatile std::sig_atomic_t g_stop = 0;
void onSigInt(int) { g_stop = 1; }

constexpr uint32_t DS_SQUARE   = 0x00000010;
constexpr uint32_t DS_CROSS    = 0x00000020;
constexpr uint32_t DS_CIRCLE   = 0x00000040;
constexpr uint32_t DS_TRIANGLE = 0x00000080;
constexpr uint32_t DS_L1       = 0x00000100;
constexpr uint32_t DS_R1       = 0x00000200;
constexpr uint32_t DS_L2_BTN   = 0x00000400;
constexpr uint32_t DS_R2_BTN   = 0x00000800;
constexpr uint32_t DS_CREATE   = 0x00001000;
constexpr uint32_t DS_OPTIONS  = 0x00002000;
constexpr uint32_t DS_L3       = 0x00004000;
constexpr uint32_t DS_R3       = 0x00008000;
constexpr uint32_t DS_PS       = 0x00010000;
constexpr uint32_t DS_TOUCHPAD = 0x00020000;

struct ButtonMap {
    int cross = 0;
    int circle = 1;
    int square = 2;
    int triangle = 3;
    int l1 = 4;
    int r1 = 5;
    int create = 6;
    int options = 7;
    int l3 = 8;
    int r3 = 9;
    int ps = 10;
    int touchpad = 11;
};

struct Config {
    int deviceIndex = -1; // -1 = find a device whose name contains G29, or use the only device

    int wheelAxis = 0;
    int gasAxis = 1;
    int brakeAxis = 2;
    int clutchAxis = 3; // set to -1 to disable clutch/handbrake mapping
    int dpadHat = 0;    // set to -1 to disable hat mapping

    bool wheelInvert = false;
    bool gasInvert = false;
    bool brakeInvert = false;
    bool clutchInvert = false;

    int wheelCenter = 0;
    int wheelLeft = -32768;
    int wheelRight = 32767;
    int pedalRawMin = -32768;
    int pedalRawMax = 32767;

    float wheelDeadzone = 0.015f;
    float pedalDeadzone = 0.02f;
    float clutchThreshold = 0.55f;
    uint32_t clutchHandbrakeButton = DS_CIRCLE;

    ButtonMap buttons;
};

std::string trim(std::string s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string lower(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool parseBool(const std::string &s, bool fallback) {
    const auto v = lower(trim(s));
    if (v == "true" || v == "1" || v == "yes" || v == "on") return true;
    if (v == "false" || v == "0" || v == "no" || v == "off") return false;
    return fallback;
}

int parseInt(const std::string &s, int fallback) {
    try { return std::stoi(trim(s)); } catch (...) { return fallback; }
}

float parseFloat(const std::string &s, float fallback) {
    try { return std::stof(trim(s)); } catch (...) { return fallback; }
}

uint32_t parseHandbrakeButton(const std::string &s, uint32_t fallback) {
    const auto v = lower(trim(s));
    if (v == "cross") return DS_CROSS;
    if (v == "circle") return DS_CIRCLE;
    if (v == "square") return DS_SQUARE;
    if (v == "triangle") return DS_TRIANGLE;
    if (v == "l1") return DS_L1;
    if (v == "r1") return DS_R1;
    if (v == "create") return DS_CREATE;
    if (v == "options") return DS_OPTIONS;
    if (v == "l3") return DS_L3;
    if (v == "r3") return DS_R3;
    if (v == "ps") return DS_PS;
    if (v == "touchpad") return DS_TOUCHPAD;
    if (v == "none") return 0;
    return fallback;
}

void loadConfig(const std::string &path, Config &c) {
    std::ifstream in(path);
    if (!in) {
        std::cout << "No " << path << " found; using built-in defaults.\n";
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const auto key = lower(trim(line.substr(0, eq)));
        std::string val = trim(line.substr(eq + 1));
        // Allow inline comments in mapping.ini.
        const auto comment = val.find_first_of("#;");
        if (comment != std::string::npos) val = trim(val.substr(0, comment));

        if (key == "device_index") c.deviceIndex = parseInt(val, c.deviceIndex);
        else if (key == "wheel_axis") c.wheelAxis = parseInt(val, c.wheelAxis);
        else if (key == "gas_axis") c.gasAxis = parseInt(val, c.gasAxis);
        else if (key == "brake_axis") c.brakeAxis = parseInt(val, c.brakeAxis);
        else if (key == "clutch_axis") c.clutchAxis = parseInt(val, c.clutchAxis);
        else if (key == "dpad_hat") c.dpadHat = parseInt(val, c.dpadHat);
        else if (key == "wheel_invert") c.wheelInvert = parseBool(val, c.wheelInvert);
        else if (key == "gas_invert") c.gasInvert = parseBool(val, c.gasInvert);
        else if (key == "brake_invert") c.brakeInvert = parseBool(val, c.brakeInvert);
        else if (key == "clutch_invert") c.clutchInvert = parseBool(val, c.clutchInvert);
        else if (key == "wheel_center") c.wheelCenter = parseInt(val, c.wheelCenter);
        else if (key == "wheel_left") c.wheelLeft = parseInt(val, c.wheelLeft);
        else if (key == "wheel_right") c.wheelRight = parseInt(val, c.wheelRight);
        else if (key == "pedal_raw_min") c.pedalRawMin = parseInt(val, c.pedalRawMin);
        else if (key == "pedal_raw_max") c.pedalRawMax = parseInt(val, c.pedalRawMax);
        else if (key == "wheel_deadzone") c.wheelDeadzone = parseFloat(val, c.wheelDeadzone);
        else if (key == "pedal_deadzone") c.pedalDeadzone = parseFloat(val, c.pedalDeadzone);
        else if (key == "clutch_threshold") c.clutchThreshold = parseFloat(val, c.clutchThreshold);
        else if (key == "clutch_handbrake_button") c.clutchHandbrakeButton = parseHandbrakeButton(val, c.clutchHandbrakeButton);
        else if (key == "cross_button") c.buttons.cross = parseInt(val, c.buttons.cross);
        else if (key == "circle_button") c.buttons.circle = parseInt(val, c.buttons.circle);
        else if (key == "square_button") c.buttons.square = parseInt(val, c.buttons.square);
        else if (key == "triangle_button") c.buttons.triangle = parseInt(val, c.buttons.triangle);
        else if (key == "l1_button") c.buttons.l1 = parseInt(val, c.buttons.l1);
        else if (key == "r1_button") c.buttons.r1 = parseInt(val, c.buttons.r1);
        else if (key == "create_button") c.buttons.create = parseInt(val, c.buttons.create);
        else if (key == "options_button") c.buttons.options = parseInt(val, c.buttons.options);
        else if (key == "l3_button") c.buttons.l3 = parseInt(val, c.buttons.l3);
        else if (key == "r3_button") c.buttons.r3 = parseInt(val, c.buttons.r3);
        else if (key == "ps_button") c.buttons.ps = parseInt(val, c.buttons.ps);
        else if (key == "touchpad_button") c.buttons.touchpad = parseInt(val, c.buttons.touchpad);
    }
}

void logCallback(VIIPERLogLevel level, const char *message) {
    std::cerr << "[VIIPER " << static_cast<int>(level) << "] "
              << (message ? message : "") << '\n';
}

void printDevices() {
    const int count = SDL_NumJoysticks();
    std::cout << "Detected " << count << " joystick(s):\n";
    for (int i = 0; i < count; ++i) {
        const char *name = SDL_JoystickNameForIndex(i);
        std::cout << "  [" << i << "] " << (name ? name : "(unknown)") << '\n';
    }
}

int chooseDevice(const Config &c) {
    const int count = SDL_NumJoysticks();
    if (c.deviceIndex >= 0) {
        if (c.deviceIndex < count) return c.deviceIndex;
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        const char *name = SDL_JoystickNameForIndex(i);
        if (name && lower(name).find("g29") != std::string::npos) return i;
    }
    return count == 1 ? 0 : -1;
}

int16_t axisValue(SDL_Joystick *joy, int axis) {
    if (axis < 0 || axis >= SDL_JoystickNumAxes(joy)) return 0;
    return SDL_JoystickGetAxis(joy, axis);
}

bool buttonDown(SDL_Joystick *joy, int button) {
    if (button < 0 || button >= SDL_JoystickNumButtons(joy)) return false;
    return SDL_JoystickGetButton(joy, button) != 0;
}

float applyDeadzone(float v, float dz) {
    dz = std::clamp(dz, 0.0f, 0.95f);
    const float a = std::fabs(v);
    if (a <= dz) return 0.0f;
    const float scaled = (a - dz) / (1.0f - dz);
    return std::copysign(scaled, v);
}

float normalizeWheel(int raw, const Config &c) {
    float v = 0.0f;
    if (raw < c.wheelCenter) {
        const int denom = c.wheelCenter - c.wheelLeft;
        if (denom != 0) v = static_cast<float>(raw - c.wheelCenter) / static_cast<float>(denom);
    } else {
        const int denom = c.wheelRight - c.wheelCenter;
        if (denom != 0) v = static_cast<float>(raw - c.wheelCenter) / static_cast<float>(denom);
    }
    v = std::clamp(v, -1.0f, 1.0f);
    if (c.wheelInvert) v = -v;
    return applyDeadzone(v, c.wheelDeadzone);
}

float normalizePedal(int raw, bool invert, const Config &c) {
    if (c.pedalRawMax == c.pedalRawMin) return 0.0f;
    float p = static_cast<float>(raw - c.pedalRawMin) /
              static_cast<float>(c.pedalRawMax - c.pedalRawMin);
    p = std::clamp(p, 0.0f, 1.0f);
    if (invert) p = 1.0f - p;
    p = std::clamp(c.pedalDeadzone, 0.0f, 0.95f) >= p ? 0.0f :
        (p - std::clamp(c.pedalDeadzone, 0.0f, 0.95f)) /
        (1.0f - std::clamp(c.pedalDeadzone, 0.0f, 0.95f));
    return std::clamp(p, 0.0f, 1.0f);
}

int8_t toStick(float v) {
    const int n = static_cast<int>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f));
    return static_cast<int8_t>(std::clamp(n, -127, 127));
}

uint8_t toTrigger(float v) {
    const int n = static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
    return static_cast<uint8_t>(std::clamp(n, 0, 255));
}

void addMappedButtons(DSDeviceState &state, SDL_Joystick *joy, const ButtonMap &m) {
    if (buttonDown(joy, m.cross)) state.Buttons |= DS_CROSS;
    if (buttonDown(joy, m.circle)) state.Buttons |= DS_CIRCLE;
    if (buttonDown(joy, m.square)) state.Buttons |= DS_SQUARE;
    if (buttonDown(joy, m.triangle)) state.Buttons |= DS_TRIANGLE;
    if (buttonDown(joy, m.l1)) state.Buttons |= DS_L1;
    if (buttonDown(joy, m.r1)) state.Buttons |= DS_R1;
    if (buttonDown(joy, m.create)) state.Buttons |= DS_CREATE;
    if (buttonDown(joy, m.options)) state.Buttons |= DS_OPTIONS;
    if (buttonDown(joy, m.l3)) state.Buttons |= DS_L3;
    if (buttonDown(joy, m.r3)) state.Buttons |= DS_R3;
    if (buttonDown(joy, m.ps)) state.Buttons |= DS_PS;
    if (buttonDown(joy, m.touchpad)) state.Buttons |= DS_TOUCHPAD;
}

void addDpad(DSDeviceState &state, SDL_Joystick *joy, int hatIndex) {
    if (hatIndex < 0 || hatIndex >= SDL_JoystickNumHats(joy)) return;
    const Uint8 hat = SDL_JoystickGetHat(joy, hatIndex);
    if (hat & SDL_HAT_UP) state.DPad |= 0x01;
    if (hat & SDL_HAT_DOWN) state.DPad |= 0x02;
    if (hat & SDL_HAT_LEFT) state.DPad |= 0x04;
    if (hat & SDL_HAT_RIGHT) state.DPad |= 0x08;
}

void printMonitorLine(SDL_Joystick *joy) {
    std::cout << "\raxes:";
    for (int i = 0; i < SDL_JoystickNumAxes(joy); ++i)
        std::cout << ' ' << i << '=' << std::setw(6) << axisValue(joy, i);
    std::cout << " | buttons:";
    bool any = false;
    for (int i = 0; i < SDL_JoystickNumButtons(joy); ++i) {
        if (buttonDown(joy, i)) { std::cout << ' ' << i; any = true; }
    }
    if (!any) std::cout << " -";
    std::cout << "   " << std::flush;
}

void printUsage(const char *exe) {
    std::cout << "Usage: " << exe << " [--config mapping.ini] [--monitor]\n"
              << "  --config FILE  Load axis/button mappings (default: mapping.ini)\n"
              << "  --monitor      Only display raw G29 axes/buttons; do not create a virtual pad\n"
              << "  --help         Show this help\n";
}
} // namespace

int main(int argc, char **argv) {
    // Resolve the default config next to the executable, not the caller's current directory.
    std::string configPath = (std::filesystem::absolute(argv[0]).parent_path() / "mapping.ini").string();
    bool monitorOnly = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") { printUsage(argv[0]); return 0; }
        if (arg == "--monitor") { monitorOnly = true; continue; }
        if (arg == "--config" && i + 1 < argc) { configPath = argv[++i]; continue; }
        std::cerr << "Unknown argument: " << arg << '\n';
        printUsage(argv[0]);
        return 2;
    }

    Config cfg;
    loadConfig(configPath, cfg);

#if defined(SDL_MAIN_HANDLED)
    SDL_SetMainReady();
#endif
    if (SDL_Init(SDL_INIT_JOYSTICK) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }
    SDL_JoystickEventState(SDL_ENABLE);
    printDevices();

    const int deviceIndex = chooseDevice(cfg);
    if (deviceIndex < 0) {
        std::cerr << "Could not choose the G29 automatically. Set device_index in mapping.ini.\n";
        SDL_Quit();
        return 1;
    }

    SDL_Joystick *joy = SDL_JoystickOpen(deviceIndex);
    if (!joy) {
        std::cerr << "Could not open joystick: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    std::cout << "Using: " << (SDL_JoystickName(joy) ? SDL_JoystickName(joy) : "(unknown)")
              << " | axes=" << SDL_JoystickNumAxes(joy)
              << " buttons=" << SDL_JoystickNumButtons(joy)
              << " hats=" << SDL_JoystickNumHats(joy) << '\n';

    auto checkAxis = [&](const char *label, int index, bool required) {
        if (index >= SDL_JoystickNumAxes(joy) || index < -1 || (required && index == -1)) {
            std::cerr << "Warning: " << label << " axis index " << index
                      << " is not available. Adjust mapping.ini.\n";
        }
    };
    checkAxis("wheel", cfg.wheelAxis, true);
    checkAxis("gas", cfg.gasAxis, true);
    checkAxis("brake", cfg.brakeAxis, true);
    checkAxis("clutch", cfg.clutchAxis, false);
    const int axisCount = SDL_JoystickNumAxes(joy);
    if (cfg.wheelAxis < 0 || cfg.wheelAxis >= axisCount ||
        cfg.gasAxis < 0 || cfg.gasAxis >= axisCount ||
        cfg.brakeAxis < 0 || cfg.brakeAxis >= axisCount) {
        std::cerr << "Wheel, gas, and brake must each be assigned to a valid axis. "
                     "Correct mapping.ini first.\n";
        SDL_JoystickClose(joy);
        SDL_Quit();
        return 1;
    }

    std::signal(SIGINT, onSigInt);
    std::cout << "Press Ctrl+C to stop. Use --monitor to inspect raw axis/button numbers.\n";

    USBServerHandle serverHandle = 0;
    DSDeviceHandle deviceHandle = 0;
    bool serverStarted = false;
    bool deviceCreated = false;

    if (!monitorOnly) {
        static char serverAddress[] = "localhost:3245";
        USBServerConfig serverConfig{};
        serverConfig.addr = serverAddress;
        serverConfig.write_batch_flush_interval_ms = 1;

        if (!NewUSBServer(&serverConfig, &serverHandle, logCallback)) {
            std::cerr << "Failed to start libVIIPER. Check the VIIPER/USBIP installation.\n";
            SDL_JoystickClose(joy);
            SDL_Quit();
            return 1;
        }
        serverStarted = true;

        uint32_t busID = 0;
        if (!CreateUSBBus(serverHandle, &busID)) {
            std::cerr << "Failed to create the VIIPER USB bus.\n";
            CloseUSBServer(serverHandle);
            SDL_JoystickClose(joy);
            SDL_Quit();
            return 1;
        }

        DSMetaState defaultMeta{};
        if (!CreateDualSenseDevice(serverHandle, &deviceHandle, busID, true, 0, 0, &defaultMeta)) {
            std::cerr << "Failed to create the virtual DualSense.\n";
            CloseUSBServer(serverHandle);
            SDL_JoystickClose(joy);
            SDL_Quit();
            return 1;
        }
        deviceCreated = true;
        std::cout << "Virtual DualSense created. It should now appear in Windows/game controller settings.\n";
    }

    uint32_t statusCounter = 0;
    while (!g_stop) {
        SDL_JoystickUpdate();

        if (monitorOnly) {
            printMonitorLine(joy);
            SDL_Delay(100);
            continue;
        }

        DSDeviceState state{};
        const float steering = normalizeWheel(axisValue(joy, cfg.wheelAxis), cfg);
        const float gas = normalizePedal(axisValue(joy, cfg.gasAxis), cfg.gasInvert, cfg);
        const float brake = normalizePedal(axisValue(joy, cfg.brakeAxis), cfg.brakeInvert, cfg);
        const float clutch = cfg.clutchAxis >= 0
            ? normalizePedal(axisValue(joy, cfg.clutchAxis), cfg.clutchInvert, cfg)
            : 0.0f;

        // Wheel -> left-stick X; accelerator -> R2; brake -> L2.
        state.LX = toStick(steering);
        state.LY = 0;
        state.RX = 0;
        state.RY = 0;
        state.R2 = toTrigger(gas);
        state.L2 = toTrigger(brake);

        // DualSense has no dedicated handbrake axis. Clutch is therefore a digital handbrake button.
        addMappedButtons(state, joy, cfg.buttons);
        addDpad(state, joy, cfg.dpadHat);
        if (cfg.clutchHandbrakeButton != 0 && clutch >= cfg.clutchThreshold)
            state.Buttons |= cfg.clutchHandbrakeButton;

        // Also set the trigger button bits once the analog trigger is meaningfully pressed.
        if (state.L2 >= 8) state.Buttons |= DS_L2_BTN;
        if (state.R2 >= 8) state.Buttons |= DS_R2_BTN;

        if (!SetDualSenseDeviceState(deviceHandle, state)) {
            std::cerr << "\nFailed to send state to the virtual DualSense. Stopping.\n";
            break;
        }

        if ((statusCounter++ % 125) == 0) {
            std::cout << "\rsteer=" << std::fixed << std::setprecision(2) << steering
                      << " gas=" << gas << " brake=" << brake << " clutch=" << clutch
                      << " (R2=" << static_cast<int>(state.R2)
                      << " L2=" << static_cast<int>(state.L2) << ")   " << std::flush;
        }
        SDL_Delay(8); // 125 Hz update loop
    }

    std::cout << "\nStopping bridge...\n";
    if (deviceCreated) {
        DSDeviceState neutral{};
        SetDualSenseDeviceState(deviceHandle, neutral);
        RemoveDualSenseDevice(deviceHandle);
    }
    if (serverStarted) CloseUSBServer(serverHandle);
    SDL_JoystickClose(joy);
    SDL_Quit();
    std::cout << "Stopped.\n";
    return 0;
}
