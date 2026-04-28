#pragma once

/*
 * menu.h — ImGui-based configuration menu
 *
 * Toggle with INSERT key. When open, overlay accepts mouse input.
 * Organizes all config options into clean tabs.
 */

#include "config.h"
#include "overlay.h"

// ImGui headers (you need imgui in your project)
// Download from: https://github.com/ocornut/imgui
// Required files: imgui.h, imgui.cpp, imgui_draw.cpp, imgui_tables.cpp,
//                 imgui_widgets.cpp, imgui_impl_win32.cpp, imgui_impl_dx11.cpp

#include "imgui/imgui.h"

class Menu {
public:
    Menu();
    ~Menu();

    // Initialize ImGui with overlay DX11 context
    bool Init(Overlay& overlay);
    void Shutdown();

    // Render menu (call between overlay BeginFrame/EndFrame)
    void Render(Config& config, Overlay& overlay);

    // Toggle visibility
    void Toggle();
    bool IsVisible() const { return m_visible; }

private:
    bool m_visible;
    bool m_initialized;

    // Tab rendering
    void RenderAimbotTab(AimbotConfig& config);
    void RenderESPTab(ESPConfig& config);
    void RenderMiscTab(MiscConfig& config);

    // Helpers
    void HotkeyButton(const char* label, int& key);
    static const char* GetKeyName(int vk_code);
};
