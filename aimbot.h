#pragma once

/*
 * aimbot.h — Aimbot system with smooth/soft aim
 *
 * Features:
 *   - Configurable smoothing (linear + bezier curve)
 *   - FOV circle targeting (only aim at targets within FOV)
 *   - Bone selection (head/neck/chest/stomach)
 *   - Dead check (skip dead players)
 *   - Team check (skip teammates)
 *   - Visibility check (optional — only aim at visible targets)
 *   - Distance priority / closest to crosshair priority
 *   - Humanized jitter and acceleration
 *   - Trigger bot (auto-fire when on target)
 *   - Recoil compensation
 *   - Target lock (sticky aim)
 */

#include "structs.h"
#include "config.h"

class Aimbot {
public:
    Aimbot();
    ~Aimbot() = default;

    // Process frame — finds target, calculates aim correction
    void Update(const GameState& state, const AimbotConfig& config, int screen_w = 1920, int screen_h = 1080);

    // Apply aim correction (moves mouse)
    void ApplyAim();

    // Reset state (release target lock)
    void Reset();

    // Getters for rendering (FOV circle, target info)
    bool HasTarget() const { return m_has_target; }
    int  GetTargetIndex() const { return m_target_index; }
    Vec2 GetTargetScreen() const { return m_target_screen; }
    float GetCurrentFOV() const { return m_current_fov; }

private:
    // Target selection
    int FindBestTarget(const GameState& state, const AimbotConfig& config);
    Vec3 GetTargetBone(const PlayerData& player, uint32_t bone_id);

    // Aim calculation
    ViewAngles CalculateAimAngles(const GameState& state, const Vec3& target_pos);
    void SmoothAim(ViewAngles& angles, const ViewAngles& current, const AimbotConfig& config);

    // Mouse movement
    void MoveMouseRelative(float dx, float dy);
    void MoveMouseSmooth(float dx, float dy, float smoothing);

    // State
    bool       m_has_target;
    int        m_target_index;
    int        m_locked_target;     // For sticky aim
    Vec3       m_target_world;
    Vec2       m_target_screen;
    float      m_current_fov;
    float      m_aim_progress;      // For bezier smoothing (0-1)
    ViewAngles m_last_angles;
    DWORD      m_lock_time;         // When we acquired target
    int        m_screen_w;          // Current screen width
    int        m_screen_h;          // Current screen height
};
