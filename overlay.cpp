/*
 * overlay.cpp — DX11 transparent overlay implementation
 */

#include "overlay.h"
#include <dwmapi.h>
#include <iostream>
#include <random>
#include "imgui/imgui.h"
#include "imgui/imgui_impl_win32.h"

// Forward declare ImGui WndProc handler (defined in imgui_impl_win32.cpp)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Window procedure for overlay — routes input to ImGui when menu is open
static LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    // Forward to ImGui first — if it consumes the input, don't process further
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam))
        return true;

    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

Overlay::Overlay()
    : m_overlay_hwnd(nullptr)
    , m_target_hwnd(nullptr)
    , m_width(0)
    , m_height(0)
    , m_device(nullptr)
    , m_context(nullptr)
    , m_swap_chain(nullptr)
    , m_rtv(nullptr)
{
}

Overlay::~Overlay()
{
    Destroy();
}

bool Overlay::Create(HWND target_window)
{
    m_target_hwnd = target_window;

    if (!CreateOverlayWindow(target_window))
        return false;

    if (!InitDX11()) {
        DestroyWindow(m_overlay_hwnd);
        return false;
    }

    std::cout << "[+] Overlay created: " << m_width << "x" << m_height << std::endl;
    return true;
}

void Overlay::Destroy()
{
    if (m_rtv) { m_rtv->Release(); m_rtv = nullptr; }
    if (m_swap_chain) { m_swap_chain->Release(); m_swap_chain = nullptr; }
    if (m_context) { m_context->Release(); m_context = nullptr; }
    if (m_device) { m_device->Release(); m_device = nullptr; }
    if (m_overlay_hwnd) { DestroyWindow(m_overlay_hwnd); m_overlay_hwnd = nullptr; }
}

bool Overlay::CreateOverlayWindow(HWND target)
{
    // Generate random class name to avoid detection by class name scanning
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist('a', 'z');

    m_class_name = L"";
    for (int i = 0; i < 12; i++)
        m_class_name += static_cast<wchar_t>(dist(gen));

    // Register window class
    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = OverlayWndProc;
    wc.hInstance      = GetModuleHandleW(nullptr);
    wc.lpszClassName  = m_class_name.c_str();

    if (!RegisterClassExW(&wc)) {
        std::cerr << "[!] Failed to register overlay class: " << GetLastError() << std::endl;
        return false;
    }

    // Get target window dimensions
    RECT target_rect;
    GetWindowRect(target, &target_rect);
    m_width  = target_rect.right - target_rect.left;
    m_height = target_rect.bottom - target_rect.top;

    // Create overlay window
    m_overlay_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        m_class_name.c_str(),
        m_class_name.c_str(), // Random title too
        WS_POPUP,
        target_rect.left, target_rect.top,
        m_width, m_height,
        nullptr, nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    if (!m_overlay_hwnd) {
        std::cerr << "[!] Failed to create overlay window: " << GetLastError() << std::endl;
        return false;
    }

    // Make fully transparent with layered window
    SetLayeredWindowAttributes(m_overlay_hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);

    // Enable DWM transparency
    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(m_overlay_hwnd, &margins);

    ShowWindow(m_overlay_hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(m_overlay_hwnd);

    return true;
}

bool Overlay::InitDX11()
{
    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferDesc.Width  = m_width;
    scd.BufferDesc.Height = m_height;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator   = 0;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.SampleDesc.Count   = 1;
    scd.SampleDesc.Quality = 0;
    scd.BufferUsage  = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount  = 2;
    scd.OutputWindow = m_overlay_hwnd;
    scd.Windowed     = TRUE;
    scd.SwapEffect   = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL feature_level;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0, // No debug flags
        nullptr, 0,
        D3D11_SDK_VERSION,
        &scd,
        &m_swap_chain,
        &m_device,
        &feature_level,
        &m_context
    );

    if (FAILED(hr)) {
        std::cerr << "[!] D3D11 init failed: 0x" << std::hex << hr << std::dec << std::endl;
        return false;
    }

    // Create render target view from back buffer
    ID3D11Texture2D* back_buffer = nullptr;
    m_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back_buffer);
    if (!back_buffer) return false;

    hr = m_device->CreateRenderTargetView(back_buffer, nullptr, &m_rtv);
    back_buffer->Release();

    if (FAILED(hr)) return false;

    return true;
}

bool Overlay::BeginFrame()
{
    if (!m_rtv || !m_context) return false;

    // Clear to transparent
    float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    m_context->ClearRenderTargetView(m_rtv, clear_color);

    // Set viewport
    D3D11_VIEWPORT vp = {};
    vp.Width    = static_cast<float>(m_width);
    vp.Height   = static_cast<float>(m_height);
    vp.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vp);

    return true;
}

void Overlay::EndFrame()
{
    if (m_swap_chain)
        m_swap_chain->Present(1, 0); // VSync on
}

void Overlay::UpdatePosition()
{
    if (!m_target_hwnd || !m_overlay_hwnd) return;

    // Check if target window still exists
    if (!IsWindow(m_target_hwnd)) return;

    RECT target_rect;
    GetWindowRect(m_target_hwnd, &target_rect);

    int new_w = target_rect.right - target_rect.left;
    int new_h = target_rect.bottom - target_rect.top;

    // Move overlay to match target
    MoveWindow(m_overlay_hwnd,
        target_rect.left, target_rect.top,
        new_w, new_h, FALSE);

    // Update dimensions if changed
    if (new_w != m_width || new_h != m_height) {
        m_width = new_w;
        m_height = new_h;
        // Would need to resize swap chain here in production
    }
}

bool Overlay::IsValid() const
{
    return m_overlay_hwnd && m_device && m_swap_chain && m_rtv;
}

void Overlay::SetClickThrough(bool state)
{
    if (!m_overlay_hwnd) return;

    LONG ex_style = GetWindowLongW(m_overlay_hwnd, GWL_EXSTYLE);

    if (state) {
        // Click-through — mouse passes to game
        ex_style |= WS_EX_TRANSPARENT;
    } else {
        // Accept clicks — for menu interaction
        ex_style &= ~WS_EX_TRANSPARENT;
    }

    SetWindowLongW(m_overlay_hwnd, GWL_EXSTYLE, ex_style);
}
