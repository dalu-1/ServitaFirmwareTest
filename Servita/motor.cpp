/**
 * @file motor.cpp
 * @brief Pump pins, functions, and variables.
 * @version 0.1
 * @date 2024-05-28
 */
#include <ArduinoJson.h>
#include <Preferences.h>
#include "inc/motor.h"
#include "inc/led.h"
#include "inc/pour.h"
#include "inc/pins.h"
#include "inc/expansion.h"

// Pump motors (H-bridge control - unchanged)
motor_t pump1 = {&PUMP1_HIGH_PIN, &PUMP1_LOW_PIN, &PUMP1_ENABLE_PIN, MOTOR_OFF, PUMP1, 0, 0, 0, 0, false};
motor_t pump2 = {&PUMP2_HIGH_PIN, &PUMP2_LOW_PIN, &PUMP2_ENABLE_PIN, MOTOR_OFF, PUMP2, 0, 0, 0, 0, false};

// Gantry motor (Stepper control - new)
motor_t gantry = {&GANTRY_STEP_PIN, &GANTRY_DIR_PIN, &GANTRY_ENABLE_PIN, MOTOR_OFF, GANTRY, 0, 0, 0, 0, true};

gantry_state_t gantry_state = GANTRY_NONE;
uint32_t last_motor_start_time = 0;

// Stepper motor variables
HardwareSerial &stepper_serial = Serial2;
TMC2209 stepper_driver;
int32_t gantry_descent_steps = 1600;  // Default: 1 revolution @ 1/8 microstepping
bool stallguard_triggered = false;
Preferences gantry_prefs;

void init_limit_switches() {
    pinMode(LIMIT_SWITCH_TOP, INPUT_PULLUP);
    attachInterrupt(LIMIT_SWITCH_TOP, disable_motor_isr, FALLING);
    Serial.println("Top limit switch initialized.");
}

void init_stepper_driver() {
    // Initialize Serial2 for TMC2209 UART communication
    stepper_serial.begin(115200, SERIAL_8N1, GANTRY_UART_RX, GANTRY_UART_TX);

    stepper_driver.setup(stepper_serial);

    // Configure TMC2209
    stepper_driver.setRunCurrent(STEPPER_RUN_CURRENT);
    stepper_driver.setHoldCurrent(STEPPER_HOLD_CURRENT);
    stepper_driver.setMicrostepsPerStep(STEPPER_MICROSTEPS);
    stepper_driver.enableStealthChop();
    stepper_driver.setStallGuardThreshold(STALLGUARD_THRESHOLD);
    stepper_driver.enable();

    delay(100);  // Allow driver to stabilize

    Serial.println("TMC2209 stepper driver initialized.");
    Serial.printf("  Run Current: %d mA\n", STEPPER_RUN_CURRENT);
    Serial.printf("  Microstepping: 1/%d\n", STEPPER_MICROSTEPS);
    Serial.printf("  StallGuard Threshold: %d\n", STALLGUARD_THRESHOLD);
}

void init_motor(motor_t *motor) {
    if (motor->is_stepper) {
        // Stepper motor initialization
        pinMode(*(motor->high_pin), OUTPUT);   // STEP pin
        pinMode(*(motor->low_pin), OUTPUT);    // DIR pin
        pinMode(*(motor->enable_pin), OUTPUT); // ENABLE pin

        digitalWrite(*(motor->high_pin), LOW);
        digitalWrite(*(motor->low_pin), LOW);
        digitalWrite(*(motor->enable_pin), HIGH); // HIGH = disabled for most drivers

        motor->current_position = 0;
        motor->target_position = 0;
        motor->last_step_time = 0;
        motor->step_interval_us = 1000000 / STEPPER_SPEED;

        Serial.println("Stepper gantry motor initialized.");
    } else {
        // H-bridge motor initialization (pumps)
        pinMode(*(motor->high_pin), OUTPUT);
        pinMode(*(motor->low_pin), OUTPUT);
        pinMode(*(motor->enable_pin), OUTPUT);

        digitalWrite(*(motor->high_pin), LOW);
        digitalWrite(*(motor->low_pin), LOW);
        digitalWrite(*(motor->enable_pin), LOW);

        Serial.printf("H-bridge motor %s initialized.\n", MOTOR_TYPE_TO_STRING(motor->type));
    }
}

void load_gantry_config() {
    gantry_prefs.begin("gantry", true);  // Read-only
    gantry_descent_steps = gantry_prefs.getInt("descent_steps", 1600);
    gantry_prefs.end();
    Serial.printf("Loaded gantry descent steps: %d\n", gantry_descent_steps);
}

void save_gantry_config(int32_t steps) {
    gantry_prefs.begin("gantry", false);  // Read-write
    gantry_prefs.putInt("descent_steps", steps);
    gantry_prefs.end();
    gantry_descent_steps = steps;
    Serial.printf("Saved gantry descent steps: %d\n", steps);
}

