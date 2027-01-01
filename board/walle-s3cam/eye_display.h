// SPI LCD display that shows animated robot eyes in place of the emoji.
#ifndef WALLE_EYE_DISPLAY_H_
#define WALLE_EYE_DISPLAY_H_

#include "display/lcd_display.h"
#include "eye_renderer.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>

class EyeDisplay : public SpiLcdDisplay {
public:
    EyeDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
               int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y, bool swap_xy);
    ~EyeDisplay();

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    void SetTheme(Theme* theme) override;
    // Closed-eye look at a lower frame rate, whatever the emotion
    void SetSleeping(bool sleeping) { sleeping_ = sleeping; }

private:
    void StartEyes();
    void FreeBuffers();
    void ForceBlackBackground();
    void RenderTask();

    EyeRenderer renderer_;  // used by the render task only
    lv_obj_t* eye_image_ = nullptr;
    uint16_t* buffers_[2] = {};
    lv_image_dsc_t frames_[2] = {};
    int frame_height_ = 0;
    TaskHandle_t task_ = nullptr;
    std::atomic<bool> eyes_running_{false};
    std::atomic<bool> sleeping_{false};
    std::atomic<EyeExpression> emotion_{EyeExpression::kIdle};  // kIdle means "neutral"
};

#endif  // WALLE_EYE_DISPLAY_H_
