/*
 * renderer.cpp — DX11 drawing primitives implementation
 *
 * Uses a simple vertex-colored pipeline with no textures for maximum performance.
 * Text rendering uses a built-in bitmap font (no external dependencies).
 *
 * All coordinates are screen-space (0,0 = top-left).
 */

#include "renderer.h"
#include <d3dcompiler.h>
#include <cmath>
#include <cstring>

#pragma comment(lib, "d3dcompiler.lib")

// Minimal shaders (vertex color only, no textures)
static const char* g_vertex_shader_src = R"(
struct VS_INPUT {
    float2 pos : POSITION;
    float4 col : COLOR;
};
struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
};
PS_INPUT main(VS_INPUT input) {
    PS_INPUT output;
    output.pos = float4(input.pos, 0.0f, 1.0f);
    output.col = input.col;
    return output;
}
)";

static const char* g_pixel_shader_src = R"(
struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
};
float4 main(PS_INPUT input) : SV_Target {
    return input.col;
}
)";


Renderer::Renderer()
    : m_device(nullptr)
    , m_context(nullptr)
    , m_vertex_buffer(nullptr)
    , m_vertex_shader(nullptr)
    , m_pixel_shader(nullptr)
    , m_input_layout(nullptr)
    , m_blend_state(nullptr)
    , m_rasterizer_state(nullptr)
    , m_screen_width(1920)
    , m_screen_height(1080)
    , m_vertex_count(0)
{
}

Renderer::~Renderer()
{
    Shutdown();
}

bool Renderer::Init(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height)
{
    m_device = device;
    m_context = context;
    m_screen_width = width;
    m_screen_height = height;

    // Compile vertex shader
    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* error_blob = nullptr;
    HRESULT hr = D3DCompile(g_vertex_shader_src, strlen(g_vertex_shader_src),
        nullptr, nullptr, nullptr, "main", "vs_4_0", 0, 0, &vs_blob, &error_blob);
    if (FAILED(hr)) {
        if (error_blob) error_blob->Release();
        return false;
    }

    hr = m_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, &m_vertex_shader);
    if (FAILED(hr)) { vs_blob->Release(); return false; }

    // Input layout
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    hr = m_device->CreateInputLayout(layout, 2, vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), &m_input_layout);
    vs_blob->Release();
    if (FAILED(hr)) return false;

    // Compile pixel shader
    ID3DBlob* ps_blob = nullptr;
    hr = D3DCompile(g_pixel_shader_src, strlen(g_pixel_shader_src),
        nullptr, nullptr, nullptr, "main", "ps_4_0", 0, 0, &ps_blob, &error_blob);
    if (FAILED(hr)) { if (error_blob) error_blob->Release(); return false; }

    hr = m_device->CreatePixelShader(ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &m_pixel_shader);
    ps_blob->Release();
    if (FAILED(hr)) return false;

    // Vertex buffer (dynamic)
    D3D11_BUFFER_DESC bd = {};
    bd.Usage          = D3D11_USAGE_DYNAMIC;
    bd.ByteWidth      = sizeof(Vertex) * MAX_VERTICES;
    bd.BindFlags      = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = m_device->CreateBuffer(&bd, nullptr, &m_vertex_buffer);
    if (FAILED(hr)) return false;

    // Blend state (alpha blending)
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable           = TRUE;
    blend.RenderTarget[0].SrcBlend              = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend             = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp               = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha         = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha        = D3D11_BLEND_ZERO;
    blend.RenderTarget[0].BlendOpAlpha          = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    m_device->CreateBlendState(&blend, &m_blend_state);

    // Rasterizer (no culling, wireframe support)
    D3D11_RASTERIZER_DESC rast = {};
    rast.FillMode = D3D11_FILL_SOLID;
    rast.CullMode = D3D11_CULL_NONE;
    rast.ScissorEnable = FALSE;
    rast.DepthClipEnable = TRUE;
    m_device->CreateRasterizerState(&rast, &m_rasterizer_state);

    return true;
}

