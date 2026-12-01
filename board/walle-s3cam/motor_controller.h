#ifndef WALLE_MOTOR_CONTROLLER_H
#define WALLE_MOTOR_CONTROLLER_H

#include <cstdlib>
#include <string>
#include <driver/ledc.h>
#include <esp_timer.h>
#include "mcp_server.h"
#include "config.h"

class MotorController {
public:
    MotorController() {
        ledc_timer_config_t timer = {};
        timer.speed_mode = LEDC_LOW_SPEED_MODE;
        timer.duty_resolution = LEDC_TIMER_10_BIT;
        timer.timer_num = MOTOR_LEDC_TIMER;
        timer.freq_hz = MOTOR_PWM_FREQ_HZ;
        timer.clk_cfg = LEDC_AUTO_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&timer));

        const gpio_num_t pins[4] = {MOTOR_LEFT_IN1, MOTOR_LEFT_IN2,
                                    MOTOR_RIGHT_IN1, MOTOR_RIGHT_IN2};
        for (int i = 0; i < 4; i++) {
            ledc_channel_config_t ch = {};
            ch.gpio_num = pins[i];
            ch.speed_mode = LEDC_LOW_SPEED_MODE;
            ch.channel = static_cast<ledc_channel_t>(MOTOR_LEDC_FIRST_CHANNEL + i);
            ch.timer_sel = MOTOR_LEDC_TIMER;
            ch.duty = 0;
            ch.hpoint = 0;
            ESP_ERROR_CHECK(ledc_channel_config(&ch));
        }

        esp_timer_create_args_t args = {};
        args.callback = [](void* arg) { static_cast<MotorController*>(arg)->Stop(); };
        args.arg = this;
        args.name = "motor_stop";
        ESP_ERROR_CHECK(esp_timer_create(&args, &stop_timer_));

        RegisterTools();
    }

    // left/right: -100..100 (%), tự dừng sau duration_ms
    void Drive(int left, int right, int duration_ms) {
        esp_timer_stop(stop_timer_);
        SetMotor(0, left);
        SetMotor(1, right);
        if (duration_ms > 0) {
            esp_timer_start_once(stop_timer_, (uint64_t)duration_ms * 1000);
        }
    }

    void Stop() { SetMotor(0, 0); SetMotor(1, 0); }

private:
    esp_timer_handle_t stop_timer_ = nullptr;

    void SetMotor(int index, int speed) {
        speed *= (index == 0) ? MOTOR_LEFT_DIR : MOTOR_RIGHT_DIR;
        int pct = std::abs(speed);
        if (pct > MOTOR_MAX_PERCENT) pct = MOTOR_MAX_PERCENT;
        uint32_t duty = (1023u * pct) / 100u;
        auto a = static_cast<ledc_channel_t>(MOTOR_LEDC_FIRST_CHANNEL + index * 2);
        auto b = static_cast<ledc_channel_t>(MOTOR_LEDC_FIRST_CHANNEL + index * 2 + 1);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, a, speed > 0 ? duty : 0);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, a);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, b, speed < 0 ? duty : 0);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, b);
    }

    void RegisterTools() {
        auto& mcp = McpServer::GetInstance();
        mcp.AddTool("self.robot.move",
            "Move the Wall-E robot on its two wheels. direction: forward, backward, "
            "left (spin left in place) or right (spin right in place). speed: percent. "
            "duration_ms: how long to move; the robot stops automatically afterwards.",
            PropertyList({
                Property("direction", kPropertyTypeString),
                Property("speed", kPropertyTypeInteger, 70, 30, 100),
                Property("duration_ms", kPropertyTypeInteger, 800, 100, 3000),
            }),
            [this](const PropertyList& p) -> ReturnValue {
                std::string dir = p["direction"].value<std::string>();
                int s = p["speed"].value<int>();
                int ms = p["duration_ms"].value<int>();
                if (dir == "forward")       Drive(s, s, ms);
                else if (dir == "backward") Drive(-s, -s, ms);
                else if (dir == "left")     Drive(-s, s, ms);
                else if (dir == "right")    Drive(s, -s, ms);
                else return std::string("Invalid direction. Use forward, backward, left or right.");
                return true;
            });

        mcp.AddTool("self.robot.stop", "Stop both wheels immediately.", PropertyList(),
            [this](const PropertyList&) -> ReturnValue { Stop(); return true; });
    }
};

#endif // WALLE_MOTOR_CONTROLLER_H
