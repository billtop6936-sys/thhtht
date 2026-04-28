#pragma once

/*
 * game.h — Game state manager
 *
 * Reads all player data, camera info, and game state from R6S memory
 * through the kernel driver. Produces a clean GameState snapshot each frame.
 */

#include "driver_interface.h"
#include "structs.h"
#include "offsets.h"
#include <cstdint>

class Game {
public:
    Game(DriverInterface& driver);
    ~Game() = default;

    // Attach to R6S process (find PID + module base)
    bool Attach();
    bool IsAttached() const;

    // Read full game state (call once per frame)
    bool Update();

    // Get latest snapshot
    const GameState& GetState() const { return m_state; }

    // Direct accessors
    uint64_t GetPID() const { return m_pid; }
    uint64_t GetBase() const { return m_base; }

private:
    DriverInterface& m_driver;
    uint64_t         m_pid;
    uint64_t         m_base;        // RainbowSix.exe base
    bool             m_attached;
    GameState        m_state;

    // Internal readers
    bool ReadCamera();
    bool ReadPlayers();
    bool ReadPlayerBones(PlayerData& player);

    // Helpers
    template<typename T>
    T Read(uint64_t address) {
        return m_driver.Read<T>(m_pid, address);
    }

    bool ReadMemory(uint64_t address, void* buffer, size_t size) {
        return m_driver.ReadMemory(m_pid, address, buffer, size);
    }

    uint64_t ReadPtr(uint64_t address) {
        return Read<uint64_t>(address);
    }
};
