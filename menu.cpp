/*
 * menu.cpp — Full ImGui menu implementation
 *
 * Clean tabbed interface with all cheat options.
 * Style inspired by popular paid cheats (dark theme, accent colors).
 */

#include "menu.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Bone name lookup for dropdown
static const char* g_bone_names[] = {
    "Pelvis", "Spine1", "Pelvis", "Stomach", "Chest", "Spine3",
    "Neck", "Head", "Head2", "Head3", "Head4", "Head5",
    "L Shoulder", "L Elbow", "L Hand"
};

Menu::Menu()
    : m_visible(false)
    , m_initialized(false)
{
}

Menu::~Menu()
{
    Shutdown();
}

bool Menu::Init(Overlay& overlay)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

    // Dark theme with accent colors
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding    = 6.0f;
    style.FrameRounding     = 4.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.WindowPadding     = ImVec2(12, 12);
    style.FramePadding      = ImVec2(8, 4);
    style.ItemSpacing       = ImVec2(8, 6);

    // Color scheme — dark with red accent
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]           = ImVec4(0.08f, 0.08f, 0.10f, 0.94f);
    colors[ImGuiCol_Border]             = ImVec4(0.20f, 0.20f, 0.25f, 0.50f);
    colors[ImGuiCol_FrameBg]            = ImVec4(0.14f, 0.14f, 0.17f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]     = ImVec4(0.22f, 0.22f, 0.27f, 1.00f);
    colors[ImGuiCol_FrameBgActive]      = ImVec4(0.30f, 0.30f, 0.35f, 1.00f);
    colors[ImGuiCol_TitleBg]            = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgActive]      = ImVec4(0.80f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_Tab]                = ImVec4(0.14f, 0.14f, 0.17f, 1.00f);
    colors[ImGuiCol_TabHovered]         = ImVec4(0.80f, 0.15f, 0.15f, 0.80f);
    colors[ImGuiCol_TabActive]          = ImVec4(0.80f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_CheckMark]          = ImVec4(0.90f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_SliderGrab]         = ImVec4(0.80f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]   = ImVec4(0.90f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_Button]             = ImVec4(0.80f, 0.15f, 0.15f, 0.65f);
    colors[ImGuiCol_ButtonHovered]      = ImVec4(0.80f, 0.15f, 0.15f, 0.85f);
    colors[ImGuiCol_ButtonActive]       = ImVec4(0.90f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_Header]             = ImVec4(0.80f, 0.15f, 0.15f, 0.40f);
    colors[ImGuiCol_HeaderHovered]      = ImVec4(0.80f, 0.15f, 0.15f, 0.60f);
    colors[ImGuiCol_HeaderActive]       = ImVec4(0.80f, 0.15f, 0.15f, 0.80f);

    // Init ImGui backends
    ImGui_ImplWin32_Init(overlay.GetOverlayWindow());
    ImGui_ImplDX11_Init(overlay.GetDevice(), overlay.GetContext());

    m_initialized = true;
    return true;
}

void Menu::Shutdown()
{
    if (m_initialized) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        m_initialized = false;
    }
}

void Menu::Toggle()
{
    m_visible = !m_visible;
}