void Renderer::Shutdown()
{
    if (m_blend_state)      { m_blend_state->Release(); m_blend_state = nullptr; }
    if (m_rasterizer_state) { m_rasterizer_state->Release(); m_rasterizer_state = nullptr; }
    if (m_vertex_buffer)    { m_vertex_buffer->Release(); m_vertex_buffer = nullptr; }
    if (m_input_layout)     { m_input_layout->Release(); m_input_layout = nullptr; }
    if (m_pixel_shader)     { m_pixel_shader->Release(); m_pixel_shader = nullptr; }
    if (m_vertex_shader)    { m_vertex_shader->Release(); m_vertex_shader = nullptr; }
}

void Renderer::BeginDraw()
{
    m_vertex_count = 0;

    // Set pipeline state
    m_context->IASetInputLayout(m_input_layout);
    m_context->VSSetShader(m_vertex_shader, nullptr, 0);
    m_context->PSSetShader(m_pixel_shader, nullptr, 0);

    float blend_factor[4] = { 0, 0, 0, 0 };
    m_context->OMSetBlendState(m_blend_state, blend_factor, 0xFFFFFFFF);
    m_context->RSSetState(m_rasterizer_state);
}

void Renderer::EndDraw()
{
    // Flush any remaining vertices
    if (m_vertex_count > 0)
        FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
}

void Renderer::SetScreenSize(int width, int height)
{
    m_screen_width = width;
    m_screen_height = height;
}

void Renderer::FlushBatch(D3D11_PRIMITIVE_TOPOLOGY topology)
{
    if (m_vertex_count == 0) return;

    // Map and upload vertices
    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr = m_context->Map(m_vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr)) {
        memcpy(mapped.pData, m_vertices, sizeof(Vertex) * m_vertex_count);
        m_context->Unmap(m_vertex_buffer, 0);
    }

    // Draw
    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, &m_vertex_buffer, &stride, &offset);
    m_context->IASetPrimitiveTopology(topology);
    m_context->Draw(m_vertex_count, 0);

    m_vertex_count = 0;
}

void Renderer::AddVertex(float x, float y, uint32_t color)
{
    if (m_vertex_count >= MAX_VERTICES) {
        FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    }

    m_vertices[m_vertex_count].x = ScreenToNDC_X(x);
    m_vertices[m_vertex_count].y = ScreenToNDC_Y(y);
    m_vertices[m_vertex_count].color = color;
    m_vertex_count++;
}

void Renderer::DrawLine(float x1, float y1, float x2, float y2, uint32_t color, float thickness)
{
    // For thickness > 1, draw multiple offset lines
    if (thickness <= 1.0f) {
        AddVertex(x1, y1, color);
        AddVertex(x2, y2, color);
        FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    } else {
        // Calculate perpendicular direction for thickness
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = sqrtf(dx * dx + dy * dy);
        if (len < 0.001f) return;

        float nx = -dy / len * (thickness * 0.5f);
        float ny =  dx / len * (thickness * 0.5f);

        // Draw as a quad (two triangles)
        AddVertex(x1 + nx, y1 + ny, color);
        AddVertex(x2 + nx, y2 + ny, color);
        AddVertex(x2 - nx, y2 - ny, color);
        AddVertex(x1 + nx, y1 + ny, color);
        AddVertex(x2 - nx, y2 - ny, color);
        AddVertex(x1 - nx, y1 - ny, color);
        FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }
}

void Renderer::DrawRect(float x, float y, float w, float h, uint32_t color, float thickness)
{
    DrawLine(x, y, x + w, y, color, thickness);         // Top
    DrawLine(x + w, y, x + w, y + h, color, thickness); // Right
    DrawLine(x + w, y + h, x, y + h, color, thickness); // Bottom
    DrawLine(x, y + h, x, y, color, thickness);         // Left
}

