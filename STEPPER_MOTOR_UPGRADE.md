# Stepper Motor Upgrade Documentation

## Overview
This firmware has been upgraded to use a **TMC2209 stepper motor driver** for the gantry/elevator instead of the original DC motor with H-bridge control. The peristaltic pump motors remain unchanged.

## Key Changes

### Hardware Requirements
- **TMC2209 stepper driver** (UART mode)
- **NEMA 17 or similar stepper motor** (200 steps/revolution recommended)
- **Single top limit switch** for homing
- **Bottom detection via current sensing** (TMC2209 stallGuard feature)

### Pin Assignments

| Function | GPIO Pin | Notes |
|----------|----------|-------|
| STEP | GPIO 23 (was GANTRY_UP_PIN) | Step pulse input |
| DIR | GPIO 19 (was GANTRY_DOWN_PIN) | Direction control (HIGH=up, LOW=down) |
| ENABLE | GPIO 18 (unchanged) | LOW=enabled, HIGH=disabled |
| UART RX | GPIO 35 (was LIMIT_SWITCH_BOTTOM) | ESP32 RX from TMC2209 |
| UART TX | GPIO 25 (new) | ESP32 TX to TMC2209 |
| LIMIT_SWITCH_TOP | GPIO 34 (unchanged) | Homing limit switch |

**Note:** Board version v0.0 uses GPIO 21 for STEP pin instead of GPIO 23.

### Software Architecture

#### Position Tracking
- **Home position** = 0 steps (top limit switch)
- **Current position** tracked in `gantry.current_position` (steps from home)
- **Descent position** configurable via NVRAM (default: 1600 steps)

#### Movement Control
- **Microstepping:** 1/8 (configurable via `STEPPER_MICROSTEPS`)
- **Speed:** 2000 steps/second (configurable via `STEPPER_SPEED`)
- **Homing speed:** 1000 steps/second (slower for safety)
- **Motor current:** 800mA RMS run, 400mA hold (configurable)

#### Hybrid Bottom Detection
1. **Primary:** Move fixed step count from home position
2. **Backup:** TMC2209 stallGuard detects physical obstruction
3. If stall detected before target, stop and report position
4. Ensures safety if cup/obstacle is in the way

#### Homing Sequence
1. Move stepper upward (toward top limit switch)
2. When limit switch triggers, stop immediately
3. Set position to 0 (home)
4. Ready for operation

## Configuration

### NVRAM Settings
Gantry descent step count is stored in NVRAM namespace `"gantry"`:
- **Key:** `"descent_steps"`
- **Type:** int32_t
- **Default:** 1600 steps (1 revolution @ 1/8 microstepping)

### Tunable Parameters (motor.h)

```cpp
#define STEPPER_SPEED 2000           // Steps/second during normal operation
#define STEPPER_ACCEL 4000           // Steps/second² (for future acceleration)
#define STEPPER_MICROSTEPS 8         // 1/8 microstepping
#define STEPPER_RUN_CURRENT 800      // mA RMS current during movement
#define STEPPER_HOLD_CURRENT 400     // mA holding current when stationary
#define STALLGUARD_THRESHOLD 10      // 0-255, lower = more sensitive
#define HOMING_SPEED 1000            // Steps/second during homing
#define STEP_PULSE_WIDTH_US 5        // Microseconds for step pulse width
```

### TMC2209 Configuration
Driver is configured via UART (Serial2) at 115200 baud:
- **StealthChop** enabled for quiet operation
- **StallGuard** enabled for collision detection
- **Microstepping** set to 1/8
- **Current control** via RMS settings

## Serial Commands

### New Commands

| Command | Parameters | Description |
|---------|-----------|-------------|
| `getGantrySteps` | (none) | Display configured descent steps and current position |
| `setGantrySteps` | `<steps>` | Set descent step count (1-9999) and save to NVRAM |
| `home` | (none) | Manually trigger homing sequence |
| `getStepperStatus` | (none) | Display detailed stepper status (position, state, etc.) |

### Existing Commands (unchanged)
- `drink1`, `drink2`, `drink3` - Trigger drink pour
- `up`, `down`, `stop` - Manual gantry control
- `cancel` - Abort current pour
- `printPourSizes` - Display configured pour times

### Example Usage

```
> getGantrySteps
Gantry descent steps: 1600
Current position: 0 steps from home

> setGantrySteps 2000
Saved gantry descent steps: 2000
Gantry descent steps set to: 2000

> home
Starting gantry homing sequence...
Gantry homing complete. Position reset to 0.

> getStepperStatus
Stepper Status:
  Current Position: 0
  Target Position: 0
  Motor State: MOTOR_OFF
  Gantry State: 0
  Descent Steps: 2000
  At Target: Yes
```

## Library Dependencies

Add these libraries to your Arduino IDE or PlatformIO:

```
TMC2209 by Peter Polidoro (https://github.com/janelia-arduino/TMC2209)
```

**Installation (Arduino IDE):**
1. Go to Sketch → Include Library → Manage Libraries
2. Search for "TMC2209"
3. Install "TMC2209" by Peter Polidoro

**Installation (PlatformIO):**
```ini
lib_deps =
    janelia-arduino/TMC2209@^3.2.0
```

## Calibration Guide