void manual_gantry_control(motor_state_t state) {
    if (state == MOTOR_ON) {
        Serial.println("Invalid manual gantry control state requested");
        return;
    }

    switch (gantry_state) {
        case GANTRY_HOMING:
            Serial.println("Homing canceled for manual movement.");
            break;
        case GANTRY_POURING:
            Serial.println("Cannot manually control gantry while pouring.");
            return;
        case GANTRY_MANUAL_UP:
            if (state == MOTOR_UP) {
                Serial.println("Manual move of gantry up already triggered");
                return;
            } else if (state == MOTOR_DOWN) {
                Serial.println("Manual move of gantry up canceled for manual down.");
                break;
            } else {
                Serial.println("Manual move of gantry up stopped by manual stop.");
                break;
            }
        case GANTRY_MANUAL_DOWN:
            if (state == MOTOR_DOWN) {
                Serial.println("Manual move of gantry down already triggered");
                return;
            } else if (state == MOTOR_UP) {
                Serial.println("Manual move of gantry down canceled for manual up.");
                break;
            } else {
                Serial.println("Manual move of gantry down stopped by manual stop.");
                break;
            }
        default:
            break;
    }

    switch (state) {
        case MOTOR_UP:
            Serial.println("Manual move of gantry up triggered.");
            gantry_state = GANTRY_MANUAL_UP;
            move_stepper_to(0);  // Move to home position
            break;
        case MOTOR_DOWN:
            Serial.println("Manual move of gantry down triggered.");
            gantry_state = GANTRY_MANUAL_DOWN;
            move_stepper_to(gantry_descent_steps);  // Move to descent position
            break;
        case MOTOR_OFF:
            Serial.println("Manual stop of gantry triggered.");
            gantry_state = GANTRY_NONE;
            set_motor_state(&gantry, MOTOR_OFF);
            break;
    }
}

void home_gantry() {
    switch (gantry_state) {
        case GANTRY_HOMING:
            Serial.println("Gantry already homing.");
            return;
        case GANTRY_POURING:
            Serial.println("Cannot home gantry while pouring.");
            return;
        case GANTRY_MANUAL_UP:
            Serial.println("Manual move of gantry up canceled for homing.");
            break;
        case GANTRY_MANUAL_DOWN:
            Serial.println("Manual move of gantry down canceled for homing.");
            break;
        default:
            break;
    }

    Serial.println("Starting gantry homing sequence...");
    gantry_state = GANTRY_HOMING;
    set_motor_state(&gantry, MOTOR_UP);
}

void init_motors() {
    // Initialize pump motors (H-bridge)
    init_motor(&pump1);
    if (expansion_type == DUO_BOARD) init_motor(&pump2);

    // Initialize stepper gantry
    init_motor(&gantry);
    init_stepper_driver();
    load_gantry_config();

    // Home the gantry on startup
    home_gantry();
}

bool set_motor_state(motor_t *motor, motor_state_t state) {
    if (motor->type == PUMP2 && expansion_type != DUO_BOARD) return false;
    if (motor->state == state) return false;

    if (motor->is_stepper) {
        // Stepper motor control
        switch (state) {
            case MOTOR_OFF:
                digitalWrite(*(motor->enable_pin), HIGH);  // Disable stepper
                motor->state = MOTOR_OFF;
                return true;
            case MOTOR_UP:
                if (digitalRead(LIMIT_SWITCH_TOP) == LOW) {
                    // Already at top
                    return false;
                }
                digitalWrite(*(motor->enable_pin), LOW);  // Enable stepper
                digitalWrite(*(motor->low_pin), HIGH);    // DIR = HIGH for up
                motor->step_interval_us = 1000000 / HOMING_SPEED;  // Slower for homing
                motor->state = MOTOR_UP;
                last_motor_start_time = millis();
                return true;
            case MOTOR_DOWN:
                digitalWrite(*(motor->enable_pin), LOW);  // Enable stepper
                digitalWrite(*(motor->low_pin), LOW);     // DIR = LOW for down
                motor->step_interval_us = 1000000 / STEPPER_SPEED;
                motor->state = MOTOR_DOWN;
                last_motor_start_time = millis();
                return true;
            case MOTOR_ON:
                return false;  // Invalid for stepper
        }
    } else {
        // H-bridge motor control (pumps)
        switch (state) {
            case MOTOR_OFF:
                digitalWrite(*(motor->high_pin), LOW);
                digitalWrite(*(motor->low_pin), LOW);
                digitalWrite(*(motor->enable_pin), HIGH);
                break;
            case MOTOR_ON:
                digitalWrite(*(motor->high_pin), HIGH);
                digitalWrite(*(motor->low_pin), LOW);
                digitalWrite(*(motor->enable_pin), HIGH);
                break;
            case MOTOR_UP:
            case MOTOR_DOWN:
                return false;  // Invalid for pumps
        }
        motor->state = state;
        return true;
    }

    return false;
}

void IRAM_ATTR disable_motor_isr() {
    set_motor_state(&gantry, MOTOR_OFF);
}

