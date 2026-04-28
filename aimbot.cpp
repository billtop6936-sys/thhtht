/*
 * aimbot.cpp — Full aimbot implementation
 *
 * The core loop:
 *   1. Check if aimbot key is held
 *   2. Find best target (closest to crosshair, within FOV, passes all checks)
 *   3. Calculate angle to target bone
 *   4. Apply smoothing (linear or bezier)
 *   5. Convert angle delta to mouse movement
 *   6. Move mouse incrementally
 *
 * Smoothing makes it look human:
 *   - High smoothing (15-25) = soft aim, subtle corrections
 *   - Medium smoothing (5-10) = visible but natural
 *   - Low smoothing (1-3) = snappy, looks like aimbot
 *   - Bezier curve adds acceleration/deceleration
 *   - Random jitter prevents perfect tracking
 */

#include "aimbot.h"
#include "math.h"
#include <Windows.h>
#include <cmath>
#include <cstdlib>

Aimbot::Aimbot()
    : m_has_target(false)
    , m_target_index(-1)
    , m_locked_target(-1)
    , m_target_world{}
    , m_target_screen{}
    , m_current_fov(0.0f)
    , m_aim_progress(0.0f)
    , m_last_angles{}
    , m_lock_time(0)
    , m_screen_w(1920)
    , m_screen_h(1080)
{
}

void Aimbot::Update(const GameState& state, const AimbotConfig& config, int screen_w, int screen_h)
{
    m_has_target = false;
    m_target_index = -1;
    m_screen_w = screen_w;
    m_screen_h = screen_h;

    if (!config.enabled) return;
    if (!state.in_game) return;

    // Check aim key
    if (config.aim_key != 0 && !(GetAsyncKeyState(config.aim_key) & 0x8000)) {
        // Key not held — reset lock
        if (!config.target_lock) {
            m_locked_target = -1;
            m_aim_progress = 0.0f;
        }
        return;
    }

    // Find best target
    int target = FindBestTarget(state, config);
    if (target < 0) {
        m_locked_target = -1;
        m_aim_progress = 0.0f;
        return;
    }

    m_target_index = target;
    m_has_target = true;

    const PlayerData& player = state.players[target];
    Vec3 target_bone = GetTargetBone(player, config.target_bone);
    m_target_world = target_bone;

    // Calculate screen position for rendering
    math::WorldToScreen(target_bone, m_target_screen, state.view_matrix, m_screen_w, m_screen_h);

    // Calculate aim angles
    ViewAngles target_angles = CalculateAimAngles(state, target_bone);
    ViewAngles current_angles = state.view_angles;

    // Apply recoil compensation (subtract current recoil from target)
    // This would read from weapon recoil component if implemented

    // Apply smoothing
    ViewAngles smoothed = target_angles;
    SmoothAim(smoothed, current_angles, config);

    // Calculate delta for mouse movement
    ViewAngles delta = math::NormalizeAngles({
        smoothed.pitch - current_angles.pitch,
        smoothed.yaw   - current_angles.yaw
    });

    // Add human jitter
    if (config.jitter > 0.0f) {
        delta = math::AddJitter(delta, config.jitter);
    }

    // Convert angle delta to pixel movement
    // Sensitivity formula: pixels = angle * (screen_height / game_fov) * sens_multiplier
    float sens_mult = 1.0f / config.sensitivity_scale;
    float dx = delta.yaw   * sens_mult;
    float dy = delta.pitch * sens_mult;

    // Store FOV distance for rendering
    m_current_fov = math::NormalizeAngles(target_angles - current_angles).FOV();
    m_last_angles = smoothed;

    // Move mouse
    if (config.smooth_type == 0) {
        // Linear smooth — single movement
        MoveMouseRelative(dx, dy);
    } else {
        // Bezier smooth — incremental movement
        MoveMouseSmooth(dx, dy, config.smoothing);
    }

    // Trigger bot
    if (config.trigger_bot && m_current_fov < config.trigger_fov) {
        // Check if we should fire
        if (config.trigger_delay > 0) {
            static DWORD trigger_start = 0;
            if (trigger_start == 0) trigger_start = GetTickCount();

            if (GetTickCount() - trigger_start >= config.trigger_delay) {
                // Simulate mouse click
                mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
                Sleep(10 + (rand() % 20)); // Random hold time
                mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
                trigger_start = 0;
            }
        } else {
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            Sleep(10);
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        }
    }
}

