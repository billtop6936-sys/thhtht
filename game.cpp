/*
 * game.cpp — Game state reading implementation
 *
 * Reads all the juicy data from R6S memory each frame:
 *   - Camera position, view matrix, angles
 *   - All player entities (both teams)
 *   - Health, team, alive state
 *   - Full bone positions for skeleton ESP and aimbot targeting
 *   - Player names and operator IDs
 *
 * All reads go through the kernel driver (undetectable by BattlEye usermode hooks).
 */

#include "game.h"
#include <iostream>
#include <cstring>

Game::Game(DriverInterface& driver)
    : m_driver(driver)
    , m_pid(0)
    , m_base(0)
    , m_attached(false)
    , m_state{}
{
}

bool Game::Attach()
{
    // Find R6S process
    m_pid = m_driver.GetProcessId(L"RainbowSix.exe");
    if (!m_pid) {
        // Try Vulkan version
        m_pid = m_driver.GetProcessId(L"RainbowSix_Vulkan.exe");
    }

    if (!m_pid) {
        std::cerr << "[!] R6S not found. Is the game running?" << std::endl;
        m_attached = false;
        return false;
    }

    // Get module base
    m_base = m_driver.GetModuleBase(m_pid, L"RainbowSix.exe");
    if (!m_base) {
        m_base = m_driver.GetModuleBase(m_pid, L"RainbowSix_Vulkan.exe");
    }

    if (!m_base) {
        std::cerr << "[!] Failed to get R6S module base" << std::endl;
        m_attached = false;
        return false;
    }

    std::cout << "[+] Attached to R6S — PID: " << m_pid
              << " Base: 0x" << std::hex << m_base << std::dec << std::endl;

    m_attached = true;
    return true;
}

bool Game::IsAttached() const
{
    return m_attached;
}

bool Game::Update()
{
    if (!m_attached) return false;

    memset(&m_state, 0, sizeof(m_state));
    m_state.in_game = false;
    m_state.player_count = 0;

    // Read GameManager pointer
    uint64_t game_manager = ReadPtr(m_base + offsets::GAME_MANAGER);
    if (!game_manager) return false;

    m_state.in_game = true;

    // Read camera first (needed for distance calculations)
    if (!ReadCamera()) return false;

    // Read all players
    if (!ReadPlayers()) return false;

    return true;
}

bool Game::ReadCamera()
{
    // Read camera manager
    uint64_t camera_mgr = ReadPtr(m_base + offsets::CAMERA_MANAGER);
    if (!camera_mgr) return false;

    // View matrix (for world-to-screen)
    ReadMemory(
        camera_mgr + offsets::camera::VIEW_MATRIX,
        &m_state.view_matrix,
        sizeof(Matrix4x4)
    );

    // Camera position
    m_state.camera_pos = Read<Vec3>(camera_mgr + offsets::camera::CAMERA_POS);

    // View angles
    m_state.view_angles = Read<ViewAngles>(camera_mgr + offsets::camera::VIEW_ANGLES);

    // FOV
    m_state.game_fov = Read<float>(camera_mgr + offsets::camera::FOV);

    return true;
}

