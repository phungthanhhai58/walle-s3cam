#include "eye_renderer.h"

#include <cmath>
#include <cstring>

// The firmware is built with -Os; the pixel loop needs speed.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// -Os keeps small helpers out of line even with the pragma, so force the per-pixel ones in.
#if defined(__GNUC__)
#define EYE_INLINE inline __attribute__((always_inline))
#else
#define EYE_INLINE inline
#endif

namespace {

// ---- Look of the eyes: change colours and shapes here ----------------------------------

struct Rgb {
    float r, g, b;
};

// Eye colour from top to bottom, and the glow around it: normal, then "hot" (angry)
constexpr Rgb kTop = {176, 250, 255};
constexpr Rgb kBottom = {0, 132, 255};
constexpr Rgb kGlow = {0, 120, 255};
constexpr Rgb kHotTop = {255, 214, 120};
constexpr Rgb kHotBottom = {255, 70, 20};
constexpr Rgb kHotGlow = {255, 60, 10};
constexpr Rgb kPupil = {2, 26, 84};

struct Expression {
    float w, h, r, tl, ts, bl, bc, tc, g, asym, hot, nop;
    bool follows_gaze;  // false: the eyes rest at (look_x, look_y)
    float look_x, look_y;
};

// Same order as EyeExpression
constexpr Expression kExpressions[] = {
    //  w   h   r    tl     ts    bl   bc  tc    g   asym  hot nop  gaze   lx    ly
    {39, 47, 33, 0.00f, 0.00f, 0.00f, 0, 0, 1.00f, 0.00f, 0, 0, true, 0, 0},          // idle
    {42, 53, 37, 0.00f, 0.00f, 0.00f, 0, 0, 1.25f, 0.00f, 0, 0, false, 0, 0},         // listen
    {38, 43, 31, 0.20f, 0.00f, 0.00f, 0, 0, 0.90f, 0.09f, 0, 0, false, 0.6f, -0.9f},  // think
    {40, 46, 33, 0.00f, 0.00f, 0.07f, 7, 0, 1.10f, 0.00f, 0, 0, true, 0, 0},          // speak
    {45, 44, 42, 0.00f, 0.00f, 0.50f, 38, 0, 1.20f, 0.00f, 0, 1, false, 0, -0.1f},    // happy
    {39, 43, 30, 0.27f, 0.50f, 0.00f, 0, 0, 0.70f, 0.00f, 0, 0, false, 0, 0.7f},      // sad
    {42, 42, 28, 0.30f, -0.52f, 0.05f, 0, 0, 1.15f, 0.00f, 1, 0, false, 0, 0},        // angry
    {45, 57, 44, 0.00f, 0.00f, 0.00f, 0, 0, 1.30f, 0.00f, 0, 0, false, 0, 0},         // wow
    {41, 40, 36, 0.58f, 0.00f, 0.12f, -26, 24, 0.45f, 0.00f, 0, 1, false, 0, 0.5f},   // sleep
};
static_assert(sizeof(kExpressions) / sizeof(kExpressions[0]) ==
              static_cast<int>(EyeExpression::kCount));

// ---------------------------------------------------------------------------------------

constexpr float kPi = 3.14159265f;
// sin() arguments below are all multiples of 0.1 rad/s, so time can wrap here seamlessly
constexpr float kTimeWrap = 20.0f * kPi;
constexpr float kGlowRadius = 63.0f;  // no light at or beyond this distance from an eye
constexpr float kFadeRows = 16.0f;    // glow fade at the edges of a window shorter than the canvas

EYE_INLINE float Min(float a, float b) { return a < b ? a : b; }
EYE_INLINE float Max(float a, float b) { return a > b ? a : b; }
EYE_INLINE float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
EYE_INLINE float Mix(float a, float b, float t) { return a + (b - a) * t; }
EYE_INLINE Rgb Mix(const Rgb& a, const Rgb& b, float t) {
    return {Mix(a.r, b.r, t), Mix(a.g, b.g, t), Mix(a.b, b.b, t)};
}

// inv_k is 1 / k: the S3 FPU has no divide instruction
EYE_INLINE float SmoothMax(float a, float b, float k, float inv_k) {
    const float h = Max(k - fabsf(a - b), 0.0f) * inv_k;
    return Max(a, b) + h * h * k * 0.25f;
}

// Exponentials used per pixel, tabulated once
struct Tables {
    float glow[512];  // index = distance * 8
    float ring[120];  // index = distance from the ring line * 8
    Tables() {
        for (int i = 0; i < 120; i++) {
            const float off = i / 8.0f;
            ring[i] = expf(-(off * off) / 22.0f) * 0.35f;
        }
        for (int i = 0; i < 512; i++) {
            const float d = i / 8.0f;
            glow[i] = (0.5f * expf(-d / 4.5f) + 0.24f * expf(-d / 15.0f)) *
                   Clamp((62.0f - d) / 20.0f, 0.0f, 1.0f);
        }
    }
};

const Tables& GetTables() {
    static const Tables tables;
    return tables;
}

struct Eye {
    float side;  // -1 left, +1 right
    float cx, cy, w, h, r;
    float inv_w;
    float pupil_r;
    // Updated for every row
    float y;     // row relative to the centre
    float past;  // |y| - h
    Rgb color;   // body colour of this row
};

// Signed distance from column offset x of the current row to the eye, lids included
EYE_INLINE float Distance(const Eye& e, const EyePose& v, float x) {
    const float ax = fabsf(x) - e.w + e.r;
    const float ay = e.past + e.r;
    float d = (ax > 0.0f && ay > 0.0f) ? sqrtf(ax * ax + ay * ay) - e.r : Max(ax, ay) - e.r;
    const float u = x * e.inv_w;
    if (v.tl > 0.01f) {
        const float line = -e.h + 2.0f * e.h * v.tl + v.ts * (x * e.side) - v.tc * u * u - e.y;
        // The lid cannot change d when it is far enough below it
        if (d <= 12.0f || line > d - 12.0f) {
            const float s = 2.0f * v.tc * u * e.inv_w;
            d = SmoothMax(d, line / sqrtf(1.0f + v.ts * v.ts + s * s), 12.0f, 1.0f / 12.0f);
        }
    }
    if (v.bl > 0.01f) {
        const float line = e.y - (e.h - 2.0f * e.h * v.bl + v.bc * u * u);
        if (d <= 12.0f || line > d - 12.0f) {
            const float s = 2.0f * v.bc * u * e.inv_w;
            d = SmoothMax(d, line / sqrtf(1.0f + s * s), 12.0f, 1.0f / 12.0f);
        }
    }
    return d;
}

// Pupil, ring and highlights. (x, y) is relative to the eye centre moved by the gaze.
EYE_INLINE Rgb Iris(Rgb c, float x, float y, float pr, float strength, const float* ring) {
    const float py = y - 2.0f;
    const float p2 = x * x + py * py;
    const float ring_r = pr * 1.12f;
    const float inner = pr - 3.5f;
    float p = -1.0f;  // distance from the pupil centre, computed only when it matters

    float k = 0.0f;
    if (inner > 0.0f && p2 <= inner * inner) {
        k = 1.0f;
    } else if (p2 < (pr + 3.5f) * (pr + 3.5f)) {
        p = sqrtf(p2);
        k = Clamp((pr - p) * (1.0f / 7.0f) + 0.5f, 0.0f, 1.0f);
    }
    if (k > 0.0f) {
        c = Mix(c, kPupil, k * 0.86f * strength);
    }

    const float ring_lo = ring_r - 14.0f;
    const float ring_hi = ring_r + 14.0f;
    if (p2 < ring_hi * ring_hi && (ring_lo <= 0.0f || p2 > ring_lo * ring_lo)) {
        if (p < 0.0f) {
            p = sqrtf(p2);
        }
        const float off = fabsf(p - ring_r);
        if (off < 14.5f) {
            c = Mix(c, Rgb{255, 255, 255}, ring[static_cast<int>(off * 8.0f + 0.5f)] * strength);
        }
    }

    float spot = 0.0f;
    const float x1 = x + pr * 0.42f;
    const float y1 = y + pr * 0.5f;
    const float d1 = x1 * x1 + y1 * y1;
    if (d1 < 100.0f) {
        spot = Clamp(10.0f - sqrtf(d1), 0.0f, 1.0f);
    }
    const float x2 = x - pr * 0.45f;
    const float y2 = y - pr * 0.42f;
    const float d2 = x2 * x2 + y2 * y2;
    if (d2 < 25.0f) {
        spot = Max(spot, Clamp(5.0f - sqrtf(d2), 0.0f, 1.0f) * 0.8f);
    }
    if (spot > 0.0f) {
        c = Mix(c, Rgb{255, 255, 255}, spot * strength);
    }
    return c;
}

// Ordered dither thresholds
constexpr uint8_t kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

EYE_INLINE uint16_t Pack565(float r, float g, float b, float threshold) {
    int r5 = static_cast<int>(Min(r, 255.0f) * (31.0f / 255.0f) + threshold);
    int g6 = static_cast<int>(Min(g, 255.0f) * (63.0f / 255.0f) + threshold);
    int b5 = static_cast<int>(Min(b, 255.0f) * (31.0f / 255.0f) + threshold);
    r5 = r5 > 31 ? 31 : r5;
    g6 = g6 > 63 ? 63 : g6;
    b5 = b5 > 31 ? 31 : b5;
    return static_cast<uint16_t>((r5 << 11) | (g6 << 5) | b5);
}

}  // namespace

