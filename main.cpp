/*
 * main.cpp — R6S External Cheat Entry Point
 *
 * Orchestrates the full cheat pipeline:
 *   1. Connect to kernel driver
 *   2. Attach to R6S process
 *   3. Create overlay on game window
 *   4. Initialize renderer + ImGui menu
 *   5. Main loop: read game state → aimbot → ESP → render
 *
 * Hotkeys:
 *   INSERT  — Toggle menu
 *   END     — Panic quit (kill everything cleanly)
 *
 * Usage: Run mapper.exe first to load the kernel driver, then run this.
 */

#include "driver_interface.h"
#include "game.h"
#include "aimbot.h"
#include "esp.h"
#include "overlay.h"
#include "renderer.h"
#include "menu.h"
#include "config.h"

#include <iostream>
#include <chrono>
#include <thread>

// Find the R6S game window
static HWND FindGameWindow()
{
    HWND hwnd = FindWindowW(nullptr, L"Rainbow Six");
    if (!hwnd) hwnd = FindWindowW(nullptr, L"Tom Clancy's Rainbow Six  Siege");
    if (!hwnd) hwnd = FindWindowW(nullptr, L"Tom Clancy's Rainbow Six  Siege - Vulkan");
    return hwnd;
}

int main()
{
    // Hide console (optional — comment out for debugging)
    // ShowWindow(GetConsoleWindow(), SW_HIDE);

    std::cout << R"(
  ╔══════════════════════════════════════════════╗
  ║     R6S External — Client v1.0               ║
  ║     INSERT = Menu  |  END = Quit              ║
  ╚══════════════════════════════════════════════╝
)" << std::endl;

    // ─── Load Config ────────────────────────────────────────────
    Config config;
    if (config.Load("config.json")) {
        std::cout << "[+] Config loaded from config.json" << std::endl;
    } else {
        std::cout << "[*] Using default config" << std::endl;
    }

    // ─── Connect to Driver ──────────────────────────────────────
    DriverInterface driver;
    std::cout << "[*] Connecting to kernel driver..." << std::endl;

    if (!driver.Connect()) {
        std::cerr << "[!] Failed to connect to driver. Did you run mapper.exe first?" << std::endl;
        std::cout << "[*] Press ENTER to exit..." << std::endl;
        std::cin.get();
        return 1;
    }

    // ─── Attach to Game ─────────────────────────────────────────
    Game game(driver);
    std::cout << "[*] Waiting for R6S..." << std::endl;

    while (!game.Attach()) {
        if (GetAsyncKeyState(config.misc.panic_key) & 0x8000) {
            std::cout << "[!] Panic key pressed. Exiting." << std::endl;
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    // ─── Find Game Window ───────────────────────────────────────
    HWND game_window = FindGameWindow();
    if (!game_window) {
        std::cerr << "[!] Could not find R6S window" << std::endl;
        return 1;
    }
    std::cout << "[+] Game window found" << std::endl;

    // ─── Create Overlay ─────────────────────────────────────────
    Overlay overlay;
    if (!overlay.Create(game_window)) {
        std::cerr << "[!] Failed to create overlay" << std::endl;
        return 1;
    }

    // ─── Initialize Renderer ────────────────────────────────────
    Renderer renderer;
    if (!renderer.Init(overlay.GetDevice(), overlay.GetContext(), overlay.GetWidth(), overlay.GetHeight())) {
        std::cerr << "[!] Failed to initialize renderer" << std::endl;
        return 1;
    }

    // ─── Initialize Menu ────────────────────────────────────────
    Menu menu;
    if (!menu.Init(overlay)) {
        std::cerr << "[!] Failed to initialize ImGui menu" << std::endl;
        return 1;
    }

    std::cout << "[+] All systems initialized. Happy hunting." << std::endl;
    std::cout << "[*] Press INSERT to open menu, END to quit." << std::endl;

    // ─── Feature Instances ──────────────────────────────────────
    Aimbot aimbot;
    ESP    esp;

    // FPS tracking
    auto last_frame_time = std::chrono::high_resolution_clock::now();
    float fps = 0.0f;
    int frame_count = 0;
    float fps_timer = 0.0f;

    // ─── Main Loop ──────────────────────────────────────────────
    bool running = true;
    while (running) {
        // Process Windows messages
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running = false;
        }

        // Panic key
        if (GetAsyncKeyState(config.misc.panic_key) & 0x8000) {
            std::cout << "[!] Panic quit" << std::endl;
            break;
        }

        // Check if game is still running
        if (!IsWindow(game_window)) {
            std::cout << "[!] Game window closed" << std::endl;
            break;
        }

        // Update overlay position to match game window
        overlay.UpdatePosition();

        // ─── Read Game State ─────────────
        game.Update();
        const GameState& state = game.GetState();

        // Update ESP cache values
        config.esp.view_matrix_cache = state.view_matrix;
        config.esp.local_team_cache  = state.local_team;

        // ─── Process Aimbot ──────────────
        if (state.in_game) {
            aimbot.Update(state, config.aimbot, overlay.GetWidth(), overlay.GetHeight());
        }

        // ─── Render Frame ────────────────
        if (overlay.BeginFrame()) {
            renderer.BeginDraw();

            // ESP
            if (state.in_game) {
                esp.Render(state, config.esp, renderer, overlay.GetWidth(), overlay.GetHeight());
            }

            // Custom crosshair
            if (config.misc.crosshair) {
                float cx = overlay.GetWidth()  * 0.5f;
                float cy = overlay.GetHeight() * 0.5f;
                renderer.DrawCrosshair(cx, cy,
                    static_cast<float>(config.misc.crosshair_size),
                    config.misc.crosshair_color,
                    config.misc.crosshair_thickness);
            }

            // FOV circle
            if (config.misc.fov_circle && config.aimbot.enabled) {
                float cx = overlay.GetWidth()  * 0.5f;
                float cy = overlay.GetHeight() * 0.5f;
                // Convert FOV degrees to screen pixels (approximate)
                float fov_radius = config.aimbot.fov * (overlay.GetHeight() / state.game_fov);
                renderer.DrawCircle(cx, cy, fov_radius, config.misc.fov_circle_color, 1.0f);
            }

            // Aimbot target indicator
            if (aimbot.HasTarget()) {
                Vec2 target_scr = aimbot.GetTargetScreen();
                renderer.DrawCircle(target_scr.x, target_scr.y, 6.0f, 0xFFFF0000, 2.0f);
            }

            // FPS counter
            if (config.misc.fps_counter) {
                char fps_text[32];
                snprintf(fps_text, sizeof(fps_text), "FPS: %.0f", fps);
                renderer.DrawText(10, 10, fps_text, 0xFF00FF00, 14.0f, false);
            }

            // Watermark
            if (config.misc.watermark) {
                renderer.DrawText(10, 28, "R6S External v1.0", 0x88FFFFFF, 12.0f, false);
            }

            renderer.EndDraw();

            // ImGui menu (renders on top of everything)
            menu.Render(config, overlay);

            overlay.EndFrame();
        }

        // ─── Frame Timing ────────────────
        auto now = std::chrono::high_resolution_clock::now();
        float delta = std::chrono::duration<float>(now - last_frame_time).count();
        last_frame_time = now;

        frame_count++;
        fps_timer += delta;
        if (fps_timer >= 1.0f) {
            fps = frame_count / fps_timer;
            frame_count = 0;
            fps_timer = 0.0f;
        }

        // Cap framerate to reduce CPU usage (target ~144fps)
        float target_frame_time = 1.0f / 144.0f;
        if (delta < target_frame_time) {
            auto sleep_ms = static_cast<int>((target_frame_time - delta) * 1000.0f);
            if (sleep_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        }
    }

    // ─── Cleanup ────────────────────────────────────────────────
    std::cout << "[*] Shutting down..." << std::endl;
    config.Save("config.json");
    menu.Shutdown();
    renderer.Shutdown();
    overlay.Destroy();
    driver.Disconnect();

    std::cout << "[+] Clean exit." << std::endl;
    return 0;
}