bool Game::ReadPlayers()
{
    // Read GameManager
    uint64_t game_manager = ReadPtr(m_base + offsets::GAME_MANAGER);
    if (!game_manager) return false;

    // Get local entity for team ID and self-identification
    uint64_t local_entity = ReadPtr(game_manager + offsets::game_manager::LOCAL_ENTITY);

    // Read entity count
    uint32_t entity_count = Read<uint32_t>(game_manager + offsets::game_manager::ENTITY_COUNT);
    if (entity_count == 0 || entity_count > MAX_PLAYERS) return false;

    // Read entity list pointer
    uint64_t entity_list = ReadPtr(game_manager + offsets::game_manager::ENTITY_LIST);
    if (!entity_list) return false;

    m_state.player_count = 0;

    for (uint32_t i = 0; i < entity_count && m_state.player_count < MAX_PLAYERS; i++) {
        // Read entity pointer from array
        uint64_t entity_ptr = ReadPtr(entity_list + i * sizeof(uint64_t));
        if (!entity_ptr) continue;

        PlayerData& player = m_state.players[m_state.player_count];
        memset(&player, 0, sizeof(PlayerData));
        player.entity_ptr = entity_ptr;

        // Check if this is local player
        player.is_local = (entity_ptr == local_entity);

        // Read pawn
        uint64_t pawn = ReadPtr(entity_ptr + offsets::entity::PAWN);
        if (!pawn) continue;
        player.pawn_ptr = pawn;

        // Team ID
        player.team_id = Read<uint32_t>(pawn + offsets::pawn::TEAM_ID);
        if (player.is_local) {
            m_state.local_team = player.team_id;
        }

        // Position
        player.position = Read<Vec3>(pawn + offsets::pawn::POSITION);
        player.velocity = Read<Vec3>(pawn + offsets::pawn::VELOCITY);

        // Alive state
        player.is_alive = Read<bool>(pawn + offsets::pawn::IS_ALIVE);

        // Health component
        uint64_t health_comp = ReadPtr(entity_ptr + offsets::entity::HEALTH_COMPONENT);
        if (health_comp) {
            player.health     = Read<float>(health_comp + offsets::health::CURRENT_HEALTH);
            player.max_health = Read<float>(health_comp + offsets::health::MAX_HEALTH);
            player.is_dbno    = Read<bool>(health_comp + offsets::health::IS_DBNO);

            // Override alive based on health
            if (player.health <= 0.0f) player.is_alive = false;
        }

        // Replication component (name, team verification)
        uint64_t replication = ReadPtr(entity_ptr + offsets::entity::REPLICATION);
        if (replication) {
            // Verify team from replication
            uint32_t rep_team = Read<uint32_t>(replication + offsets::replication::TEAM);
            if (rep_team != 0xFFFFFFFF) player.team_id = rep_team;

            // Player name
            ReadMemory(replication + offsets::replication::PLAYER_NAME, player.name, sizeof(player.name) - 1);
            player.name[63] = '\0';
        }

        // Operator ID
        player.operator_id = Read<uint32_t>(pawn + offsets::pawn::OPERATOR_ID);

        // Visibility
        uint64_t marker = ReadPtr(entity_ptr + offsets::entity::MARKER_COMPONENT);
        if (marker) {
            player.is_visible = Read<bool>(marker + offsets::visibility::IS_VISIBLE);
        }

        // Bones (skeleton)
        ReadPlayerBones(player);

        // Calculate distance from local camera
        player.distance = m_state.camera_pos.Distance(player.position);

        player.valid = true;
        m_state.player_count++;
    }

    return true;
}

bool Game::ReadPlayerBones(PlayerData& player)
{
    if (!player.pawn_ptr) return false;

    // Get skeleton component
    uint64_t skeleton = ReadPtr(player.pawn_ptr + offsets::pawn::SKELETON);
    if (!skeleton) return false;

    // Get bone array
    uint64_t bone_array = ReadPtr(skeleton + offsets::skeleton::BONE_ARRAY);
    if (!bone_array) return false;

    uint32_t bone_count = Read<uint32_t>(skeleton + offsets::skeleton::BONE_COUNT);
    if (bone_count == 0 || bone_count > 64) return false;

    // Read each bone's world position
    for (uint32_t b = 0; b < bone_count && b < 64; b++) {
        // Each bone transform is a 4x4 matrix (64 bytes)
        // Position is at offset 0x30 within the transform (last column xyz)
        uint64_t bone_addr = bone_array + b * offsets::BONE_TRANSFORM_SIZE + offsets::BONE_POSITION_OFFSET;
        player.bones[b] = Read<Vec3>(bone_addr);
    }

    // Cache head position for quick aimbot access
    player.head_pos = player.bones[offsets::skeleton::BONE_HEAD];

    return true;
}