void Renderer::DrawFilledRect(float x, float y, float w, float h, uint32_t color)
{
    AddVertex(x, y, color);
    AddVertex(x + w, y, color);
    AddVertex(x + w, y + h, color);
    AddVertex(x, y, color);
    AddVertex(x + w, y + h, color);
    AddVertex(x, y + h, color);
    FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void Renderer::DrawCircle(float cx, float cy, float radius, uint32_t color, float thickness, int segments)
{
    float step = 2.0f * 3.14159f / segments;
    for (int i = 0; i < segments; i++) {
        float a1 = step * i;
        float a2 = step * (i + 1);
        DrawLine(
            cx + cosf(a1) * radius, cy + sinf(a1) * radius,
            cx + cosf(a2) * radius, cy + sinf(a2) * radius,
            color, thickness
        );
    }
}

void Renderer::DrawFilledCircle(float cx, float cy, float radius, uint32_t color, int segments)
{
    float step = 2.0f * 3.14159f / segments;
    for (int i = 0; i < segments; i++) {
        float a1 = step * i;
        float a2 = step * (i + 1);
        AddVertex(cx, cy, color);
        AddVertex(cx + cosf(a1) * radius, cy + sinf(a1) * radius, color);
        AddVertex(cx + cosf(a2) * radius, cy + sinf(a2) * radius, color);
    }
    FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void Renderer::DrawText(float x, float y, const char* text, uint32_t color, float size, bool centered)
{
    // 8x8 bitmap font — each character is 8 rows of 8 bits
    // Covers ASCII 32-126 (space through tilde)
    // Compact, no dependencies, renders at any scale via filled rects per pixel
    static const uint64_t g_font_8x8[] = {
        0x0000000000000000, // 32 ' '
        0x183C3C1818001800, // 33 '!'
        0x3636000000000000, // 34 '"'
        0x36367F367F363600, // 35 '#'
        0x0C3E031E301F0C00, // 36 '$'
        0x006333180C666300, // 37 '%'
        0x1C361C6E3B336E00, // 38 '&'
        0x0606030000000000, // 39 '''
        0x180C0606060C1800, // 40 '('
        0x060C1818180C0600, // 41 ')'
        0x00663CFF3C660000, // 42 '*'
        0x000C0C3F0C0C0000, // 43 '+'
        0x00000000000C0C06, // 44 ','
        0x0000003F00000000, // 45 '-'
        0x00000000000C0C00, // 46 '.'
        0x6030180C06030100, // 47 '/'
        0x3E63737B6F673E00, // 48 '0'
        0x0C0E0C0C0C0C3F00, // 49 '1'
        0x1E33301C06333F00, // 50 '2'
        0x1E33301C30331E00, // 51 '3'
        0x383C36337F307800, // 52 '4'
        0x3F031F3030331E00, // 53 '5'
        0x1C06031F33331E00, // 54 '6'
        0x3F3330180C0C0C00, // 55 '7'
        0x1E33331E33331E00, // 56 '8'
        0x1E33333E30180E00, // 57 '9'
        0x000C0C00000C0C00, // 58 ':'
        0x000C0C00000C0C06, // 59 ';'
        0x180C0603060C1800, // 60 '<'
        0x00003F00003F0000, // 61 '='
        0x060C183018060600, // 62 '>'
        0x1E3330180C000C00, // 63 '?'
        0x3E637B7B7B031E00, // 64 '@'
        0x0C1E33333F333300, // 65 'A'
        0x3F66663E66663F00, // 66 'B'
        0x3C66030303663C00, // 67 'C'
        0x1F36666666361F00, // 68 'D'
        0x7F46161E16467F00, // 69 'E'
        0x7F46161E16060F00, // 70 'F'
        0x3C66030373663C00, // 71 'G'
        0x3333333F33333300, // 72 'H'
        0x1E0C0C0C0C0C1E00, // 73 'I'
        0x7830303033331E00, // 74 'J'
        0x6766361E36666700, // 75 'K'
        0x0F06060646667F00, // 76 'L'
        0x63777F7F6B636300, // 77 'M'
        0x63676F7B73636300, // 78 'N'
        0x1C36636363361C00, // 79 'O'
        0x3F66663E06060F00, // 80 'P'
        0x1E3333333B1E3800, // 81 'Q'
        0x3F66663E36666700, // 82 'R'
        0x1E33070E38331E00, // 83 'S'
        0x3F2D0C0C0C0C1E00, // 84 'T'
        0x3333333333333F00, // 85 'U'
        0x33333333331E0C00, // 86 'V'
        0x6363636B7F776300, // 87 'W'
        0x6363361C1C366300, // 88 'X'
        0x3333331E0C0C1E00, // 89 'Y'
        0x7F6331184C667F00, // 90 'Z'
        0x1E06060606061E00, // 91 '['
        0x03060C1830604000, // 92 '\'
        0x1E18181818181E00, // 93 ']'
        0x081C366300000000, // 94 '^'
        0x00000000000000FF, // 95 '_'
        0x0C0C180000000000, // 96 '`'
        0x00001E303E336E00, // 97 'a'
        0x0706063E66663B00, // 98 'b'
        0x00001E3303331E00, // 99 'c'
        0x3830303E33336E00, // 100 'd'
        0x00001E333F031E00, // 101 'e'
        0x1C36060F06060F00, // 102 'f'
        0x00006E33333E301F, // 103 'g'
        0x0706366E66666700, // 104 'h'
        0x0C000E0C0C0C1E00, // 105 'i'
        0x300030303033331E, // 106 'j'
        0x070666361E366700, // 107 'k'
        0x0E0C0C0C0C0C1E00, // 108 'l'
        0x0000337F7F6B6300, // 109 'm'
        0x00001F3333333300, // 110 'n'
        0x00001E3333331E00, // 111 'o'
        0x00003B66663E060F, // 112 'p'
        0x00006E33333E3078, // 113 'q'
        0x00003B6E66060F00, // 114 'r'
        0x00003E031E301F00, // 115 's'
        0x080C3E0C0C2C1800, // 116 't'
        0x0000333333336E00, // 117 'u'
        0x00003333331E0C00, // 118 'v'
        0x0000636B7F7F3600, // 119 'w'
        0x000063361C366300, // 120 'x'
        0x00003333333E301F, // 121 'y'
        0x00003F190C263F00, // 122 'z'
        0x380C0C070C0C3800, // 123 '{'
        0x1818180018181800, // 124 '|'
        0x070C0C380C0C0700, // 125 '}'
        0x6E3B000000000000, // 126 '~'
    };

    if (!text || !*text) return;

    size_t len = strlen(text);
    float scale = size / 8.0f;  // Base font is 8px tall
    float char_w = 8.0f * scale;
    float total_w = len * char_w;

    float draw_x = centered ? x - total_w * 0.5f : x;
    float draw_y = y;

    // Draw background for readability
    float pad = 2.0f;
    DrawFilledRect(draw_x - pad, draw_y - pad,
                   total_w + pad * 2, size + pad * 2,
                   0x88000000);

    // Render each character as filled pixels
    for (size_t ci = 0; ci < len; ci++) {
        int ch = static_cast<unsigned char>(text[ci]);
        if (ch < 32 || ch > 126) ch = '?';

        uint64_t glyph = g_font_8x8[ch - 32];
        float cx = draw_x + ci * char_w;

        for (int row = 0; row < 8; row++) {
            uint8_t row_bits = static_cast<uint8_t>((glyph >> (56 - row * 8)) & 0xFF);
            for (int col = 0; col < 8; col++) {
                if (row_bits & (0x80 >> col)) {
                    float px = cx + col * scale;
                    float py = draw_y + row * scale;
                    // For small scale, draw single pixels; for large scale, draw rects
                    if (scale <= 1.5f) {
                        AddVertex(px, py, color);
                        AddVertex(px + scale, py, color);
                        AddVertex(px + scale, py + scale, color);
                        AddVertex(px, py, color);
                        AddVertex(px + scale, py + scale, color);
                        AddVertex(px, py + scale, color);
                    } else {
                        DrawFilledRect(px, py, scale, scale, color);
                    }
                }
            }
        }
    }
    // Flush remaining text vertices
    if (m_vertex_count > 0)
        FlushBatch(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void Renderer::DrawCrosshair(float cx, float cy, float size, uint32_t color, float thickness)
{
    DrawLine(cx - size, cy, cx + size, cy, color, thickness);
    DrawLine(cx, cy - size, cx, cy + size, color, thickness);
}
