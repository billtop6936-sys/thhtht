#pragma once

/*
 * esp.h — Extra Sensory Perception (wallhack visuals)
 *
 * Features:
 *   - 2D Bounding boxes
 *   - Health bars (side bar with color gradient)
 *   - Distance text
 *   - Player names
 *   - Skeleton (bone-to-bone lines)
 *   - Head circle / dot
 *   - Snaplines (from screen bottom to player)
 *   - Team-based coloring (enemy red, team green)
 *   - Visibility-based coloring (visible = yellow)
 *   - Dead check (skip dead, or draw grayed out)
 *   - Operator icons (optional)
 */

#include "structs.h"
#include "config.h"

// Forward declare renderer
class Renderer;

class ESP {
public:
    ESP();
    ~ESP() = default;

    // Render all ESP elements for the current frame
    void Render(const GameState& state, const ESPConfig& config, Renderer& renderer, int screen_w, int screen_h);

private:
    // Per-player ESP elements
    void DrawPlayerBox(const PlayerData& player, const ESPConfig& config, Renderer& renderer, int screen_w, int screen_h);
    void DrawHealthBar(const PlayerData& player, const ESPConfig& config, Renderer& renderer);
    void DrawSkeleton(const PlayerData& player, const ESPConfig& config, Renderer& renderer, const Matrix4x4& view_matrix, int screen_w, int screen_h);
    void DrawSnapline(const PlayerData& player, const ESPConfig& config, Renderer& renderer, int screen_w, int screen_h);
    void DrawHeadMarker(const PlayerData& player, const ESPConfig& config, Renderer& renderer, const Matrix4x4& view_matrix, int screen_w, int screen_h);
    void DrawPlayerInfo(const PlayerData& player, const ESPConfig& config, Renderer& renderer);
    void DrawDistance(const PlayerData& player, const ESPConfig& config, Renderer& renderer);

    // Color selection
    uint32_t GetPlayerColor(const PlayerData& player, uint32_t local_team, const ESPConfig& config);

    // World-to-screen with caching
    bool W2S(const Vec3& world, Vec2& screen, const Matrix4x4& view_matrix, int screen_w, int screen_h);
};
