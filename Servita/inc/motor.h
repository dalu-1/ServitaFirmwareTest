/**
 * @file pump.h
 * @brief Pump pins, functions, and variables.
 * @version 0.1
 * @date 2024-05-28
 */

#ifndef PUMP_H
#define PUMP_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <TMC2209.h>

#define GANTRY_TIMEOUT 15000
#define MOTOR_BACKOFF_TIME 200
#define LIMIT_SWITCH_DEBOUNCE 20

// Stepper motor configuration
#define STEPPER_SPEED 2000           // Steps per second
#define STEPPER_ACCEL 4000           // Steps per second^2
#define STEPPER_MICROSTEPS 8         // 1/8 microstepping
#define STEPPER_RUN_CURRENT 800      // mA RMS current
#define STEPPER_HOLD_CURRENT 400     // mA holding current
#define STALLGUARD_THRESHOLD 10      // StallGuard sensitivity (0-255, lower = more sensitive)
#define HOMING_SPEED 1000            // Slower speed for homing
#define STEP_PULSE_WIDTH_US 5        // Microseconds for step pulse

#define MOTOR_TYPE_TO_STRING(type) \
    (type == PUMP1) ? "PUMP1" : \
    (type == PUMP2) ? "PUMP2" : \
    (type == GANTRY) ? "GANTRY" : "UNKNOWN"

#define MOTOR_STATE_TO_STRING(state) \
    (state == MOTOR_OFF) ? "MOTOR_OFF" : \
    (state == MOTOR_ON) ? "MOTOR_ON" : \
    (state == MOTOR_UP) ? "MOTOR_UP" : \
    (state == MOTOR_DOWN) ? "MOTOR_DOWN" : "UNKNOWN"

enum motor_state_t {
    MOTOR_OFF,
    MOTOR_ON,
    MOTOR_UP,
    MOTOR_DOWN
};

enum motor_type_t {
    PUMP1,
    PUMP2,
    GANTRY,
};

enum gantry_state_t {
    GANTRY_NONE,
    GANTRY_HOMING,
    GANTRY_POURING,
    GANTRY_MANUAL_UP,
    GANTRY_MANUAL_DOWN
};

typedef struct {
    uint8_t *high_pin;  // High side for the pumps, step pin for stepper.
    uint8_t *low_pin;  // Low side for the pumps, dir pin for stepper.
    uint8_t *enable_pin;  // Enable pin for the pumps and gantry.
    motor_state_t state;  // State of the motor.
    motor_type_t type;  // Type of motor.

    // Stepper-specific fields (only used for GANTRY)
    int32_t current_position;     // Current position in steps (0 = home/top)
    int32_t target_position;      // Target position in steps
    uint32_t last_step_time;      // Last step timestamp (microseconds)
    uint32_t step_interval_us;    // Microseconds between steps
    bool is_stepper;              // True if this is a stepper motor
} motor_t;

extern motor_t pump1;
extern motor_t pump2;
extern motor_t gantry;
extern gantry_state_t gantry_state;

// Stepper motor variables
extern TMC2209 stepper_driver;
extern int32_t gantry_descent_steps;  // How far to descend from home
extern bool stallguard_triggered;


/**
 * @brief Initialize the limit switches.
*/
void init_limit_switches();

/**
 * @brief Initialize the pump pins and initial running state.
 * 
 * @param motor 
 * @return void
 */
void init_motor(motor_t *motor);

/**
 * @brief 
 * 
 * @param state 
 */
void manual_gantry_control(motor_state_t state);

/**
 * @brief 
 * 
 */
void home_gantry();

/**
 * @brief Initialize all motors.
*/
void init_motors();

/**
 * @brief Sets a motor state.
 * 
 * @param motor
 * @param state
 * @return bool True if the state was set, false if the state was invalid.
 */
bool set_motor_state(motor_t *motor, motor_state_t state);

/**
 * @brief Disable the motor interrupt service routine.
*/
void IRAM_ATTR disable_motor_isr();

/**
 * @brief Handle the motor JSON payload.
*/
void handle_motor_json(JsonObject payload);

/**
 * @brief Motor loop for the main loop.
*/
void motor_loop();

/**
 * @brief Initialize TMC2209 stepper driver via UART.
*/
void init_stepper_driver();

/**
 * @brief Move stepper to absolute position in steps.
 * @param position Target position (0 = home/top)
*/
void move_stepper_to(int32_t position);

/**
 * @brief Step the motor one step if it's time.
*/
void step_motor();

/**
 * @brief Check if stepper has reached target position.
 * @return true if at target position
*/
bool stepper_at_target();

/**
 * @brief Check TMC2209 stallGuard status.
 * @return true if stall detected
*/
bool check_stallguard();

/**
 * @brief Load gantry descent step count from NVRAM.
*/
void load_gantry_config();

/**
 * @brief Save gantry descent step count to NVRAM.
 * @param steps Number of steps to descend
*/
void save_gantry_config(int32_t steps);


#endif // PUMP_H