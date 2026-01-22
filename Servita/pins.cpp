/**
* @file pins.c
* @brief Pin definitions based on board version.
* @version 0.1
* @date 2024-07-05
*/

#include "inc/pins.h"
#include "inc/version.h"

// Define default pin values (Compatible with v1.0 board)
uint8_t SDA_PIN = 21;
uint8_t SCL_PIN = 22;
uint8_t BUTTON1_PIN = 32;
uint8_t BUTTON2_PIN = 27;
uint8_t BOARD_LED_DATA_PIN = 2;
uint8_t ARRAY_LED_DATA_PIN = 4;
uint8_t PUMP1_HIGH_PIN = 17;
uint8_t PUMP1_LOW_PIN = 5;
uint8_t PUMP1_ENABLE_PIN = 16;
uint8_t PUMP2_HIGH_PIN = 15;
uint8_t PUMP2_LOW_PIN = 13;
uint8_t PUMP2_ENABLE_PIN = 12;
uint8_t GANTRY_STEP_PIN = 23;      // Stepper step pin (was GANTRY_UP_PIN)
uint8_t GANTRY_DIR_PIN = 19;       // Stepper direction pin (was GANTRY_DOWN_PIN)
uint8_t GANTRY_ENABLE_PIN = 18;    // Stepper enable pin
uint8_t GANTRY_UART_RX = 35;       // TMC2209 UART RX (was LIMIT_SWITCH_BOTTOM)
uint8_t GANTRY_UART_TX = 25;       // TMC2209 UART TX (new pin)
uint8_t LIMIT_SWITCH_TOP = 34;     // Top limit switch for homing

void set_pins_based_on_board_version() {
    String board_version = get_board_version();

    if (board_version == "v0.0") {
        SDA_PIN = 23;
        GANTRY_STEP_PIN = 21;  // Updated for stepper

        Serial.println("Using board v0.0 pin values.");
    } else if (board_version == "v1.0") {
        Serial.println("Using board v1.0 pin values.");
    } else {
        Serial.println("Unknown board version, using default pin values.");
    }
}