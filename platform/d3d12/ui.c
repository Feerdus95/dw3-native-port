/* The interface theme on Direct3D 12 (platform/ui.h): a draw list's triangles, premultiplied alpha over the window, a scissor per batch. The
   same triangles as ui_gl.c draws, so a theme is the same on both. Textures are made when first drawn and remade when their pixels change. */
#include "dx.h"

static const char *UI_HLSL =
    "cbuffer C : register(b0) { float2 size; float sub; };\n"
    "Texture2D t : register(t0);\n"
    "Texture2D<float4> pal : register(t1);\n"
    "SamplerState sl : register(s0);\n"
    "SamplerState sn : register(s1);\n"
    "struct V { float2 p : POSITION; float2 uv : TEXCOORD0; float4 c : COLOR0; };\n"
    "struct O { float4 p : SV_POSITION; float2 uv : TEXCOORD0; float4 c : COLOR0; };\n"
    "O vs(V v) { O o; o.p = float4(v.p.x / size.x * 2 - 1, 1 - v.p.y / size.y * 2, 0, 1); o.uv = v.uv; o.c = v.c; return o; }\n"
    "float4 fade(float4 c) { return float4(max(c.rgb - sub * c.a, 0), c.a); }\n"
    "float4 ps(O i) : SV_Target { return fade(t.Sample(sl, i.uv) * i.c); }\n"
    "float4 psn(O i) : SV_Target { return fade(t.Sample(sn, i.uv) * i.c); }\n"
    "float4 psx(O i) : SV_Target { return fade(pal.Load(int3((int)(t.Sample(sn, i.uv).r * 255 + 0.5), 0, 0)) * i.c); }\n"; /* indexed */

enum { DEV = 2 };
static ID3D12RootSignature *s_root;
static ID3D12PipelineState *s_pso[3]; /* filtered, not filtered, indexed */
static Tex s_tex[UI_DX_TEX];
static int s_ok = -1;

