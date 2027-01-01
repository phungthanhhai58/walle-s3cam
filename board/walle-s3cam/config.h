#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>
#include <driver/ledc.h>

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000
#define AUDIO_I2S_METHOD_SIMPLEX

// INMP441
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_1
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_2
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_42
// MAX98357A
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_39
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_40
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_41

#define BUILTIN_LED_GPIO        GPIO_NUM_48
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define TOUCH_BUTTON_GPIO       GPIO_NUM_NC
#define VOLUME_UP_BUTTON_GPIO   GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC

// Camera OV3660 (cùng chân với board bread-compact-wifi-s3cam)
#define CAMERA_PIN_D0 GPIO_NUM_11
#define CAMERA_PIN_D1 GPIO_NUM_9
#define CAMERA_PIN_D2 GPIO_NUM_8
#define CAMERA_PIN_D3 GPIO_NUM_10
#define CAMERA_PIN_D4 GPIO_NUM_12
#define CAMERA_PIN_D5 GPIO_NUM_18
#define CAMERA_PIN_D6 GPIO_NUM_17
#define CAMERA_PIN_D7 GPIO_NUM_16
#define CAMERA_PIN_XCLK GPIO_NUM_15
#define CAMERA_PIN_PCLK GPIO_NUM_13
#define CAMERA_PIN_VSYNC GPIO_NUM_6
#define CAMERA_PIN_HREF GPIO_NUM_7
#define CAMERA_PIN_SIOC GPIO_NUM_5
#define CAMERA_PIN_SIOD GPIO_NUM_4
#define CAMERA_PIN_PWDN GPIO_NUM_NC
#define CAMERA_PIN_RESET GPIO_NUM_NC
#define XCLK_FREQ_HZ 20000000

// LCD 1.54" ST7789 240x240
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC   // BLK nối 3V3, GPIO38 dành cho động cơ
#define DISPLAY_MOSI_PIN      GPIO_NUM_20
#define DISPLAY_CLK_PIN       GPIO_NUM_19
#define DISPLAY_DC_PIN        GPIO_NUM_47
#define DISPLAY_RST_PIN       GPIO_NUM_21
#define DISPLAY_CS_PIN        GPIO_NUM_45   // màn 7 chân: GPIO_NUM_NC

#define LCD_TYPE_ST7789_SERIAL
#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false
#define DISPLAY_INVERT_COLOR    true
#define DISPLAY_RGB_ORDER  LCD_RGB_ELEMENT_ORDER_RGB
#define DISPLAY_OFFSET_X  0
#define DISPLAY_OFFSET_Y  0
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false
#define DISPLAY_SPI_MODE 0                   // màn 7 chân: 3

// Mini L298N (MX1508) — 2 động cơ
#define MOTOR_LEFT_IN1   GPIO_NUM_14
#define MOTOR_LEFT_IN2   GPIO_NUM_3
#define MOTOR_RIGHT_IN1  GPIO_NUM_46
#define MOTOR_RIGHT_IN2  GPIO_NUM_38
#define MOTOR_LEFT_DIR   1     // quay ngược chiều mong muốn -> đổi thành -1
#define MOTOR_RIGHT_DIR  1
#define MOTOR_MAX_PERCENT 80   // giới hạn dòng động cơ trên nguồn 5V chung (PB0A 2 A)
// Soft start, to limit the inrush current on the 5 V supply shared with the ESP32
#define MOTOR_START_PERCENT 30  // duty applied first from standstill
#define MOTOR_RAMP_MS       200 // time from MOTOR_START_PERCENT to MOTOR_MAX_PERCENT
#define MOTOR_RAMP_TICK_MS  10
#define MOTOR_PWM_FREQ_HZ 15000
#define MOTOR_LEDC_TIMER  LEDC_TIMER_1        // TIMER_0 dành cho XCLK camera
#define MOTOR_LEDC_FIRST_CHANNEL LEDC_CHANNEL_2 // dùng kênh 2..5

#endif // _BOARD_CONFIG_H_