void move_stepper_to(int32_t position) {
    gantry.target_position = position;
    Serial.printf("Moving stepper to position: %d (current: %d)\n", position, gantry.current_position);

    if (position == gantry.current_position) {
        Serial.println("Already at target position.");
        return;
    }

    // Set direction
    if (position < gantry.current_position) {
        // Moving up (toward 0)
        set_motor_state(&gantry, MOTOR_UP);
    } else {
        // Moving down (away from 0)
        set_motor_state(&gantry, MOTOR_DOWN);
    }
}

void step_motor() {
    if (gantry.state == MOTOR_OFF) return;
    if (gantry.current_position == gantry.target_position) return;

    uint32_t now = micros();
    if (now - gantry.last_step_time < gantry.step_interval_us) return;

    // Generate step pulse
    digitalWrite(GANTRY_STEP_PIN, HIGH);
    delayMicroseconds(STEP_PULSE_WIDTH_US);
    digitalWrite(GANTRY_STEP_PIN, LOW);

    // Update position
    if (gantry.state == MOTOR_UP) {
        gantry.current_position--;
    } else if (gantry.state == MOTOR_DOWN) {
        gantry.current_position++;
    }

    gantry.last_step_time = now;
}

bool stepper_at_target() {
    return gantry.current_position == gantry.target_position;
}

bool check_stallguard() {
    stallguard_triggered = stepper_driver.getStallGuardResult() == 0;
    return stallguard_triggered;
}

void handle_motor_json(JsonObject payload) {
    const char *action = payload["action"];
    if (strcmp(action, "mCarUp") == 0) {
        manual_gantry_control(MOTOR_UP);
    } else if (strcmp(action, "mCarDown") == 0) {
        manual_gantry_control(MOTOR_DOWN);
    } else if (strcmp(action, "mCarStop") == 0) {
        manual_gantry_control(MOTOR_OFF);
    } else if (strcmp(action, "rPump1Start") == 0) {
        set_motor_state(&pump1, MOTOR_ON);
    } else if (strcmp(action, "rPump1Stop") == 0) {
        set_motor_state(&pump1, MOTOR_OFF);
    } else if (strcmp(action, "rPump2Start") == 0) {
        set_motor_state(&pump2, MOTOR_ON);
    } else if (strcmp(action, "rPump2Stop") == 0) {
        set_motor_state(&pump2, MOTOR_OFF);
    } else if (strcmp(action, "mCarHome") == 0) {
        home_gantry();
    }
}

void motor_loop() {
    // Step the stepper motor if it's moving
    if (gantry.state != MOTOR_OFF) {
        step_motor();
    }

    // Handle gantry state machine
    switch (gantry_state) {
        case GANTRY_HOMING:
            if (digitalRead(LIMIT_SWITCH_TOP) == LOW) {
                // Hit top limit switch - homing complete
                set_motor_state(&gantry, MOTOR_OFF);
                gantry.current_position = 0;
                gantry.target_position = 0;
                gantry_state = GANTRY_NONE;
                Serial.println("Gantry homing complete. Position reset to 0.");
            } else {
                // Continue moving up
                set_motor_state(&gantry, MOTOR_UP);
            }
            break;

        case GANTRY_MANUAL_UP:
            if (digitalRead(LIMIT_SWITCH_TOP) == LOW || stepper_at_target()) {
                set_motor_state(&gantry, MOTOR_OFF);
                if (digitalRead(LIMIT_SWITCH_TOP) == LOW) {
                    gantry.current_position = 0;
                    gantry.target_position = 0;
                }
                gantry_state = GANTRY_NONE;
                Serial.println("Manual move of gantry up complete.");
            }
            break;

        case GANTRY_MANUAL_DOWN:
            if (stepper_at_target()) {
                set_motor_state(&gantry, MOTOR_OFF);
                gantry_state = GANTRY_NONE;
                Serial.println("Manual move of gantry down complete.");
            } else if (check_stallguard()) {
                set_motor_state(&gantry, MOTOR_OFF);
                gantry_state = GANTRY_NONE;
                Serial.printf("StallGuard detected! Stopped at position: %d\n", gantry.current_position);
            }
            break;

        case GANTRY_POURING:
            // Handled by pour.cpp state machine
            // Check for stallGuard as safety backup
            if (gantry.state == MOTOR_DOWN && check_stallguard()) {
                Serial.printf("StallGuard detected during pour descent at position: %d\n", gantry.current_position);
                // Don't stop - pour.cpp will handle reaching bottom
            }
            break;

        default:
            break;
    }

    // Timeout protection
    if (gantry.state != MOTOR_OFF && (millis() - last_motor_start_time) > GANTRY_TIMEOUT) {
        set_motor_state(&gantry, MOTOR_OFF);
        set_board_color(RGB::LOCKOUT_COLOR);
        lockout = true;
        Serial.println("Gantry timeout! Lockout activated.");
        if (drink_pour.state != IDLE) abort_pour();
    }
}