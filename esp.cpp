/*
 * esp.cpp — ESP rendering implementation
 *
 * Draws all wallhack visuals using the Renderer abstraction.
 * Each element is independently toggleable through ESPConfig.
 *
 * Color scheme:
 *   Enemy alive:     Red (#FF4444)
 *   Enemy visible:   Yellow (#FFFF00) — they can see you
 *   Enemy DBNO:      Orange (#FF8800) — downed
 *   Teammate:        Green (#44FF44)
 *   Dead:            Gray (#666666)
 */

#include "esp.h"
#include "renderer.h"
#include "math.h"
#include <cstdio>
#include <cstring>

// Color constants (ARGB format)
constexpr uint32_t COL_ENEMY        = 0xFFFF4444;
constexpr uint32_t COL_ENEMY_VIS    = 0xFFFFFF00;
constexpr uint32_t COL_ENEMY_DBNO   = 0xFFFF8800;
constexpr uint32_t COL_TEAM         = 0xFF44FF44;
constexpr uint32_t COL_DEAD         = 0xFF666666;
constexpr uint32_t COL_HEALTH_HIGH  = 0xFF44FF44;  // Green
constexpr uint32_t COL_HEALTH_MED   = 0xFFFFFF00;  // Yellow
constexpr uint32_t COL_HEALTH_LOW   = 0xFFFF4444;  // Red
constexpr uint32_t COL_SNAPLINE     = 0x88FFFFFF;   // Semi-transparent white
constexpr uint32_t COL_SKELETON     = 0xFFFFFFFF;   // White
constexpr uint32_t COL_HEAD         = 0xFFFF00FF;   // Magenta

ESP::ESP()
{
}

void ESP::Render(const GameState& state, const ESPConfig& config, Renderer& renderer, int screen_w, int screen_h)
{
    if (!config.enabled) return;
    if (!state.in_game) return;

    for (int i = 0; i < state.player_count; i++) {
        const PlayerData& player = state.players[i];

        if (!player.valid)    continue;
        if (player.is_local)  continue;

        // Team check
        if (config.team_check && player.team_id == state.local_team)
            continue;

        // Dead check
        if (config.dead_check && !player.is_alive)
            continue;

        // Distance check
        if (config.max_distance > 0.0f && player.distance > config.max_distance)
            continue;

        // World to screen for base position
        Vec2 screen_feet, screen_head;
        bool feet_on = W2S(player.position, screen_feet, state.view_matrix, screen_w, screen_h);
        bool head_on = W2S(player.head_pos, screen_head, state.view_matrix, screen_w, screen_h);

        if (!feet_on && !head_on) continue;

        // Cache screen positions on a mutable copy so drawing helpers can use them
        // (PlayerData is const from GameState, so we cast away const for the cache fields
        //  which are explicitly documented as "filled during ESP pass")
        auto& mutable_player = const_cast<PlayerData&>(player);
        mutable_player.screen_pos  = screen_feet;
        mutable_player.screen_head = screen_head;
        mutable_player.on_screen   = feet_on || head_on;

        // Draw elements based on config
        if (config.box && feet_on && head_on)
            DrawPlayerBox(player, config, renderer, screen_w, screen_h);

        if (config.health_bar && feet_on && head_on)
            DrawHealthBar(player, config, renderer);

        if (config.skeleton)
            DrawSkeleton(player, config, renderer, state.view_matrix, screen_w, screen_h);

        if (config.snapline && feet_on)
            DrawSnapline(player, config, renderer, screen_w, screen_h);

        if (config.head_marker && head_on)
            DrawHeadMarker(player, config, renderer, state.view_matrix, screen_w, screen_h);

        if (config.name && head_on)
            DrawPlayerInfo(player, config, renderer);

        if (config.distance && feet_on)
            DrawDistance(player, config, renderer);
    }
}

