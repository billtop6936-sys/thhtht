#pragma once

/*
 * renderer.h — Drawing primitives for ESP and UI
 *
 * Thin abstraction over DX11 immediate-mode drawing.
 * Used by ESP and menu for all visual elements.
 */

#include <Windows.h>
#include <d3d11.h>
#include <cstdint>

class Renderer {
public:
    Renderer();
    ~Renderer();

    // Initialize with DX11 device/context
    bool Init(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height);
    void Shutdown();

    // Begin/End frame (batch draws)
    void BeginDraw();
    void EndDraw();

    // Update screen dimensions
    void SetScreenSize(int width, int height);

    // ─── Drawing Primitives ─────────────────────────────────────

    // Lines
    void DrawLine(float x1, float y1, float x2, float y2, uint32_t color, float thickness = 1.0f);

    // Rectangles
    void DrawRect(float x, float y, float w, float h, uint32_t color, float thickness = 1.0f);
    void DrawFilledRect(float x, float y, float w, float h, uint32_t color);

    // Circles
    void DrawCircle(float cx, float cy, float radius, uint32_t color, float thickness = 1.0f, int segments = 32);
    void DrawFilledCircle(float cx, float cy, float radius, uint32_t color, int segments = 32);

    // Text
    void DrawText(float x, float y, const char* text, uint32_t color, float size = 12.0f, bool centered = false);

    // Crosshair
    void DrawCrosshair(float cx, float cy, float size, uint32_t color, float thickness = 1.0f);

private:
    struct Vertex {
        float x, y;
        uint32_t color;
    };

    ID3D11Device*           m_device;
    ID3D11DeviceContext*    m_context;
    ID3D11Buffer*           m_vertex_buffer;
    ID3D11VertexShader*     m_vertex_shader;
    ID3D11PixelShader*      m_pixel_shader;
    ID3D11InputLayout*      m_input_layout;
    ID3D11BlendState*       m_blend_state;
    ID3D11RasterizerState*  m_rasterizer_state;

    int m_screen_width;
    int m_screen_height;

    // Vertex batch
    static constexpr int MAX_VERTICES = 65536;
    Vertex m_vertices[MAX_VERTICES];
    int    m_vertex_count;

    void FlushBatch(D3D11_PRIMITIVE_TOPOLOGY topology);
    void AddVertex(float x, float y, uint32_t color);

    // Coordinate conversion (screen space to NDC)
    float ScreenToNDC_X(float x) { return (x / m_screen_width)  * 2.0f - 1.0f; }
    float ScreenToNDC_Y(float y) { return 1.0f - (y / m_screen_height) * 2.0f; }
};