### Step 1: Physical Setup
1. Mount stepper motor and TMC2209 driver
2. Wire STEP, DIR, ENABLE, UART_RX, UART_TX pins
3. Connect top limit switch to GPIO 34
4. Ensure limit switch is normally HIGH (pulled up), goes LOW when triggered

### Step 2: Initial Testing
1. Flash firmware to ESP32
2. Open Serial Monitor (115200 baud)
3. Observe homing sequence on startup
4. Verify gantry moves up until limit switch triggers

### Step 3: Calibration
1. Manually position gantry at desired dispensing height
2. Use `getStepperStatus` to note current position
3. Use `setGantrySteps <position>` to save this height
4. Test with `drink1` command
5. Adjust if needed

### Step 4: StallGuard Tuning
If stallGuard is too sensitive (false triggers):
- **Increase** `STALLGUARD_THRESHOLD` (0-255)
- Recompile and test

If stallGuard doesn't detect obstructions:
- **Decrease** `STALLGUARD_THRESHOLD`
- Ensure motor current is appropriate (not too low)

### Step 5: Speed Tuning
If movement is too slow:
- **Increase** `STEPPER_SPEED` (steps/second)

If motor skips steps or stalls:
- **Decrease** `STEPPER_SPEED`
- **Increase** `STEPPER_RUN_CURRENT` (up to motor rated current)

## Safety Features

### Timeout Protection
- 15-second timeout still active (unchanged)
- If gantry doesn't reach target in 15s, lockout activated
- Red LED indicates lockout state

### StallGuard Protection
- Detects physical obstructions during descent
- Stops movement if cup or obstacle detected
- Reports position where stall occurred

### Limit Switch Protection
- Top limit switch interrupt immediately stops upward movement
- Position automatically reset to 0 when limit switch triggered

### Lockout State
- Prevents operation if timeout or error occurs
- Requires manual intervention to clear
- Can be cleared via web interface or by restarting ESP32

## Troubleshooting

### Motor doesn't move
- Check ENABLE pin (should be LOW to enable)
- Verify TMC2209 power supply
- Check UART communication (115200 baud, Serial2)
- Ensure motor current is set appropriately

### Motor moves wrong direction
- Swap motor phase wires (swap 1A↔1B or 2A↔2B)
- OR invert DIR logic in code (swap HIGH/LOW in set_motor_state)

### StallGuard always triggers
- Increase `STALLGUARD_THRESHOLD`
- Check motor current setting (may be too low)
- Verify motor wiring

### Position drifts over time
- Enable step loss detection (future feature)
- Home more frequently
- Check for mechanical binding
- Ensure motor current is sufficient

### Homing fails
- Verify limit switch wiring (normally HIGH, LOW when pressed)
- Check GPIO 34 configuration
- Ensure switch is positioned at top of travel

## Code Structure Changes

### Modified Files
- `motor.h` - Added stepper definitions and function prototypes
- `motor.cpp` - Complete rewrite for stepper control
- `pins.h` / `pins.cpp` - Updated pin definitions
- `pour.cpp` - Updated pour sequence for position-based control
- `serial_cmd.cpp` - Added stepper configuration commands

### New Functions
- `init_stepper_driver()` - Configure TMC2209 via UART
- `load_gantry_config()` - Load descent steps from NVRAM
- `save_gantry_config()` - Save descent steps to NVRAM
- `move_stepper_to()` - Move to absolute position
- `step_motor()` - Generate step pulses
- `stepper_at_target()` - Check if position reached
- `check_stallguard()` - Read TMC2209 stall status

### Unchanged Subsystems
- Peristaltic pump motors (still H-bridge control)
- LED control
- Button handling
- WiFi/WebSocket server
- SinricPro Alexa integration
- Pour timing logic

## Performance Characteristics

### Movement Speed
- **1600 steps @ 2000 steps/sec** = 0.8 seconds
- **3200 steps @ 2000 steps/sec** = 1.6 seconds
- Adjust `STEPPER_SPEED` to balance speed vs. reliability

### Position Accuracy
- **1/8 microstepping** on 200-step motor = **1600 steps/revolution**
- **Typical lead screw:** 8mm pitch = **0.005mm per step** (5 microns)
- More than sufficient for beverage dispensing

### Power Consumption
- **Run current:** 800mA @ 12-24V = 9.6-19.2W
- **Hold current:** 400mA @ 12-24V = 4.8-9.6W
- Holding current applied when stationary (saves power)

## Future Enhancements

### Possible Improvements
1. **Acceleration/deceleration** curves (currently constant speed)
2. **Step loss detection** via TMC2209 status registers
3. **Automatic backlash compensation**
4. **Multi-point position presets** (different heights for different cup sizes)
5. **Speed profiles** (fast move, slow approach)
6. **Current sensing calibration** routine

### Adding Acceleration
The `STEPPER_ACCEL` define is already present for future use. To implement:
1. Add velocity tracking to `motor_t` struct
2. Calculate step intervals dynamically based on velocity
3. Update `step_motor()` to adjust velocity each step
4. Ensure smooth starts and stops

---

## Contact & Support

For questions or issues with the stepper motor upgrade:
- Review this documentation
- Check serial output for diagnostic messages
- Adjust configuration parameters as needed
- Test incrementally (homing first, then manual control, then full pour)

**Last Updated:** 2026-01-22
**Firmware Version:** 2.7 (Stepper Motor Edition)
