#ifndef WALLE_MOTOR_CONTROLLER_H
#define WALLE_MOTOR_CONTROLLER_H

#include <cstdlib>
#include <mutex>
#include <string>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_timer.h>
#include "mcp_server.h"
#include "config.h"

class MotorController {
public:
    // Drives the motor inputs low until LEDC takes the pins over. Call as early as possible at boot.
    static void HoldPinsLow() {
        gpio_config_t io = {};
        for (gpio_num_t pin : {MOTOR_LEFT_IN1, MOTOR_LEFT_IN2, MOTOR_RIGHT_IN1, MOTOR_RIGHT_IN2}) {
            gpio_set_level(pin, 0);  // latch the level before the output is enabled
            io.pin_bit_mask |= 1ULL << pin;
        }
        io.mode = GPIO_MODE_OUTPUT;
        ESP_ERROR_CHECK(gpio_config(&io));
    }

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
        args.callback = [](void* arg) { static_cast<MotorController*>(arg)->OnStopTimer(); };
        args.arg = this;
        args.name = "motor_stop";
        ESP_ERROR_CHECK(esp_timer_create(&args, &stop_timer_));

        args.callback = [](void* arg) { static_cast<MotorController*>(arg)->OnRampTimer(); };
        args.name = "motor_ramp";
        args.skip_unhandled_events = true;  // never catch up on late steps in a burst
        ESP_ERROR_CHECK(esp_timer_create(&args, &ramp_timer_));

        RegisterTools();
    }

    // left/right: -100..100 (%), tự dừng sau duration_ms
    void Drive(int left, int right, int duration_ms) {
        std::lock_guard<std::mutex> lock(mutex_);
        esp_timer_stop(stop_timer_);
        target_[0] = Target(left * MOTOR_LEFT_DIR);
        target_[1] = Target(right * MOTOR_RIGHT_DIR);
        stop_at_us_ = 0;
        if (duration_ms > 0) {
            stop_at_us_ = esp_timer_get_time() + (int64_t)duration_ms * 1000;
            esp_timer_start_once(stop_timer_, (uint64_t)duration_ms * 1000);
        }
        // A running ramp picks the new targets up on its next tick
        if (!esp_timer_is_active(ramp_timer_) && !StepLocked()) {
            ESP_ERROR_CHECK(esp_timer_start_periodic(ramp_timer_, MOTOR_RAMP_TICK_MS * 1000));
        }
    }

    // Cuts both motors at once, without ramping down
    void Stop() {
        std::lock_guard<std::mutex> lock(mutex_);
        StopLocked();
    }

private:
    // Ramp positions are in tenths of a percent, so that a tick can add 2.5%
    static constexpr int kStart = MOTOR_START_PERCENT * 10;
    static constexpr int kStep = (MOTOR_MAX_PERCENT - MOTOR_START_PERCENT) * 10 *
                                 MOTOR_RAMP_TICK_MS / MOTOR_RAMP_MS;
    static_assert(kStep > 0);

    // Drive() and Stop() run in another task than the two esp_timer callbacks. This mutex covers
    // the state below together with the LEDC writes, so a callback that was already waiting when
    // Stop() ran sees zero targets and cannot energise a motor again. It is a mutex and not a
    // portMUX because LEDC calls are not allowed inside a critical section.
    std::mutex mutex_;
    esp_timer_handle_t stop_timer_ = nullptr;
    esp_timer_handle_t ramp_timer_ = nullptr;
    int target_[2] = {};
    int current_[2] = {};
    int64_t stop_at_us_ = 0;  // 0: no automatic stop

    static int Target(int speed) {
        if (speed > MOTOR_MAX_PERCENT) speed = MOTOR_MAX_PERCENT;
        if (speed < -MOTOR_MAX_PERCENT) speed = -MOTOR_MAX_PERCENT;
        return speed * 10;
    }

    // One ramp step of one wheel from current towards target
    static int Next(int current, int target) {
        if (target == 0) return 0;
        const int sign = target > 0 ? 1 : -1;
        const int goal = std::abs(target);
        if (current == 0) return sign * (goal < kStart ? goal : kStart);
        const int now = std::abs(current);
        if ((current > 0) != (target > 0)) {  // reversing: slow down to zero first
            return now - kStep < kStart ? 0 : (current > 0 ? now - kStep : kStep - now);
        }
        if (now < goal) return sign * (now + kStep < goal ? now + kStep : goal);
        return sign * (now - kStep > goal ? now - kStep : goal);
    }

    // Moves both wheels one step; returns true once they are at their targets
    bool StepLocked() {
        bool settled = true;
        for (int i = 0; i < 2; i++) {
            current_[i] = Next(current_[i], target_[i]);
            SetMotor(i, current_[i]);
            settled = settled && current_[i] == target_[i];
        }
        return settled;
    }

    void StopLocked() {
        esp_timer_stop(stop_timer_);
        esp_timer_stop(ramp_timer_);
        stop_at_us_ = 0;
        for (int i = 0; i < 2; i++) {
            target_[i] = current_[i] = 0;
            SetMotor(i, 0);
        }
    }

    void OnRampTimer() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (StepLocked()) {
            esp_timer_stop(ramp_timer_);
        }
    }

    void OnStopTimer() {
        std::lock_guard<std::mutex> lock(mutex_);
        // Ignore a callback that was already running when a newer Drive() moved the deadline
        if (stop_at_us_ != 0 && esp_timer_get_time() >= stop_at_us_) {
            StopLocked();
        }
    }

    // tenths: signed duty in tenths of a percent
    void SetMotor(int index, int tenths) {
        uint32_t duty = (1023u * std::abs(tenths)) / 1000u;
        auto a = static_cast<ledc_channel_t>(MOTOR_LEDC_FIRST_CHANNEL + index * 2);
        auto b = static_cast<ledc_channel_t>(MOTOR_LEDC_FIRST_CHANNEL + index * 2 + 1);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, a, tenths > 0 ? duty : 0);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, a);
        ledc_set_duty(LEDC_LOW_SPEED_MODE, b, tenths < 0 ? duty : 0);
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
