#pragma once

/*
 * overlay.h — DirectX 11 transparent overlay window
 *
 * Creates a transparent, click-through, always-on-top window
 * positioned over the R6S game window. Renders with DX11.
 *
 * The overlay window:
 *   - Has a randomized class name (anti-detection)
 *   - Is transparent (WS_EX_TRANSPARENT + DWM composition)
 *   - Is always on top of the game
 *   - Tracks game window position/size automatically
 *   - Click-through (mouse events pass to game) except when menu is open
 */

#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <cstdint>
#include <string>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

class Overlay {
public:
    Overlay();
    ~Overlay();

    // Initialize overlay window and DX11
    bool Create(HWND target_window);
    void Destroy();

    // Frame management
    bool BeginFrame();   // Clear + set render target
    void EndFrame();     // Present

    // Window management
    void UpdatePosition();           // Track game window
    bool IsValid() const;
    void SetClickThrough(bool state); // Toggle click-through for menu

    // Getters
    HWND GetOverlayWindow() const { return m_overlay_hwnd; }
    HWND GetTargetWindow()  const { return m_target_hwnd; }
    int  GetWidth()  const { return m_width; }
    int  GetHeight() const { return m_height; }

    // DX11 resources (needed by renderer and ImGui)
    ID3D11Device*           GetDevice()    const { return m_device; }
    ID3D11DeviceContext*    GetContext()    const { return m_context; }
    IDXGISwapChain*         GetSwapChain() const { return m_swap_chain; }
    ID3D11RenderTargetView* GetRTV()       const { return m_rtv; }

private:
    bool CreateOverlayWindow(HWND target);
    bool InitDX11();

    HWND m_overlay_hwnd;
    HWND m_target_hwnd;
    int  m_width;
    int  m_height;

    // DX11
    ID3D11Device*           m_device;
    ID3D11DeviceContext*    m_context;
    IDXGISwapChain*         m_swap_chain;
    ID3D11RenderTargetView* m_rtv;

    // Window class name (randomized)
    std::wstring m_class_name;
};