EyeRenderer::EyeRenderer(uint32_t seed) : rng_(seed != 0 ? seed : 1) {
    pose_ = Goal(expression_, 0, 0);
}

EyePose EyeRenderer::Goal(EyeExpression expression, float gaze_x, float gaze_y) {
    const Expression& s = kExpressions[static_cast<int>(expression)];
    EyePose p;
    p.w = s.w;
    p.h = s.h;
    p.r = s.r;
    p.tl = s.tl;
    p.ts = s.ts;
    p.bl = s.bl;
    p.bc = s.bc;
    p.tc = s.tc;
    p.g = s.g;
    p.asym = s.asym;
    p.hot = s.hot;
    p.nop = s.nop;
    p.x = s.follows_gaze ? gaze_x : s.look_x;
    p.y = s.follows_gaze ? gaze_y : s.look_y;
    return p;
}

void EyeRenderer::SetExpression(EyeExpression expression) {
    if (expression >= EyeExpression::kCount || expression == expression_) {
        return;
    }
    expression_ = expression;
    blink_time_ = 0;  // blink while changing shape
}

float EyeRenderer::Random() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ >> 8) * (1.0f / 16777216.0f);
}

void EyeRenderer::Step(float dt) {
    time_ += dt;
    blink_time_ = Min(blink_time_ + dt, 1.0f);
    if (time_ > next_blink_) {
        if (expression_ != EyeExpression::kSleep) {
            blink_time_ = 0;
        }
        next_blink_ = time_ + 2.2f + Random() * 3.0f;
        if (Random() < 0.2f) {
            next_blink_ = time_ + 0.3f;  // double blink
        }
    }
    if (time_ > next_gaze_) {
        gaze_x_ = Random() < 0.4f ? 0.0f : Random() * 2.0f - 1.0f;
        gaze_y_ = (Random() - 0.5f) * 0.8f;
        next_gaze_ = time_ + 0.9f + Random() * 1.8f;
    }
    if (time_ > kTimeWrap) {
        time_ -= kTimeWrap;
        next_blink_ -= kTimeWrap;
        next_gaze_ -= kTimeWrap;
    }

    const EyePose goal = Goal(expression_, gaze_x_, gaze_y_);
    const float k = 1.0f - expf(-dt * 13.0f);
    auto ease = [k](float& value, float target) { value += (target - value) * k; };
    ease(pose_.w, goal.w);
    ease(pose_.h, goal.h);
    ease(pose_.r, goal.r);
    ease(pose_.tl, goal.tl);
    ease(pose_.ts, goal.ts);
    ease(pose_.bl, goal.bl);
    ease(pose_.bc, goal.bc);
    ease(pose_.tc, goal.tc);
    ease(pose_.asym, goal.asym);
    ease(pose_.hot, goal.hot);
    ease(pose_.nop, goal.nop);
    const float pulse = expression_ == EyeExpression::kListen ? 5.0f : 1.8f;
    ease(pose_.g, goal.g * (1.0f + 0.1f * sinf(time_ * pulse)));

    // Springy gaze
    const float h = dt * 0.25f;
    for (int i = 0; i < 4; i++) {
        velocity_x_ += ((goal.x - pose_.x) * 260.0f - velocity_x_ * 23.0f) * h;
        pose_.x += velocity_x_ * h;
        velocity_y_ += ((goal.y - pose_.y) * 260.0f - velocity_y_ * 23.0f) * h;
        pose_.y += velocity_y_ * h;
    }

    const float blink = blink_time_ < 0.2f ? sinf(blink_time_ / 0.2f * kPi) : 0.0f;
    const float speed = Min(fabsf(velocity_x_) * 0.018f, 0.12f);
    const float talk = talking_ ? fabsf(sinf(time_ * 8.3f) * sinf(time_ * 3.1f)) : 0.0f;
    pose_.sy = (1.0f - 0.94f * blink) * (1.0f + talk * 0.07f - speed * 0.6f);
    pose_.sx = 1.0f + 0.12f * blink + speed - talk * 0.03f;
    pose_.by = -talk * 5.0f + sinf(time_ * 1.6f) * 1.2f;
}

