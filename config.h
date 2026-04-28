#pragma once

/*
 * config.h — All configuration structures
 *
 * Centralized config for aimbot, ESP, misc features.
 * Loaded/saved to JSON for persistence between sessions.
 */

#include <cstdint>
#include "math.h"

// ─── Aimbot Configuration ───────────────────────────────────────
struct AimbotConfig {
    bool     enabled          = false;
    int      aim_key          = VK_RBUTTON;  // Right mouse button

    // Targeting
    float    fov              = 15.0f;       // FOV circle radius (degrees)
    uint32_t target_bone      = 7;           // Head by default
    bool     target_lock      = true;        // Stick to target once acquired
    float    max_distance     = 200.0f;      // Max targeting distance (meters), 0 = unlimited

    // Smoothing
    float    smoothing        = 12.0f;       // Higher = smoother = slower
    int      smooth_type      = 0;           // 0 = linear, 1 = bezier
    float    curve_strength   = 0.6f;        // Bezier curve control point (0.0-1.0)
    float    jitter           = 0.15f;       // Random deviation (degrees)
    float    sensitivity_scale= 1.0f;        // Mouse sensitivity multiplier

    // Checks
    bool     team_check       = true;
    bool     dead_check       = true;
    bool     skip_dbno        = false;       // Skip downed players
    bool     visibility_check = false;       // Only aim at visible enemies

    // Trigger bot
    bool     trigger_bot      = false;
    float    trigger_fov      = 2.0f;        // Auto-fire when within this FOV
    uint32_t trigger_delay    = 50;          // ms delay before firing

    // Recoil
    bool     recoil_comp      = false;
    float    recoil_x         = 1.0f;        // Horizontal compensation multiplier
    float    recoil_y         = 1.0f;        // Vertical compensation multiplier
};

// ─── ESP Configuration ──────────────────────────────────────────
struct ESPConfig {
    bool     enabled          = true;

    // Box
    bool     box              = true;
    int      box_type         = 1;           // 0 = full, 1 = corner
    float    box_thickness    = 1.5f;
    bool     box_outline      = true;

    // Health
    bool     health_bar       = true;
    bool     health_text      = false;

    // Skeleton
    bool     skeleton         = true;
    float    skeleton_thickness = 1.0f;
    bool     skeleton_color_override = false;
    uint32_t skeleton_color   = 0xFFFFFFFF;

    // Info
    bool     name             = true;
    bool     distance         = true;
    bool     operator_name    = false;

    // Head marker
    bool     head_marker      = true;
    int      head_type        = 1;           // 0 = filled, 1 = ring
    float    head_radius      = 4.0f;

    // Snaplines
    bool     snapline         = false;
    int      snapline_pos     = 0;           // 0 = bottom, 1 = top, 2 = crosshair
    float    snapline_thickness = 1.0f;

    // Checks
    bool     team_check       = true;
    bool     dead_check       = true;
    bool     visibility_color = true;        // Yellow when visible
    float    max_distance     = 0.0f;        // 0 = unlimited

    // Internal (set each frame, not saved)
    Matrix4x4 view_matrix_cache = {};
    uint32_t  local_team_cache  = 0;
};

// ─── Misc Configuration ─────────────────────────────────────────
struct MiscConfig {
    bool     crosshair        = true;
    int      crosshair_size   = 5;
    uint32_t crosshair_color  = 0xFF00FF00;
    float    crosshair_thickness = 1.0f;

    bool     fov_circle       = true;
    uint32_t fov_circle_color = 0x44FFFFFF;

    bool     watermark        = true;
    bool     fps_counter      = true;

    // Keybinds
    int      menu_key         = VK_INSERT;   // Toggle menu
    int      panic_key        = VK_END;      // Kill cheat
};

// ─── Master Config ──────────────────────────────────────────────
struct Config {
    AimbotConfig aimbot;
    ESPConfig    esp;
    MiscConfig   misc;

    // Save/Load (JSON)
    bool Save(const char* path);
    bool Load(const char* path);
};
