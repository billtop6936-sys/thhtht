#pragma once

/*
 * math.h — Vector/Matrix math for 3D calculations
 *
 * W2S (world-to-screen), angle calculations, distance, FOV checks.
 * All the spatial math the aimbot and ESP need.
 */

#include <cmath>
#include <cstdint>

constexpr float PI = 3.14159265358979323846f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

struct Vec2 {
    float x, y;

    Vec2() : x(0), y(0) {}
    Vec2(float x, float y) : x(x), y(y) {}

    Vec2 operator+(const Vec2& o) const { return { x + o.x, y + o.y }; }
    Vec2 operator-(const Vec2& o) const { return { x - o.x, y - o.y }; }
    Vec2 operator*(float s) const { return { x * s, y * s }; }

    float Length() const { return sqrtf(x * x + y * y); }
    float Distance(const Vec2& o) const { return (*this - o).Length(); }
};

struct Vec3 {
    float x, y, z;

    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}

    Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }

    float Length() const { return sqrtf(x * x + y * y + z * z); }
    float Distance(const Vec3& o) const { return (*this - o).Length(); }

    Vec3 Normalized() const {
        float len = Length();
        if (len < 0.0001f) return {};
        return { x / len, y / len, z / len };
    }

    float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
};

struct Vec4 {
    float x, y, z, w;
};

// 4x4 matrix (row-major, matches R6S memory layout)
struct Matrix4x4 {
    float m[4][4];

    float* operator[](int row) { return m[row]; }
    const float* operator[](int row) const { return m[row]; }
};

// View angles (pitch, yaw)
struct ViewAngles {
    float pitch; // up/down
    float yaw;   // left/right

    ViewAngles() : pitch(0), yaw(0) {}
    ViewAngles(float p, float y) : pitch(p), yaw(y) {}

    ViewAngles operator-(const ViewAngles& o) const {
        return { pitch - o.pitch, yaw - o.yaw };
    }

    float FOV() const {
        return sqrtf(pitch * pitch + yaw * yaw);
    }
};

namespace math {

    // Calculate angles from source position to target position
    inline ViewAngles CalcAngle(const Vec3& src, const Vec3& dst)
    {
        Vec3 delta = dst - src;
        float hyp = sqrtf(delta.x * delta.x + delta.y * delta.y);

        ViewAngles angles;
        angles.pitch = -atan2f(delta.z, hyp) * RAD2DEG;
        angles.yaw   = atan2f(delta.y, delta.x) * RAD2DEG;
        return angles;
    }

    // Normalize angle to [-180, 180]
    inline float NormalizeAngle(float angle)
    {
        while (angle > 180.0f)  angle -= 360.0f;
        while (angle < -180.0f) angle += 360.0f;
        return angle;
    }

    // Normalize view angles
    inline ViewAngles NormalizeAngles(ViewAngles angles)
    {
        angles.pitch = NormalizeAngle(angles.pitch);
        angles.yaw   = NormalizeAngle(angles.yaw);
        return angles;
    }

    // World-to-screen projection
    inline bool WorldToScreen(const Vec3& world, Vec2& screen, const Matrix4x4& view_matrix, int screen_w, int screen_h)
    {
        float w = view_matrix[3][0] * world.x +
                  view_matrix[3][1] * world.y +
                  view_matrix[3][2] * world.z +
                  view_matrix[3][3];

        if (w < 0.001f) return false;

        float inv_w = 1.0f / w;

        float x = view_matrix[0][0] * world.x +
                  view_matrix[0][1] * world.y +
                  view_matrix[0][2] * world.z +
                  view_matrix[0][3];

        float y = view_matrix[1][0] * world.x +
                  view_matrix[1][1] * world.y +
                  view_matrix[1][2] * world.z +
                  view_matrix[1][3];

        x *= inv_w;
        y *= inv_w;

        screen.x = (screen_w * 0.5f) + (x * screen_w * 0.5f);
        screen.y = (screen_h * 0.5f) - (y * screen_h * 0.5f);

        return true;
    }

    // Smooth interpolation for aimbot (linear)
    inline ViewAngles SmoothAngles(const ViewAngles& current, const ViewAngles& target, float smoothing)
    {
        if (smoothing <= 1.0f) return target;

        ViewAngles delta = NormalizeAngles({ target.pitch - current.pitch, target.yaw - current.yaw });

        return {
            current.pitch + delta.pitch / smoothing,
            current.yaw   + delta.yaw   / smoothing
        };
    }

    // Bezier curve smoothing (more human-like movement)
    inline ViewAngles BezierSmooth(const ViewAngles& current, const ViewAngles& target, float t, float curve_strength)
    {
        // Quadratic bezier: P = (1-t)^2 * P0 + 2*(1-t)*t * P1 + t^2 * P2
        // P0 = current, P2 = target, P1 = control point
        ViewAngles delta = NormalizeAngles({ target.pitch - current.pitch, target.yaw - current.yaw });

        // Control point adds curve (simulates human muscle acceleration)
        float control_factor = curve_strength;
        ViewAngles control = {
            current.pitch + delta.pitch * control_factor,
            current.yaw   + delta.yaw   * control_factor
        };

        float inv_t = 1.0f - t;
        return {
            inv_t * inv_t * current.pitch + 2.0f * inv_t * t * control.pitch + t * t * target.pitch,
            inv_t * inv_t * current.yaw   + 2.0f * inv_t * t * control.yaw   + t * t * target.yaw
        };
    }

    // Random deviation to make aim look more human
    inline ViewAngles AddJitter(const ViewAngles& angles, float max_jitter)
    {
        float jitter_pitch = ((float)rand() / RAND_MAX - 0.5f) * 2.0f * max_jitter;
        float jitter_yaw   = ((float)rand() / RAND_MAX - 0.5f) * 2.0f * max_jitter;

        return {
            angles.pitch + jitter_pitch,
            angles.yaw   + jitter_yaw
        };
    }

    // Distance between two 3D points in meters (R6S uses meters)
    inline float Distance3D(const Vec3& a, const Vec3& b)
    {
        return a.Distance(b);
    }

} // namespace math