void EyeRenderer::RenderPose(const EyePose& v, uint16_t* rgb565, int w, int h) {
    if (rgb565 == nullptr || w <= 0 || w > kMaxWidth || h <= 0) {
        return;
    }
    const Tables& tables = GetTables();
    const float* glow = tables.glow;
    const int origin_x = (kCanvasSize - w) / 2;
    const int origin_y = (kCanvasSize - h) / 2;

    Eye eyes[2];
    for (int i = 0; i < 2; i++) {
        Eye& e = eyes[i];
        e.side = i == 0 ? -1.0f : 1.0f;
        const float q = 1.0f + e.side * (v.x * 0.07f + v.asym * 0.6f);
        e.w = v.w * q * v.sx;
        e.h = Max(v.h * q * v.sy, 3.0f);
        e.r = Min(v.r * q, Min(e.w, e.h));
        e.cx = 120.0f + e.side * 55.0f + v.x * 15.0f;
        e.cy = 120.0f + v.y * 15.0f + v.by;
        e.inv_w = 1.0f / e.w;
        e.pupil_r = Min(e.w, e.h) * 0.53f;
    }

    const Rgb top = Mix(kTop, kHotTop, v.hot);
    const Rgb bottom = Mix(kBottom, kHotBottom, v.hot);
    const Rgb halo = Mix(kGlow, kHotGlow, v.hot);
    const float level = Mix(0.62f, 1.0f, Clamp(v.g, 0.0f, 1.0f));
    const float pupil_strength = 1.0f - v.nop;
    const float look_x = v.x * 9.0f;
    const float look_y = v.y * 11.0f;
    const float split = 120.0f + v.x * 15.0f;  // columns left of this belong to the left eye

    // Compose each row in fast memory; the frame buffer may be in external RAM
    uint16_t line[kMaxWidth];

    for (int row = 0; row < h; row++) {
        const int y = row + origin_y;
        std::memset(line, 0, w * sizeof(uint16_t));

        float left = static_cast<float>(kCanvasSize + kMaxWidth);
        float right = -static_cast<float>(kMaxWidth);
        for (Eye& e : eyes) {
            e.y = y - e.cy;
            e.past = fabsf(e.y) - e.h;
            if (e.past >= kGlowRadius) {
                continue;
            }
            left = Min(left, e.cx - e.w - kGlowRadius);
            right = Max(right, e.cx + e.w + kGlowRadius);
            const float t = Clamp((e.y + e.h) / (2.0f * e.h), 0.0f, 1.0f);
            e.color = Mix(top, bottom, t * t * (3.0f - 2.0f * t));
        }

        float fade = 1.0f;
        if (h < kCanvasSize) {
            const int edge = row < h - 1 - row ? row : h - 1 - row;
            fade = Min(edge / kFadeRows, 1.0f);
        }
        const float glow_gain = v.g * fade;

        float threshold[4];
        for (int i = 0; i < 4; i++) {
            threshold[i] = (kBayer[(y & 3) * 4 + i] + 0.5f) / 16.0f;
        }

        int first = static_cast<int>(left) - origin_x;
        int last = static_cast<int>(right) + 1 - origin_x;
        first = first < 0 ? 0 : first;
        last = last > w - 1 ? w - 1 : last;

        for (int col = first; col <= last; col++) {
            const int x = col + origin_x;
            const int side = x < split ? 0 : 1;
            const Eye& e = eyes[side];
            const float ex = x - e.cx;
            // The bounding box distance is a lower bound of the real one
            const float d = Max(fabsf(ex) - e.w, e.past) < kGlowRadius ? Distance(e, v, ex)
                                                                       : kGlowRadius;
            float r = 0.0f, g = 0.0f, b = 0.0f;
            if (d > -1.0f) {
                float q = d < kGlowRadius ? glow[static_cast<int>(Max(d, 0.0f) * 8.0f)] : 0.0f;
                const Eye& other = eyes[side ^ 1];
                const float ox = x - other.cx;
                if (Max(fabsf(ox) - other.w, other.past) < kGlowRadius) {
                    const float d2 = Distance(other, v, ox);
                    if (d2 < kGlowRadius) {
                        q += glow[static_cast<int>(Max(d2, 0.0f) * 8.0f)];
                    }
                }
                q *= glow_gain;
                if (q <= 0.0f && d >= 0.7f) {
                    continue;
                }
                r = halo.r * q;
                g = halo.g * q;
                b = halo.b * q;
            }
            if (d < 0.7f) {
                const float a = Clamp(0.7f - d, 0.0f, 1.0f);
                Rgb c = e.color;
                if (pupil_strength > 0.001f) {
                    c = Iris(c, ex - look_x, e.y - look_y, e.pupil_r, pupil_strength,
                             tables.ring);
                }
                r = Mix(r, c.r * level, a);
                g = Mix(g, c.g * level, a);
                b = Mix(b, c.b * level, a);
            }
            line[col] = Pack565(r, g, b, threshold[x & 3]);
        }
        std::memcpy(rgb565 + row * w, line, w * sizeof(uint16_t));
    }
}
