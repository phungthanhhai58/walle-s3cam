#include "eye_display.h"

#include "application.h"
#include "lvgl_theme.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <src/misc/cache/instance/lv_image_cache.h>

#include <cstring>

#define TAG "EyeDisplay"

namespace {

// Rows of the 240x240 canvas that the eyes and their glow need, centred on the screen
constexpr int kFrameHeight = 200;

constexpr int kFramePeriodMs = 50;        // 20 fps
constexpr int kSleepFramePeriodMs = 200;  // 5 fps
constexpr int64_t kStatsPeriodUs = 30 * 1000 * 1000;

// LVGL (priority 1) draws and flushes on core 1, so rendering runs on core 0 in parallel with it.
// Priority 1 is below every audio task (2 to 8) and Wi-Fi, which preempt it at any time, and the
// task sleeps after every frame so the idle task and its watchdog still run.
constexpr UBaseType_t kTaskPriority = 1;
constexpr BaseType_t kTaskCore = 0;
constexpr uint32_t kTaskStackSize = 6144;

struct EmotionMap {
    const char* name;
    EyeExpression expression;
};

// Anything not listed (neutral, cool, relaxed, confident, icon names used by alerts) is neutral
constexpr EmotionMap kEmotions[] = {
    {"happy", EyeExpression::kHappy},       {"laughing", EyeExpression::kHappy},
    {"funny", EyeExpression::kHappy},       {"loving", EyeExpression::kHappy},
    {"winking", EyeExpression::kHappy},     {"delicious", EyeExpression::kHappy},
    {"kissy", EyeExpression::kHappy},       {"silly", EyeExpression::kHappy},
    {"sad", EyeExpression::kSad},           {"crying", EyeExpression::kSad},
    {"embarrassed", EyeExpression::kSad},   {"angry", EyeExpression::kAngry},
    {"surprised", EyeExpression::kWow},     {"shocked", EyeExpression::kWow},
    {"thinking", EyeExpression::kThink},    {"confused", EyeExpression::kThink},
    {"sleepy", EyeExpression::kSleep},
};

}  // namespace

EyeDisplay::EyeDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                       int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y,
                       bool swap_xy)
    : SpiLcdDisplay(panel_io, panel, width, height, offset_x, offset_y, mirror_x, mirror_y,
                    swap_xy),
      renderer_(esp_random()) {}

EyeDisplay::~EyeDisplay() {
    {
        // The task never holds the lock while we do, so it is safe to delete here
        DisplayLockGuard lock(this);
        eyes_running_ = false;
        if (task_ != nullptr) {
            vTaskDelete(task_);
            task_ = nullptr;
        }
        if (eye_image_ != nullptr) {
            lv_obj_delete(eye_image_);
            eye_image_ = nullptr;
        }
        lv_image_cache_drop(&frames_[0]);
        lv_image_cache_drop(&frames_[1]);
    }
    FreeBuffers();
}

void EyeDisplay::SetupUI() {
    if (setup_ui_called_) {
        SpiLcdDisplay::SetupUI();  // logs the duplicate call
        return;
    }
    // The default theme is light; the eyes need black. Not saved to settings.
    auto dark = LvglThemeManager::GetInstance().GetTheme("dark");
    if (dark != nullptr) {
        current_theme_ = dark;
    }
    SpiLcdDisplay::SetupUI();
    ForceBlackBackground();
    StartEyes();
}