void ESP::DrawPlayerBox(const PlayerData& player, const ESPConfig& config, Renderer& renderer, int screen_w, int screen_h)
{
    Vec2 feet_scr, head_scr;
    if (!W2S(player.position, feet_scr, config.view_matrix_cache, screen_w, screen_h)) return;
    if (!W2S(player.head_pos, head_scr, config.view_matrix_cache, screen_w, screen_h)) return;

    // Box height from head to feet
    float box_height = feet_scr.y - head_scr.y;
    if (box_height < 5.0f) return;

    // Box width proportional to height (human proportions ~0.4)
    float box_width = box_height * 0.4f;

    float x = head_scr.x - box_width * 0.5f;
    float y = head_scr.y;

    uint32_t color = GetPlayerColor(player, config.local_team_cache, config);

    if (config.box_type == 0) {
        // Full box
        renderer.DrawRect(x, y, box_width, box_height, color, config.box_thickness);
    }
    else if (config.box_type == 1) {
        // Corner box (only draw corners)
        float corner_len = box_height * 0.2f;
        // Top-left
        renderer.DrawLine(x, y, x + corner_len, y, color, config.box_thickness);
        renderer.DrawLine(x, y, x, y + corner_len, color, config.box_thickness);
        // Top-right
        renderer.DrawLine(x + box_width, y, x + box_width - corner_len, y, color, config.box_thickness);
        renderer.DrawLine(x + box_width, y, x + box_width, y + corner_len, color, config.box_thickness);
        // Bottom-left
        renderer.DrawLine(x, y + box_height, x + corner_len, y + box_height, color, config.box_thickness);
        renderer.DrawLine(x, y + box_height, x, y + box_height - corner_len, color, config.box_thickness);
        // Bottom-right
        renderer.DrawLine(x + box_width, y + box_height, x + box_width - corner_len, y + box_height, color, config.box_thickness);
        renderer.DrawLine(x + box_width, y + box_height, x + box_width, y + box_height - corner_len, color, config.box_thickness);
    }

    // Outline (black border for visibility)
    if (config.box_outline) {
        renderer.DrawRect(x - 1, y - 1, box_width + 2, box_height + 2, 0xFF000000, 1.0f);
    }
}

void ESP::DrawHealthBar(const PlayerData& player, const ESPConfig& config, Renderer& renderer)
{
    Vec2 feet_scr, head_scr;
    // Use cached screen positions
    feet_scr = { player.screen_pos.x, player.screen_pos.y };
    head_scr = { player.screen_head.x, player.screen_head.y };

    float box_height = feet_scr.y - head_scr.y;
    if (box_height < 5.0f) return;
    float box_width = box_height * 0.4f;

    // Health bar on left side of box
    float bar_width = 3.0f;
    float bar_x = head_scr.x - box_width * 0.5f - bar_width - 3.0f;
    float bar_y = head_scr.y;

    float health_pct = (player.max_health > 0) ? (player.health / player.max_health) : 0.0f;
    if (health_pct > 1.0f) health_pct = 1.0f;
    if (health_pct < 0.0f) health_pct = 0.0f;

    float filled_height = box_height * health_pct;

    // Background (dark)
    renderer.DrawFilledRect(bar_x, bar_y, bar_width, box_height, 0x88000000);

    // Health color gradient
    uint32_t health_color;
    if (health_pct > 0.6f)      health_color = COL_HEALTH_HIGH;
    else if (health_pct > 0.3f) health_color = COL_HEALTH_MED;
    else                        health_color = COL_HEALTH_LOW;

    // Filled portion (from bottom up)
    renderer.DrawFilledRect(bar_x, bar_y + (box_height - filled_height), bar_width, filled_height, health_color);

    // HP text
    if (config.health_text) {
        char hp_text[16];
        snprintf(hp_text, sizeof(hp_text), "%d", static_cast<int>(player.health));
        renderer.DrawText(bar_x - 2, bar_y + box_height + 2, hp_text, 0xFFFFFFFF, 10.0f, true);
    }
}

