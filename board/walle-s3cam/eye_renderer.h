// Animated LED-style robot eyes, drawn into an RGB565 buffer.
// Portable C++17: no ESP-IDF or LVGL includes, so it also builds on a PC.
#ifndef WALLE_EYE_RENDERER_H_
#define WALLE_EYE_RENDERER_H_

#include <cstdint>

enum class EyeExpression : uint8_t {
    kIdle,
    kListen,
    kThink,
    kSpeak,
    kHappy,
    kSad,
    kAngry,
    kWow,
    kSleep,
    kCount
};

// Everything needed to draw one frame. Lengths are pixels on the 240x240 design canvas.
struct EyePose {
    // Shape, eased towards the expression table
    float w = 0;     // half width
    float h = 0;     // half height
    float r = 0;     // corner radius
    float tl = 0;    // top lid, fraction of the eye height
    float ts = 0;    // top lid slope
    float bl = 0;    // bottom lid, fraction of the eye height
    float bc = 0;    // bottom lid curve
    float tc = 0;    // top lid curve
    float g = 0;     // glow strength
    float asym = 0;  // size difference between the two eyes
    float hot = 0;   // 0 = blue, 1 = red/orange
    float nop = 0;   // 1 = no pupil
    // Motion
    float x = 0;     // gaze, -1..1
    float y = 0;
    float sx = 1;    // squash and stretch
    float sy = 1;
    float by = 0;    // vertical bob
};

class EyeRenderer {
public:
    static constexpr int kCanvasSize = 240;
    static constexpr int kMaxWidth = 320;

    explicit EyeRenderer(uint32_t seed = 1);

    // Resting pose of an expression when looking at (gaze_x, gaze_y).
    static EyePose Goal(EyeExpression expression, float gaze_x, float gaze_y);

    void SetExpression(EyeExpression expression);
    void SetTalking(bool talking) { talking_ = talking; }
    // Advance the animation by dt seconds.
    void Step(float dt);

    // Draw the current pose. The buffer is a w x h window in the middle of the canvas,
    // in native-endian RGB565.
    void Render(uint16_t* rgb565, int w, int h) const { RenderPose(pose_, rgb565, w, h); }
    static void RenderPose(const EyePose& pose, uint16_t* rgb565, int w, int h);

    const EyePose& pose() const { return pose_; }

private:
    float Random();  // [0, 1)

    EyeExpression expression_ = EyeExpression::kIdle;
    EyePose pose_;
    uint32_t rng_;
    bool talking_ = false;
    float time_ = 0;
    float blink_time_ = 1;
    float next_blink_ = 2;
    float next_gaze_ = 1;
    float gaze_x_ = 0;
    float gaze_y_ = 0;
    float velocity_x_ = 0;
    float velocity_y_ = 0;
};

#endif  // WALLE_EYE_RENDERER_H_