int Aimbot::FindBestTarget(const GameState& state, const AimbotConfig& config)
{
    // If we have a locked target, try to keep it
    if (config.target_lock && m_locked_target >= 0 && m_locked_target < state.player_count) {
        const PlayerData& locked = state.players[m_locked_target];
        if (locked.valid && locked.is_alive && !locked.is_local && locked.team_id != state.local_team) {
            return m_locked_target;
        }
        m_locked_target = -1;
    }

    int best_target = -1;
    float best_fov = config.fov; // Only consider targets within FOV

    for (int i = 0; i < state.player_count; i++) {
        const PlayerData& player = state.players[i];

        // Basic checks
        if (!player.valid)      continue;
        if (player.is_local)    continue;  // Don't aim at self

        // Team check
        if (config.team_check && player.team_id == state.local_team)
            continue;

        // Dead check
        if (config.dead_check && !player.is_alive)
            continue;

        // DBNO check (optional — skip downed players)
        if (config.skip_dbno && player.is_dbno)
            continue;

        // Visibility check (only aim at visible targets)
        if (config.visibility_check && !player.is_visible)
            continue;

        // Distance check
        if (config.max_distance > 0.0f && player.distance > config.max_distance)
            continue;

        // Get target bone position
        Vec3 bone_pos = GetTargetBone(player, config.target_bone);
        if (bone_pos.x == 0 && bone_pos.y == 0 && bone_pos.z == 0)
            continue;

        // Calculate FOV (angle from crosshair to target)
        ViewAngles target_angles = CalculateAimAngles(state, bone_pos);
        ViewAngles delta = math::NormalizeAngles({
            target_angles.pitch - state.view_angles.pitch,
            target_angles.yaw   - state.view_angles.yaw
        });
        float fov = delta.FOV();

        if (fov >= best_fov)
            continue;

        // This target is closer to crosshair
        best_fov = fov;
        best_target = i;
    }

    // Lock target
    if (best_target >= 0 && config.target_lock) {
        m_locked_target = best_target;
        m_lock_time = GetTickCount();
        m_aim_progress = 0.0f;
    }

    return best_target;
}

Vec3 Aimbot::GetTargetBone(const PlayerData& player, uint32_t bone_id)
{
    // Return the world position of the specified bone
    if (bone_id < 64) {
        Vec3 pos = player.bones[bone_id];
        // Validate — bone shouldn't be at origin
        if (pos.x != 0 || pos.y != 0 || pos.z != 0)
            return pos;
    }

    // Fallback to head
    if (player.head_pos.x != 0 || player.head_pos.y != 0 || player.head_pos.z != 0)
        return player.head_pos;

    // Last resort — entity position + height offset
    return { player.position.x, player.position.y, player.position.z + 1.6f };
}

ViewAngles Aimbot::CalculateAimAngles(const GameState& state, const Vec3& target_pos)
{
    return math::CalcAngle(state.camera_pos, target_pos);
}

void Aimbot::SmoothAim(ViewAngles& angles, const ViewAngles& current, const AimbotConfig& config)
{
    if (config.smoothing <= 1.0f) return; // No smoothing

    if (config.smooth_type == 0) {
        // Linear interpolation
        angles = math::SmoothAngles(current, angles, config.smoothing);
    }
    else {
        // Bezier curve smoothing
        m_aim_progress += (1.0f / config.smoothing) * 0.016f; // ~60fps
        if (m_aim_progress > 1.0f) m_aim_progress = 1.0f;

        angles = math::BezierSmooth(current, angles, m_aim_progress, config.curve_strength);
    }
}

void Aimbot::MoveMouseRelative(float dx, float dy)
{
    // Use SendInput for more reliable mouse movement
    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    input.mi.dx = static_cast<LONG>(dx);
    input.mi.dy = static_cast<LONG>(dy);

    SendInput(1, &input, sizeof(INPUT));
}

void Aimbot::MoveMouseSmooth(float dx, float dy, float smoothing)
{
    // Break movement into multiple small steps for smoother appearance
    int steps = static_cast<int>(smoothing);
    if (steps < 2) steps = 2;
    if (steps > 30) steps = 30;

    float step_dx = dx / static_cast<float>(steps);
    float step_dy = dy / static_cast<float>(steps);

    for (int i = 0; i < steps; i++) {
        // Add micro-jitter per step (sub-pixel randomization)
        float jx = step_dx + ((float)rand() / RAND_MAX - 0.5f) * 0.1f;
        float jy = step_dy + ((float)rand() / RAND_MAX - 0.5f) * 0.1f;

        MoveMouseRelative(jx, jy);

        // Micro-sleep between steps (1-2ms, simulates human hand movement)
        Sleep(1);
    }
}

void Aimbot::ApplyAim()
{
    // Called externally if deferred aim application is needed
    // Currently, aim is applied directly in Update()
}

void Aimbot::Reset()
{
    m_has_target = false;
    m_target_index = -1;
    m_locked_target = -1;
    m_aim_progress = 0.0f;
}