void ESP::DrawSkeleton(const PlayerData& player, const ESPConfig& config, Renderer& renderer,
                       const Matrix4x4& view_matrix, int screen_w, int screen_h)
{
    uint32_t color = config.skeleton_color_override ? config.skeleton_color : GetPlayerColor(player, config.local_team_cache, config);

    for (int i = 0; i < SKELETON_CONNECTION_COUNT; i++) {
        Vec3 from_world = player.bones[SKELETON_CONNECTIONS[i].from];
        Vec3 to_world   = player.bones[SKELETON_CONNECTIONS[i].to];

        // Skip if either bone is at origin (invalid)
        if (from_world.x == 0 && from_world.y == 0 && from_world.z == 0) continue;
        if (to_world.x == 0 && to_world.y == 0 && to_world.z == 0) continue;

        Vec2 from_scr, to_scr;
        if (!W2S(from_world, from_scr, view_matrix, screen_w, screen_h)) continue;
        if (!W2S(to_world, to_scr, view_matrix, screen_w, screen_h)) continue;

        renderer.DrawLine(from_scr.x, from_scr.y, to_scr.x, to_scr.y, color, config.skeleton_thickness);
    }
}

void ESP::DrawSnapline(const PlayerData& player, const ESPConfig& config, Renderer& renderer,
                       int screen_w, int screen_h)
{
    Vec2 feet_scr;
    if (!W2S(player.position, feet_scr, config.view_matrix_cache, screen_w, screen_h)) return;

    float start_x, start_y;

    switch (config.snapline_pos) {
        case 0: // Bottom center
            start_x = screen_w * 0.5f;
            start_y = static_cast<float>(screen_h);
            break;
        case 1: // Top center
            start_x = screen_w * 0.5f;
            start_y = 0.0f;
            break;
        case 2: // Crosshair
            start_x = screen_w * 0.5f;
            start_y = screen_h * 0.5f;
            break;
        default:
            start_x = screen_w * 0.5f;
            start_y = static_cast<float>(screen_h);
            break;
    }

    uint32_t color = GetPlayerColor(player, config.local_team_cache, config);
    color = (color & 0x00FFFFFF) | 0x88000000; // Semi-transparent

    renderer.DrawLine(start_x, start_y, feet_scr.x, feet_scr.y, color, config.snapline_thickness);
}

void ESP::DrawHeadMarker(const PlayerData& player, const ESPConfig& config, Renderer& renderer,
                         const Matrix4x4& view_matrix, int screen_w, int screen_h)
{
    Vec2 head_scr;
    if (!W2S(player.head_pos, head_scr, view_matrix, screen_w, screen_h)) return;

    if (config.head_type == 0) {
        // Filled circle
        renderer.DrawFilledCircle(head_scr.x, head_scr.y, config.head_radius, COL_HEAD);
    }
    else {
        // Ring
        renderer.DrawCircle(head_scr.x, head_scr.y, config.head_radius, COL_HEAD, 1.5f);
    }
}

void ESP::DrawPlayerInfo(const PlayerData& player, const ESPConfig& config, Renderer& renderer)
{
    Vec2 head_scr = player.screen_head;
    float box_height = player.screen_pos.y - head_scr.y;
    float box_width = box_height * 0.4f;

    float text_y = head_scr.y - 14.0f; // Above box

    // Player name
    if (config.name && strlen(player.name) > 0) {
        renderer.DrawText(head_scr.x, text_y, player.name, 0xFFFFFFFF, 12.0f, true);
        text_y -= 14.0f;
    }

    // Operator name (would need a lookup table)
    // if (config.operator_name) { ... }
}

void ESP::DrawDistance(const PlayerData& player, const ESPConfig& config, Renderer& renderer)
{
    Vec2 feet_scr = player.screen_pos;

    char dist_text[32];
    snprintf(dist_text, sizeof(dist_text), "%.0fm", player.distance);

    renderer.DrawText(feet_scr.x, feet_scr.y + 4.0f, dist_text, 0xFFFFFFFF, 11.0f, true);
}

uint32_t ESP::GetPlayerColor(const PlayerData& player, uint32_t local_team, const ESPConfig& config)
{
    if (!player.is_alive) return COL_DEAD;
    if (player.is_dbno)   return COL_ENEMY_DBNO;

    bool is_enemy = (player.team_id != local_team);

    if (is_enemy) {
        if (config.visibility_color && player.is_visible)
            return COL_ENEMY_VIS; // Yellow — they can see you
        return COL_ENEMY;         // Red
    }

    return COL_TEAM; // Green teammate
}

bool ESP::W2S(const Vec3& world, Vec2& screen, const Matrix4x4& view_matrix, int screen_w, int screen_h)
{
    return math::WorldToScreen(world, screen, view_matrix, screen_w, screen_h);
}
