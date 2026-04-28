#pragma once

/*
 * structs.h — Game data structures read from memory
 *
 * These mirror the in-memory layout of R6S entities.
 * Used by game.cpp to build a clean snapshot each frame.
 */

#include "math.h"
#include <cstdint>
#include <string>

// Maximum players in a match (5v5 + spectators)
constexpr int MAX_PLAYERS = 12;

// Bone connection pairs for skeleton ESP drawing
struct BonePair {
    uint32_t from;
    uint32_t to;
};

// Full skeleton connection map for ESP
constexpr BonePair SKELETON_CONNECTIONS[] = {
    // Spine
    { 2, 3 },   // pelvis -> stomach
    { 3, 4 },   // stomach -> chest
    { 4, 6 },   // chest -> neck
    { 6, 7 },   // neck -> head

    // Left arm
    { 4, 12 },  // chest -> l_shoulder
    { 12, 13 }, // l_shoulder -> l_elbow
    { 13, 14 }, // l_elbow -> l_hand

    // Right arm
    { 4, 31 },  // chest -> r_shoulder
    { 31, 32 }, // r_shoulder -> r_elbow
    { 32, 33 }, // r_elbow -> r_hand

    // Left leg
    { 2, 51 },  // pelvis -> l_knee
    { 51, 52 }, // l_knee -> l_foot

    // Right leg
    { 2, 56 },  // pelvis -> r_knee
    { 56, 57 }, // r_knee -> r_foot
};

constexpr int SKELETON_CONNECTION_COUNT = sizeof(SKELETON_CONNECTIONS) / sizeof(BonePair);


// Processed player data (built from raw memory reads each frame)
struct PlayerData {
    bool     valid;          // Successfully read from memory
    bool     is_local;       // Is this the local player
    bool     is_alive;       // Health > 0 and alive flag
    bool     is_dbno;        // Downed but not out
    bool     is_visible;     // Was rendered last frame

    uint32_t team_id;        // 0 = attack, 1 = defense
    uint32_t operator_id;    // R6S operator enum

    float    health;         // Current HP
    float    max_health;     // Max HP (usually 100-120)
    float    distance;       // Distance from local player (meters)

    Vec3     position;       // World position (feet)
    Vec3     velocity;       // Movement vector
    Vec3     head_pos;       // Head bone world position
    Vec3     bones[64];      // All bone world positions (index = bone ID)

    char     name[64];       // Player display name

    // Screen-space positions (filled during ESP pass)
    Vec2     screen_pos;     // Feet screen position
    Vec2     screen_head;    // Head screen position
    bool     on_screen;      // Is player on screen

    // Raw pointers for debugging
    uint64_t entity_ptr;
    uint64_t pawn_ptr;
};


// Complete game state snapshot
struct GameState {
    bool        in_game;         // Are we in a match
    uint32_t    local_team;      // Local player's team ID
    Vec3        camera_pos;      // Camera world position
    ViewAngles  view_angles;     // Current view angles
    Matrix4x4   view_matrix;     // View-projection matrix for W2S
    float       game_fov;        // Current game FOV

    PlayerData  players[MAX_PLAYERS];
    int         player_count;

    // Helpers
    int GetLocalPlayerIndex() const {
        for (int i = 0; i < player_count; i++) {
            if (players[i].is_local) return i;
        }
        return -1;
    }

    int GetEnemyCount() const {
        int count = 0;
        for (int i = 0; i < player_count; i++) {
            if (players[i].valid && !players[i].is_local && players[i].team_id != local_team && players[i].is_alive)
                count++;
        }
        return count;
    }
};