void Menu::Render(Config& config, Overlay& overlay)
{
    if (!m_initialized) return;

    // Handle menu toggle key
    static bool key_held = false;
    if (GetAsyncKeyState(config.misc.menu_key) & 0x8000) {
        if (!key_held) {
            Toggle();
            overlay.SetClickThrough(!m_visible);
            key_held = true;
        }
    } else {
        key_held = false;
    }

    // Start ImGui frame
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (m_visible) {
        ImGui::SetNextWindowSize(ImVec2(520, 440), ImGuiCond_FirstUseEver);

        ImGui::Begin("R6S External v1.0 — [INSERT] to toggle", &m_visible,
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

        if (ImGui::BeginTabBar("MainTabs")) {
            if (ImGui::BeginTabItem("Aimbot")) {
                RenderAimbotTab(config.aimbot);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("ESP")) {
                RenderESPTab(config.esp);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Misc")) {
                RenderMiscTab(config.misc);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Config")) {
                ImGui::Text("Configuration");
                ImGui::Separator();

                if (ImGui::Button("Save Config", ImVec2(150, 30)))
                    config.Save("config.json");
                ImGui::SameLine();
                if (ImGui::Button("Load Config", ImVec2(150, 30)))
                    config.Load("config.json");
                ImGui::SameLine();
                if (ImGui::Button("Reset Default", ImVec2(150, 30)))
                    config = Config{}; // Reset to defaults

                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    // Render ImGui
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void Menu::RenderAimbotTab(AimbotConfig& config)
{
    ImGui::Checkbox("Enable Aimbot", &config.enabled);
    ImGui::Separator();

    if (!config.enabled) {
        ImGui::TextDisabled("Aimbot is disabled");
        return;
    }

    // ─── Targeting ──────────────────────
    if (ImGui::CollapsingHeader("Targeting", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("FOV", &config.fov, 1.0f, 90.0f, "%.1f deg");

        const char* bone_items[] = { "Head", "Neck", "Chest", "Stomach", "Pelvis" };
        int bone_sel = 0;
        switch (config.target_bone) {
            case 7:  bone_sel = 0; break; // Head
            case 6:  bone_sel = 1; break; // Neck
            case 4:  bone_sel = 2; break; // Chest
            case 3:  bone_sel = 3; break; // Stomach
            case 2:  bone_sel = 4; break; // Pelvis
        }
        if (ImGui::Combo("Target Bone", &bone_sel, bone_items, IM_ARRAYSIZE(bone_items))) {
            const uint32_t bone_ids[] = { 7, 6, 4, 3, 2 };
            config.target_bone = bone_ids[bone_sel];
        }

        ImGui::Checkbox("Target Lock (Sticky)", &config.target_lock);
        ImGui::SliderFloat("Max Distance", &config.max_distance, 0.0f, 500.0f, "%.0f m (0 = unlimited)");
    }

    // ─── Smoothing ──────────────────────
    if (ImGui::CollapsingHeader("Smoothing", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* smooth_types[] = { "Linear", "Bezier Curve" };
        ImGui::Combo("Smooth Type", &config.smooth_type, smooth_types, IM_ARRAYSIZE(smooth_types));

        ImGui::SliderFloat("Smoothing", &config.smoothing, 1.0f, 30.0f, "%.1f");
        ImGui::TextDisabled("1 = instant snap, 15+ = soft aim");

        if (config.smooth_type == 1) {
            ImGui::SliderFloat("Curve Strength", &config.curve_strength, 0.1f, 1.0f, "%.2f");
        }

        ImGui::SliderFloat("Jitter", &config.jitter, 0.0f, 1.0f, "%.2f deg");
        ImGui::SliderFloat("Sensitivity Scale", &config.sensitivity_scale, 0.1f, 5.0f, "%.2f");
    }

    // ─── Checks ─────────────────────────
    if (ImGui::CollapsingHeader("Checks", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Team Check", &config.team_check);
        ImGui::Checkbox("Dead Check", &config.dead_check);
        ImGui::Checkbox("Skip DBNO", &config.skip_dbno);
        ImGui::Checkbox("Visibility Check", &config.visibility_check);
        ImGui::TextDisabled("Only aim at visible enemies (requires game vis data)");
    }

    // ─── Trigger Bot ────────────────────
    if (ImGui::CollapsingHeader("Trigger Bot")) {
        ImGui::Checkbox("Enable Trigger Bot", &config.trigger_bot);
        if (config.trigger_bot) {
            ImGui::SliderFloat("Trigger FOV", &config.trigger_fov, 0.5f, 10.0f, "%.1f deg");
            int delay_int = static_cast<int>(config.trigger_delay);
            ImGui::SliderInt("Trigger Delay", &delay_int, 0, 200, "%d ms");
            config.trigger_delay = static_cast<uint32_t>(delay_int);
        }
    }

    // ─── Recoil ─────────────────────────
    if (ImGui::CollapsingHeader("Recoil Control")) {
        ImGui::Checkbox("Recoil Compensation", &config.recoil_comp);
        if (config.recoil_comp) {
            ImGui::SliderFloat("Horizontal", &config.recoil_x, 0.0f, 2.0f, "%.2f");
            ImGui::SliderFloat("Vertical",   &config.recoil_y, 0.0f, 2.0f, "%.2f");
        }
    }

    // ─── Keybind ────────────────────────
    HotkeyButton("Aim Key", config.aim_key);
}

void Menu::RenderESPTab(ESPConfig& config)
{
    ImGui::Checkbox("Enable ESP", &config.enabled);
    ImGui::Separator();

    if (!config.enabled) {
        ImGui::TextDisabled("ESP is disabled");
        return;
    }

    // ─── Box ESP ────────────────────────
    if (ImGui::CollapsingHeader("Box ESP", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enable Box", &config.box);
        if (config.box) {
            const char* box_types[] = { "Full Box", "Corner Box" };
            ImGui::Combo("Box Style", &config.box_type, box_types, IM_ARRAYSIZE(box_types));
            ImGui::SliderFloat("Box Thickness", &config.box_thickness, 0.5f, 3.0f, "%.1f");
            ImGui::Checkbox("Box Outline", &config.box_outline);
        }
    }

    // ─── Health ─────────────────────────
    if (ImGui::CollapsingHeader("Health", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Health Bar", &config.health_bar);
        ImGui::Checkbox("Health Text", &config.health_text);
    }

    // ─── Skeleton ───────────────────────
    if (ImGui::CollapsingHeader("Skeleton", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enable Skeleton", &config.skeleton);
        if (config.skeleton) {
            ImGui::SliderFloat("Skeleton Thickness", &config.skeleton_thickness, 0.5f, 3.0f, "%.1f");
            ImGui::Checkbox("Custom Skeleton Color", &config.skeleton_color_override);
        }
    }

    // ─── Info ───────────────────────────
    if (ImGui::CollapsingHeader("Player Info", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Player Name", &config.name);
        ImGui::Checkbox("Distance", &config.distance);
        ImGui::Checkbox("Operator", &config.operator_name);
    }

    // ─── Head Marker ────────────────────
    if (ImGui::CollapsingHeader("Head Marker")) {
        ImGui::Checkbox("Enable Head Marker", &config.head_marker);
        if (config.head_marker) {
            const char* head_types[] = { "Filled Circle", "Ring" };
            ImGui::Combo("Head Style", &config.head_type, head_types, IM_ARRAYSIZE(head_types));
            ImGui::SliderFloat("Head Radius", &config.head_radius, 2.0f, 10.0f, "%.0f");
        }
    }

    // ─── Snaplines ──────────────────────
    if (ImGui::CollapsingHeader("Snaplines")) {
        ImGui::Checkbox("Enable Snaplines", &config.snapline);
        if (config.snapline) {
            const char* snap_pos[] = { "Bottom", "Top", "Crosshair" };
            ImGui::Combo("Snapline Origin", &config.snapline_pos, snap_pos, IM_ARRAYSIZE(snap_pos));
            ImGui::SliderFloat("Snapline Thickness", &config.snapline_thickness, 0.5f, 3.0f, "%.1f");
        }
    }

    // ─── Filters ────────────────────────
    if (ImGui::CollapsingHeader("Filters", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Team Check", &config.team_check);
        ImGui::Checkbox("Dead Check", &config.dead_check);
        ImGui::Checkbox("Visibility Coloring", &config.visibility_color);
        ImGui::SliderFloat("Max Distance", &config.max_distance, 0.0f, 500.0f, "%.0f m (0 = unlimited)");
    }
}

void Menu::RenderMiscTab(MiscConfig& config)
{
    // ─── Crosshair ──────────────────────
    if (ImGui::CollapsingHeader("Custom Crosshair", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enable Crosshair", &config.crosshair);
        if (config.crosshair) {
            ImGui::SliderInt("Crosshair Size", &config.crosshair_size, 2, 20);
            ImGui::SliderFloat("Crosshair Thickness", &config.crosshair_thickness, 0.5f, 3.0f, "%.1f");
        }
    }

    // ─── FOV Circle ─────────────────────
    if (ImGui::CollapsingHeader("FOV Circle")) {
        ImGui::Checkbox("Show FOV Circle", &config.fov_circle);
    }

    // ─── Display ────────────────────────
    if (ImGui::CollapsingHeader("Display")) {
        ImGui::Checkbox("Watermark", &config.watermark);
        ImGui::Checkbox("FPS Counter", &config.fps_counter);
    }

    // ─── Keybinds ───────────────────────
    if (ImGui::CollapsingHeader("Keybinds", ImGuiTreeNodeFlags_DefaultOpen)) {
        HotkeyButton("Menu Key", config.menu_key);
        HotkeyButton("Panic Key", config.panic_key);
    }

    ImGui::Separator();
    ImGui::TextDisabled("R6S External v1.0");
    ImGui::TextDisabled("INSERT = Menu | END = Panic Quit");
}

void Menu::HotkeyButton(const char* label, int& key)
{
    ImGui::Text("%s:", label);
    ImGui::SameLine();

    char buf[64];
    snprintf(buf, sizeof(buf), "%s##%s", GetKeyName(key), label);

    if (ImGui::Button(buf, ImVec2(120, 0))) {
        // Wait for next key press
        ImGui::OpenPopup("##hotkey_popup");
    }

    if (ImGui::BeginPopup("##hotkey_popup")) {
        ImGui::Text("Press any key...");
        ImGui::Text("ESC to cancel");

        for (int vk = 1; vk < 256; vk++) {
            if (vk == VK_ESCAPE) {
                if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                    ImGui::CloseCurrentPopup();
                    break;
                }
                continue;
            }
            if (GetAsyncKeyState(vk) & 0x8000) {
                key = vk;
                ImGui::CloseCurrentPopup();
                break;
            }
        }
        ImGui::EndPopup();
    }
}

const char* Menu::GetKeyName(int vk_code)
{
    switch (vk_code) {
        case VK_LBUTTON:  return "LMB";
        case VK_RBUTTON:  return "RMB";
        case VK_MBUTTON:  return "MMB";
        case VK_XBUTTON1: return "Mouse4";
        case VK_XBUTTON2: return "Mouse5";
        case VK_INSERT:   return "Insert";
        case VK_DELETE:    return "Delete";
        case VK_HOME:     return "Home";
        case VK_END:      return "End";
        case VK_PRIOR:    return "PgUp";
        case VK_NEXT:     return "PgDn";
        case VK_SHIFT:    return "Shift";
        case VK_CONTROL:  return "Ctrl";
        case VK_MENU:     return "Alt";
        case VK_CAPITAL:  return "CapsLock";
        default: {
            static char buf[8];
            if (vk_code >= 'A' && vk_code <= 'Z') {
                buf[0] = (char)vk_code;
                buf[1] = '\0';
            } else if (vk_code >= VK_F1 && vk_code <= VK_F12) {
                snprintf(buf, sizeof(buf), "F%d", vk_code - VK_F1 + 1);
            } else {
                snprintf(buf, sizeof(buf), "0x%02X", vk_code);
            }
            return buf;
        }
    }
}
