#pragma once

/*
 * offsets.h — Rainbow Six Siege memory offsets
 *
 * !! THESE OFFSETS MUST BE UPDATED EACH GAME PATCH !!
 *
 * Source them from:
 *   - ReClass.NET / Cheat Engine dissection
 *   - Community offset dumps (unknowncheats, github)
 *   - IDA/Ghidra reverse engineering of RainbowSix.exe
 *
 * Engine: AnvilNext 2.0 (Ubisoft proprietary)
 * Anti-cheat: BattlEye (kernel + usermode)
 *
 * Last verified: Y9S1 (placeholder — update per patch)
 *
 * Naming convention:
 *   GAME_MANAGER  = static pointer from module base
 *   ENTITY_*      = offset from entity base
 *   PLAYER_*      = offset from player component base
 *   CAMERA_*      = offset from camera base
 */

namespace offsets {

    // ─── Static Pointers (from RainbowSix.exe base) ────────────
    constexpr uint64_t GAME_MANAGER           = 0x7268E70;   // GameManager*
    constexpr uint64_t PROFILE_MANAGER        = 0x72B0D28;   // ProfileManager*
    constexpr uint64_t ROUND_MANAGER          = 0x7268EA0;   // RoundManager*
    constexpr uint64_t CAMERA_MANAGER         = 0x7268E80;   // FPSCamera*
    constexpr uint64_t GAME_RENDERER          = 0x7290C48;   // GameRenderer*
    constexpr uint64_t STATUS_MANAGER         = 0x72C89F0;   // NetworkStatusManager*

    // ─── GameManager ────────────────────────────────────────────
    namespace game_manager {
        constexpr uint64_t ENTITY_LIST        = 0xC8;        // Array<Entity*>
        constexpr uint64_t ENTITY_COUNT       = 0xD0;        // uint32_t
        constexpr uint64_t LOCAL_ENTITY       = 0x530;       // Entity* (your player)
    }

    // ─── Entity ─────────────────────────────────────────────────
    namespace entity {
        constexpr uint64_t PAWN               = 0x28;        // Pawn*
        constexpr uint64_t REPLICATION        = 0x88;        // ReplicationComponent*
        constexpr uint64_t HEALTH_COMPONENT   = 0xD8;        // HealthComponent*
        constexpr uint64_t NETWORK_COMPONENT  = 0x108;       // NetworkComponent*
        constexpr uint64_t MARKER_COMPONENT   = 0x160;       // MarkerComponent*
    }

    // ─── Pawn ───────────────────────────────────────────────────
    namespace pawn {
        constexpr uint64_t POSITION           = 0x160;       // Vec3
        constexpr uint64_t SKELETON           = 0x20;        // Skeleton*
        constexpr uint64_t TEAM_ID            = 0x1C8;       // uint32_t
        constexpr uint64_t OPERATOR_ID        = 0x1D0;       // uint32_t
        constexpr uint64_t IS_ALIVE           = 0x1D8;       // bool
        constexpr uint64_t VELOCITY           = 0x170;       // Vec3
    }

    // ─── Skeleton (Bone System) ─────────────────────────────────
    namespace skeleton {
        constexpr uint64_t BONE_ARRAY         = 0x68;        // BoneTransform*
        constexpr uint64_t BONE_COUNT         = 0x70;        // uint32_t

        // Key bone indices (AnvilNext 2.0 skeleton)
        constexpr uint32_t BONE_HEAD          = 7;
        constexpr uint32_t BONE_NECK          = 6;
        constexpr uint32_t BONE_CHEST         = 4;
        constexpr uint32_t BONE_STOMACH       = 3;
        constexpr uint32_t BONE_PELVIS        = 2;
        constexpr uint32_t BONE_L_SHOULDER    = 12;
        constexpr uint32_t BONE_R_SHOULDER    = 31;
        constexpr uint32_t BONE_L_ELBOW       = 13;
        constexpr uint32_t BONE_R_ELBOW       = 32;
        constexpr uint32_t BONE_L_HAND        = 14;
        constexpr uint32_t BONE_R_HAND        = 33;
        constexpr uint32_t BONE_L_KNEE        = 51;
        constexpr uint32_t BONE_R_KNEE        = 56;
        constexpr uint32_t BONE_L_FOOT        = 52;
        constexpr uint32_t BONE_R_FOOT        = 57;
    }

    // ─── Health Component ───────────────────────────────────────
    namespace health {
        constexpr uint64_t CURRENT_HEALTH     = 0x18;        // float (0-120)
        constexpr uint64_t MAX_HEALTH         = 0x1C;        // float
        constexpr uint64_t IS_ALIVE           = 0x20;        // bool
        constexpr uint64_t IS_DBNO            = 0x28;        // bool (downed but not out)
    }

    // ─── Replication Component ──────────────────────────────────
    namespace replication {
        constexpr uint64_t TEAM               = 0x128;       // uint32_t (0=attack, 1=defense)
        constexpr uint64_t ONLINE_ID          = 0x78;        // uint64_t
        constexpr uint64_t PLAYER_NAME        = 0x98;        // char[64]
    }

    // ─── Camera ─────────────────────────────────────────────────
    namespace camera {
        constexpr uint64_t VIEW_MATRIX        = 0x460;       // Matrix4x4 (view-projection)
        constexpr uint64_t CAMERA_POS         = 0x4F0;       // Vec3 (camera world position)
        constexpr uint64_t VIEW_ANGLES        = 0x500;       // ViewAngles (pitch, yaw)
        constexpr uint64_t FOV                = 0x510;       // float (field of view in degrees)
    }

    // ─── Weapon / Firing ────────────────────────────────────────
    namespace weapon {
        constexpr uint64_t WEAPON_COMPONENT   = 0x1E8;       // from pawn
        constexpr uint64_t CURRENT_WEAPON     = 0x208;       // Weapon*
        constexpr uint64_t WEAPON_INFO        = 0x10;        // WeaponInfo*
        constexpr uint64_t RECOIL_COMPONENT   = 0x68;        // RecoilComponent*
        constexpr uint64_t SPREAD             = 0x48;        // float
        constexpr uint64_t RECOIL_PITCH       = 0x70;        // float
        constexpr uint64_t RECOIL_YAW         = 0x74;        // float
    }

    // ─── Outline / Visibility ───────────────────────────────────
    namespace visibility {
        constexpr uint64_t IS_VISIBLE         = 0x2A0;       // bool (rendered last frame)
        constexpr uint64_t SPOTTED_MASK       = 0x2A4;       // uint32_t (who has LOS)
    }

    // ─── Bone Transform Structure ───────────────────────────────
    // Each bone is a 4x4 transform matrix (64 bytes)
    constexpr uint64_t BONE_TRANSFORM_SIZE    = 0x40;        // sizeof(BoneTransform)
    // Position is stored as the last column of the 4x4 matrix:
    // bone_base + bone_index * 0x40 + 0x30 = Vec3 position
    constexpr uint64_t BONE_POSITION_OFFSET   = 0x30;

} // namespace offsets