static ID3D12PipelineState *pso(ID3DBlob *vs, ID3DBlob *ps) {
    static const D3D12_INPUT_ELEMENT_DESC L[3] = {{"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
                                                   {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
                                                   {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {0};
    D3D12_RENDER_TARGET_BLEND_DESC *b = &d.BlendState.RenderTarget[0];
    ID3D12PipelineState *p = NULL;

    d.pRootSignature = s_root;
    d.VS.pShaderBytecode = ID3D10Blob_GetBufferPointer(vs), d.VS.BytecodeLength = ID3D10Blob_GetBufferSize(vs);
    d.PS.pShaderBytecode = ID3D10Blob_GetBufferPointer(ps), d.PS.BytecodeLength = ID3D10Blob_GetBufferSize(ps);
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE, d.RasterizerState.DepthClipEnable = TRUE;
    b->BlendEnable = TRUE, b->SrcBlend = D3D12_BLEND_ONE, b->DestBlend = D3D12_BLEND_INV_SRC_ALPHA, b->BlendOp = b->BlendOpAlpha = D3D12_BLEND_OP_ADD;
    b->SrcBlendAlpha = D3D12_BLEND_ZERO, b->DestBlendAlpha = D3D12_BLEND_ONE, b->RenderTargetWriteMask = 7; /* the window stays opaque */
    d.InputLayout.pInputElementDescs = L, d.InputLayout.NumElements = 3;
    d.SampleMask = 0xFFFFFFFFu, d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 1, d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM, d.SampleDesc.Count = 1;
    ID3D12Device_CreateGraphicsPipelineState(DXS.dev, &d, &IID_ID3D12PipelineState, (void **)&p);
    return p;
}

static void tex_freed(UiTex *t) {
    unsigned ids[2] = {t->id, t->pal_id}, k;

    for (k = 0; k < 2; k++) {
        unsigned i = ids[k];

        if (t->dev == DEV && i >= 1 && i <= UI_DX_TEX && s_tex[i - 1].r != NULL && DXS.ready) {
            dx_wait_slot(0), dx_wait_slot(1); /* nothing in flight still reads it */
            ID3D12Resource_Release(s_tex[i - 1].r);
            s_tex[i - 1].r = NULL;
        }
    }
    t->id = t->pal_id = 0, t->made_gen = 0;
}

static int init(void) {
    D3D12_DESCRIPTOR_RANGE range = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0}, colours = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0, 0};
    D3D12_ROOT_PARAMETER rp[3] = {0};
    D3D12_STATIC_SAMPLER_DESC ss[2] = {0};
    D3D12_ROOT_SIGNATURE_DESC rsd = {0};
    ID3DBlob *vs = NULL, *ps = NULL, *psn = NULL, *psx = NULL;
    int i;

    if (s_ok >= 0) return s_ok;
    s_ok = 0;
    rp[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, rp[0].DescriptorTable.NumDescriptorRanges = 1, rp[0].DescriptorTable.pDescriptorRanges = &range;
    rp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rp[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, rp[1].Constants.Num32BitValues = 3, rp[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rp[2] = rp[0], rp[2].DescriptorTable.pDescriptorRanges = &colours;
    for (i = 0; i < 2; i++) {
        ss[i].Filter = i == 0 ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_MIN_MAG_MIP_POINT;
        ss[i].AddressU = ss[i].AddressV = ss[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        ss[i].ShaderRegister = (UINT)i, ss[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL, ss[i].MaxLOD = D3D12_FLOAT32_MAX;
    }
    rsd.NumParameters = 3, rsd.pParameters = rp, rsd.NumStaticSamplers = 2, rsd.pStaticSamplers = ss;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    s_root = dx_root(&rsd);
    if (s_root == NULL || !dx_compile(UI_HLSL, "vs", "vs_5_0", &vs) || !dx_compile(UI_HLSL, "ps", "ps_5_0", &ps) || !dx_compile(UI_HLSL, "psn", "ps_5_0", &psn) ||
        !dx_compile(UI_HLSL, "psx", "ps_5_0", &psx)) return 0;
    s_pso[0] = pso(vs, ps), s_pso[1] = pso(vs, psn), s_pso[2] = pso(vs, psx);
    dx_unblob(&vs), dx_unblob(&ps), dx_unblob(&psn), dx_unblob(&psx);
    if (s_pso[0] == NULL || s_pso[1] == NULL || s_pso[2] == NULL) return 0;
    ui_tex_freed = tex_freed;
    return s_ok = 1;
}

void dx_ui_warm(void) {
    init();
}

/* a free place, with a texture of its own; its slot in the heap is S_COUNT + MAX_IMG + id - 1. 0: none left */
static unsigned tex_make(int w, int h, DXGI_FORMAT format) {
    int i;

    for (i = 0; i < UI_DX_TEX && s_tex[i].r != NULL; i++) {
    }
    if (i >= UI_DX_TEX) return 0;
    s_tex[i] = dx_texture(w, h, format, 0, D3D12_RESOURCE_STATE_COPY_DEST, NULL);
    if (s_tex[i].r == NULL) return 0;
    dx_srv(&s_tex[i], S_COUNT + MAX_IMG + i, format);
    return (unsigned)i + 1;
}

/* rows [y0, y0 + rows) of PX, W pixels of SIZE bytes wide, to the texture */
static void tex_send(unsigned id, DXGI_FORMAT format, int size, int w, int y0, int rows, const uint8_t *px) {
    Tex *tx = &s_tex[id - 1];
    UINT pitch = (UINT)((w * size + 255) & ~255), off;
    UINT8 *p;
    D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
    int y;

    dx_list();
    p = dx_ring_alloc(pitch * (UINT)rows, &off);
    for (y = 0; y < rows; y++) SDL_memcpy(p + (size_t)y * pitch, px + (size_t)(y0 + y) * w * size, (size_t)w * size);
    dx_trans(tx, D3D12_RESOURCE_STATE_COPY_DEST);
    dst.pResource = tx->r, dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.pResource = DXS.ring_res, src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, src.PlacedFootprint.Offset = off;
    src.PlacedFootprint.Footprint.Format = format, src.PlacedFootprint.Footprint.Width = (UINT)w;
    src.PlacedFootprint.Footprint.Height = (UINT)rows, src.PlacedFootprint.Footprint.Depth = 1, src.PlacedFootprint.Footprint.RowPitch = pitch;
    ID3D12GraphicsCommandList_CopyTextureRegion(DXS.list, &dst, 0, (UINT)y0, 0, &src, NULL);
    dx_trans(tx, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

/* the texture on the card (an indexed one's colours in another), made or remade when its pixels changed */
static int tex_up(UiTex *t) {
    const DXGI_FORMAT format = t->ix != NULL ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;

    if (t->dev != DEV || t->id == 0) {
        t->pal_id = 0;
        if ((t->id = tex_make(t->w, t->h, format)) == 0) return 0;
        t->dev = DEV, t->made_gen = 0;
    }
    if (t->ix != NULL && t->pal_id == 0 && (t->pal_id = tex_make(256, 1, DXGI_FORMAT_R8G8B8A8_UNORM)) == 0) return 0;
    if (t->made_gen != t->gen) {
        if (t->ix != NULL) {
            tex_send(t->pal_id, DXGI_FORMAT_R8G8B8A8_UNORM, 4, 256, 0, 1, (const uint8_t *)t->pal);
            tex_send(t->id, format, 1, t->w, 0, t->h, t->ix);
        } else if (t->made_gen != 0 && t->dy1 > t->dy0) { /* the rows a text atlas gained */
            tex_send(t->id, format, 4, t->w, t->dy0, t->dy1 - t->dy0, t->px);
        } else {
            tex_send(t->id, format, 4, t->w, 0, t->h, t->px);
        }
        t->made_gen = t->gen, t->dy0 = t->h, t->dy1 = 0;
    }
    return 1;
}

static D3D12_GPU_DESCRIPTOR_HANDLE slot_of(unsigned id) {
    D3D12_GPU_DESCRIPTOR_HANDLE g = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap);

    g.ptr += (UINT64)(S_COUNT + MAX_IMG + (int)id - 1) * DXS.srv_inc;
    return g;
}

void dx_ui_draw(const UiDrawList *l, int w, int h, D3D12_CPU_DESCRIPTOR_HANDLE rtv) {
    D3D12_VERTEX_BUFFER_VIEW vb;
    D3D12_VIEWPORT vp = {0, 0, (float)w, (float)h, 0, 1};
    const float k[3] = {(float)w, (float)h, l != NULL ? l->sub : 0};
    UINT bytes, off;
    UINT8 *p;
    int i;

    if (l == NULL || l->nb == 0 || l->nv == 0 || init() != 1) return;
    for (i = 0; i < l->nb; i++) {
        if (!tex_up(l->b[i].tex)) return; /* (all made before anything is recorded for the draw: the ring may submit) */
    }
    bytes = (UINT)l->nv * (UINT)sizeof(UiVtx);
    dx_list();
    p = dx_ring_alloc(bytes, &off);
    SDL_memcpy(p, l->v, bytes);
    vb.BufferLocation = ID3D12Resource_GetGPUVirtualAddress(DXS.ring_res) + off, vb.SizeInBytes = bytes, vb.StrideInBytes = sizeof(UiVtx);
    ID3D12GraphicsCommandList_OMSetRenderTargets(DXS.list, 1, &rtv, FALSE, NULL);
    ID3D12GraphicsCommandList_RSSetViewports(DXS.list, 1, &vp);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(DXS.list, s_root);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(DXS.list, 1, 3, k, 0);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(DXS.list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_IASetVertexBuffers(DXS.list, 0, 1, &vb);
    for (i = 0; i < l->nb; i++) {
        const UiBatch *b = &l->b[i];
        D3D12_RECT sc = {SDL_max(b->clip[0], 0), SDL_max(b->clip[1], 0), SDL_min(b->clip[0] + b->clip[2], w), SDL_min(b->clip[1] + b->clip[3], h)};

        if (sc.right <= sc.left || sc.bottom <= sc.top) continue;
        ID3D12GraphicsCommandList_SetPipelineState(DXS.list, s_pso[b->tex->ix != NULL ? 2 : b->tex->nearest ? 1 : 0]);
        ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 0, slot_of(b->tex->id));
        if (b->tex->ix != NULL) ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 2, slot_of(b->tex->pal_id));
        ID3D12GraphicsCommandList_RSSetScissorRects(DXS.list, 1, &sc);
        ID3D12GraphicsCommandList_DrawInstanced(DXS.list, (UINT)b->count, 1, (UINT)b->first, 0);
    }
}