void EyeDisplay::StartEyes() {
    if (emoji_box_ == nullptr) {
        ESP_LOGE(TAG, "No emoji box, keeping emoji");
        return;
    }

    frame_height_ = height_ < kFrameHeight ? height_ : kFrameHeight;
    const size_t size = width_ * frame_height_ * sizeof(uint16_t);
    for (int i = 0; i < 2; i++) {
        buffers_[i] = static_cast<uint16_t*>(
            heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (buffers_[i] == nullptr) {
            ESP_LOGE(TAG, "Cannot allocate %u bytes for a frame, keeping emoji",
                     static_cast<unsigned>(size));
            FreeBuffers();
            return;
        }
        std::memset(buffers_[i], 0, size);

        frames_[i].header.magic = LV_IMAGE_HEADER_MAGIC;
        frames_[i].header.cf = LV_COLOR_FORMAT_RGB565;
        frames_[i].header.w = width_;
        frames_[i].header.h = frame_height_;
        frames_[i].header.stride = width_ * sizeof(uint16_t);
        frames_[i].data_size = size;
        frames_[i].data = reinterpret_cast<const uint8_t*>(buffers_[i]);
    }

    DisplayLockGuard lock(this);
    // The task starts by taking the lock, so it waits until the image below exists
    if (xTaskCreatePinnedToCore(
            [](void* arg) { static_cast<EyeDisplay*>(arg)->RenderTask(); }, "eyes",
            kTaskStackSize, this, kTaskPriority, &task_, kTaskCore) != pdPASS) {
        ESP_LOGE(TAG, "Cannot create the render task, keeping emoji");
        task_ = nullptr;
        FreeBuffers();
        return;
    }

    // Inside emoji_box_, so the camera preview hides and restores the eyes with it
    eye_image_ = lv_image_create(emoji_box_);
    lv_image_set_src(eye_image_, &frames_[0]);
    lv_obj_center(eye_image_);
    lv_obj_add_flag(emoji_label_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(emoji_image_, LV_OBJ_FLAG_HIDDEN);
    eyes_running_ = true;
}

void EyeDisplay::FreeBuffers() {
    for (auto& buffer : buffers_) {
        heap_caps_free(buffer);
        buffer = nullptr;
    }
}

bool EyeDisplay::SetEmotion(const char* emotion) {
    EyeExpression expression = EyeExpression::kIdle;
    if (emotion != nullptr) {
        for (const auto& entry : kEmotions) {
            if (std::strcmp(emotion, entry.name) == 0) {
                expression = entry.expression;
                break;
            }
        }
    }
    emotion_ = expression;  // kept even if the eyes are not running yet
    if (!eyes_running_) {
        return SpiLcdDisplay::SetEmotion(emotion);
    }
    return true;
}

void EyeDisplay::SetTheme(Theme* theme) {
    // Always dark, so the eyes never sit on a light screen
    auto dark = LvglThemeManager::GetInstance().GetTheme("dark");
    SpiLcdDisplay::SetTheme(dark != nullptr ? dark : theme);
    ForceBlackBackground();
}

// Downloaded skins may give the dark theme another colour or a picture, which would show the
// edges of the eye frame
void EyeDisplay::ForceBlackBackground() {
    DisplayLockGuard lock(this);
    if (container_ == nullptr) {
        return;
    }
    lv_obj_set_style_bg_image_src(container_, nullptr, 0);
    lv_obj_set_style_bg_color(container_, lv_color_black(), 0);
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
}

void EyeDisplay::RenderTask() {
    auto& app = Application::GetInstance();
    int back = 1;
    int64_t last_us = esp_timer_get_time();
    int64_t stats_since_us = last_us;
    int64_t render_us = 0;
    int frames = 0;

    while (true) {
        const int64_t start_us = esp_timer_get_time();
        const bool sleeping = sleeping_;
        const int period_ms = sleeping ? kSleepFramePeriodMs : kFramePeriodMs;
        float dt = static_cast<float>(start_us - last_us) * 1e-6f;
        last_us = start_us;
        const float max_dt = sleeping ? 0.2f : 0.1f;  // larger steps upset the gaze spring
        dt = dt > max_dt ? max_dt : dt;

        bool visible = false;
        {
            DisplayLockGuard lock(this);
            visible = lock && !lv_obj_has_flag(emoji_box_, LV_OBJ_FLAG_HIDDEN);
        }

        if (visible) {
            const DeviceState state = app.GetDeviceState();  // atomic read
            EyeExpression expression = emotion_;
            if (sleeping) {
                expression = EyeExpression::kSleep;
            } else if (expression == EyeExpression::kIdle) {
                if (state == kDeviceStateListening) {
                    expression = EyeExpression::kListen;
                } else if (state == kDeviceStateSpeaking) {
                    expression = EyeExpression::kSpeak;
                }
            }
            renderer_.SetExpression(expression);
            renderer_.SetTalking(state == kDeviceStateSpeaking);
            renderer_.Step(dt);

            const int64_t render_start_us = esp_timer_get_time();
            renderer_.Render(buffers_[back], width_, frame_height_);
            render_us += esp_timer_get_time() - render_start_us;
            frames++;

            DisplayLockGuard lock(this);
            if (lock) {
                lv_image_cache_drop(&frames_[back]);
                lv_image_set_src(eye_image_, &frames_[back]);
                back ^= 1;
            }
        }

        const int64_t now_us = esp_timer_get_time();
        if (now_us - stats_since_us >= kStatsPeriodUs) {
            if (frames > 0) {
                const int average_us = static_cast<int>(render_us / frames);
                ESP_LOGI(TAG, "Render %d.%d ms average over %d frames", average_us / 1000,
                         average_us % 1000 / 100, frames);
            }
            stats_since_us = now_us;
            render_us = 0;
            frames = 0;
        }

        const int elapsed_ms = static_cast<int>((now_us - start_us) / 1000);
        const TickType_t wait =
            elapsed_ms < period_ms ? pdMS_TO_TICKS(period_ms - elapsed_ms) : 0;
        vTaskDelay(wait > 0 ? wait : 1);
    }
}
