/* The Direct3D 12 renderer's images of the port's own (icons, effects), and the hi-res skins' triangles (the other props: props.c) */
#include "dx.h"

static Tex s_imgs[MAX_IMG];

static char s_point[MAX_IMG]; /* its pixels change as it shows: point sampled (dx_image_update) */

static int s_nimg; /* the places of s_imgs used so far; one let go (dx_image_free) is taken again first */

/* An image's texture, made on first use (*tex is its number + 1): premultiplied, so that filtering doesn't bleed the transparent
   texels' colour into the edges, and mipmapped (a box filter), so that a big image shrunk to the picture keeps its detail */
int dx_image_tex(const SDL_Surface *img, unsigned *tex) {
    D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1};
    D3D12_RESOURCE_DESC rd = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 0, 0, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, 0};
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {0};
    D3D12_CPU_DESCRIPTOR_HANDLE h;
    Tex t = {NULL, D3D12_RESOURCE_STATE_COPY_DEST};
    uint8_t *cur;
    int w = img->w, h2 = img->h, levels = 1, lv, i, n;

    Uint64 t0 = SDL_GetTicksNS();

    if (*tex != 0) {
        return 1;
    }
    for (n = 0; n < s_nimg && s_imgs[n].r != NULL; n++) {
    }
    if (n >= MAX_IMG) {
        return 0;
    }
    for (i = SDL_max(w, h2); i > 1; i >>= 1) {
        levels++;
    }
    cur = SDL_malloc((size_t)w * h2 * 4);
    if (cur == NULL || !SDL_PremultiplyAlpha(w, h2, img->format, img->pixels, img->pitch, SDL_PIXELFORMAT_RGBA32, cur, w * 4, false)) {
        SDL_free(cur);
        return 0;
    }
    rd.Width = (UINT64)w, rd.Height = (UINT)h2, rd.MipLevels = (UINT16)levels;
    if (!OK(ID3D12Device_CreateCommittedResource(DXS.dev, &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&t.r))) {
        SDL_free(cur);
        return 0;
    }
    dx_list();
    for (lv = 0; lv < levels; lv++) {
        UINT pitch = (UINT)((w * 4 + 255) & ~255), off;
        UINT8 *p = dx_ring_alloc(pitch * (UINT)h2, &off);
        D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
        int nw = SDL_max(1, w / 2), nh = SDL_max(1, h2 / 2), x, y, c;
        uint8_t *nxt = lv + 1 < levels ? SDL_malloc((size_t)nw * nh * 4) : NULL;

        for (y = 0; y < h2; y++) {
            SDL_memcpy(p + (size_t)y * pitch, cur + (size_t)y * w * 4, (size_t)w * 4);
        }
        dst.pResource = t.r, dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, dst.SubresourceIndex = (UINT)lv;
        src.pResource = DXS.ring_res, src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, src.PlacedFootprint.Offset = off;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM, src.PlacedFootprint.Footprint.Width = (UINT)w;
        src.PlacedFootprint.Footprint.Height = (UINT)h2, src.PlacedFootprint.Footprint.Depth = 1, src.PlacedFootprint.Footprint.RowPitch = pitch;
        ID3D12GraphicsCommandList_CopyTextureRegion(DXS.list, &dst, 0, 0, 0, &src, NULL);
        if (nxt != NULL) {
            for (y = 0; y < nh; y++) {
                for (x = 0; x < nw; x++) {
                    int x1 = SDL_min(x * 2 + 1, w - 1), y1 = SDL_min(y * 2 + 1, h2 - 1);

                    for (c = 0; c < 4; c++) {
                        nxt[((size_t)y * nw + x) * 4 + c] = (uint8_t)((cur[((size_t)y * 2 * w + x * 2) * 4 + c] + cur[((size_t)y * 2 * w + x1) * 4 + c] +
                                                                    cur[((size_t)y1 * w + x * 2) * 4 + c] + cur[((size_t)y1 * w + x1) * 4 + c] + 2) / 4);
                    }
                }
            }
        }
        SDL_free(cur);
        cur = nxt, w = nw, h2 = nh;
    }
    dx_trans(&t, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    s_imgs[n] = t, s_point[n] = 0, s_nimg = SDL_max(s_nimg, n + 1);
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM, sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Texture2D.MipLevels = (UINT)levels;
    h = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.srv_heap);
    h.ptr += (SIZE_T)(S_COUNT + n) * DXS.srv_inc;
    ID3D12Device_CreateShaderResourceView(DXS.dev, t.r, &sd, h);
    *tex = (unsigned)n + 1;
    DXS.img_ns += SDL_GetTicksNS() - t0, DXS.nimg_made++;
    return 1;
}

void dx_image_free(unsigned *tex) {
    if (*tex != 0) {
        dx_submit(); /* nothing in flight reads it any more */
        ID3D12Resource_Release(s_imgs[*tex - 1].r);
        s_imgs[*tex - 1].r = NULL;
        *tex = 0;
    }
}

/* An image's texture made ahead of its first use (effects.c's warm-up), not in the frame it first shows */
int dx_image_prepare(const SDL_Surface *img, unsigned *tex) {
    return DXS.scale != 0 && img != NULL && dx_image_tex(img, tex); /* 0: the card isn't up yet */
}

/* A picture that changes as it shows (renderer.h): copied in the frame's own list, so nothing is waited for */
int dx_image_update(const SDL_Surface *img, unsigned *tex) {
    D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
    UINT pitch = (UINT)((img->w * 4 + 255) & ~255), off;
    UINT8 *p;
    int n = (int)*tex - 1, y;

    if (DXS.scale == 0) {
        return 0;
    }
    dx_flush(); /* what was drawn with the picture before */
    if (n < 0) {
        for (n = 0; n < s_nimg && s_imgs[n].r != NULL; n++) {
        }
        if (n >= MAX_IMG) {
            return 0;
        }
        s_imgs[n] = dx_texture(img->w, img->h, DXGI_FORMAT_R8G8B8A8_UNORM, 0, D3D12_RESOURCE_STATE_COPY_DEST, NULL);
        if (s_imgs[n].r == NULL) {
            return 0;
        }
        s_point[n] = 1, s_nimg = SDL_max(s_nimg, n + 1);
        dx_srv(&s_imgs[n], S_COUNT + n, DXGI_FORMAT_R8G8B8A8_UNORM);
        *tex = (unsigned)n + 1;
    }
    dx_list();
    p = dx_ring_alloc(pitch * (UINT)img->h, &off);
    for (y = 0; y < img->h; y++) {
        SDL_memcpy(p + (size_t)y * pitch, (const UINT8 *)img->pixels + (size_t)y * img->pitch, (size_t)img->w * 4);
    }
    dx_trans(&s_imgs[n], D3D12_RESOURCE_STATE_COPY_DEST);
    dst.pResource = s_imgs[n].r, dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.pResource = DXS.ring_res, src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, src.PlacedFootprint.Offset = off;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM, src.PlacedFootprint.Footprint.Width = (UINT)img->w;
    src.PlacedFootprint.Footprint.Height = (UINT)img->h, src.PlacedFootprint.Footprint.Depth = 1, src.PlacedFootprint.Footprint.RowPitch = pitch;
    ID3D12GraphicsCommandList_CopyTextureRegion(DXS.list, &dst, 0, 0, 0, &src, NULL);
    dx_trans(&s_imgs[n], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return 1;
}

/* An image of the port's own over the copy (platform.h): premultiplied over, or added; cut to the drawing area */
static void image_draw(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2);

void dx_image(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) {
    int prev = dx_mark(C_IMAGE);

    image_draw(img, tex, x0, y0, x1, y1, add, cx1, cy1, cx2, cy2);
    dx_mark(prev);
}

static void image_draw(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) {
    int s = DXS.scale;
    D3D12_VIEWPORT v;
    D3D12_RECT sc = {cx1 * s, cy1 * s, (cx2 + 1) * s, (cy2 + 1) * s};
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = dx_rtv_at(R_RT), dsv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.dsv_heap);
    D3D12_GPU_DESCRIPTOR_HANDLE g = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap);
    int deep = g_flat_z > 0 && DXS.depth.r != NULL; /* among the models the card draws: hidden by what is nearer (scene.h) */
    static const float uv[4] = {0, 0, 1, 1};

    if (s == 0 || x1 <= x0 || y1 <= y0) {
        return;
    }
    dx_flush();
    if (!dx_image_tex(img, tex)) {
        return;
    }
    dx_list();
    dx_trans(&DXS.rt, D3D12_RESOURCE_STATE_RENDER_TARGET);
    v.TopLeftX = x0 * s, v.TopLeftY = y0 * s, v.Width = (x1 - x0) * s, v.Height = (y1 - y0) * s, v.MinDepth = 0, v.MaxDepth = 1;
    if (deep) {
        v.MinDepth = v.MaxDepth = SDL_clamp(1.0f - 64.0f / g_flat_z, 0.0f, 1.0f);
    }
    g.ptr += (UINT64)(S_COUNT + (int)*tex - 1) * DXS.srv_inc;
    ID3D12GraphicsCommandList_OMSetRenderTargets(DXS.list, 1, &rtv, FALSE, deep ? &dsv : NULL);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(DXS.list, DXS.blit_root);
    ID3D12GraphicsCommandList_SetPipelineState(DXS.list, deep ? DXS.pso_deep[add ? 2 : s_point[*tex - 1] != 0] : add ? DXS.pso_add : s_point[*tex - 1] ? DXS.pso_imgn : DXS.pso_img);
    ID3D12GraphicsCommandList_RSSetViewports(DXS.list, 1, &v);
    ID3D12GraphicsCommandList_RSSetScissorRects(DXS.list, 1, &sc);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 0, g);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(DXS.list, 1, 4, uv, 0);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(DXS.list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, 4, 1, 0, 0);
}

/* --- a hi-res skin's triangles (renderer.h): the OpenGL renderer's gl_props_pixel --- */

static const char *PIXEL_HLSL =
    "Texture2D tx : register(t0);\n"
    "cbuffer K : register(b0) { float2 size; float2 jit; float4 fog; float2 fogz; };\n"
    "struct VI { float3 p : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR; };\n"
    "struct VO { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 col : TEXCOORD1; float vz : TEXCOORD2; };\n"
    "VO vs(VI i) {\n"
    "    VO o;\n"
    "    float cz = clamp(1.0 - 64.0 / i.p.z, 0.0, 1.0);\n" /* as MAIN_HLSL, so the depths compare */
    "    o.p = float4(i.p.x / size.x * 2.0 - 1.0, 1.0 - i.p.y / size.y * 2.0, cz, 1.0) * i.p.z;\n"
    "    o.p.xy += jit * o.p.w;\n"
    "    o.uv = i.uv; o.col = i.col; o.vz = i.p.z;\n"
    "    return o;\n"
    "}\n"
    "float4 ps(VO i) : SV_Target {\n"
    "    int2 sz; tx.GetDimensions(sz.x, sz.y);\n"
    "    float4 t = tx.Load(int3(clamp((int2)(i.uv * sz), int2(0, 0), sz - 1), 0));\n" /* point sampled: no sampler */
    "    if (t.a < 0.5) discard;\n"
    "    float3 c = min(t.rgb * i.col.rgb * (255.0 / 128.0), 1.0);\n"
    "    if (fog.a > 0.0) c = lerp(c, fog.rgb / 31.0, fog.a * i.col.a * smoothstep(fogz.x, fogz.y, i.vz));\n"
    "    return float4(c, 1.0);\n"
    "}\n";

static struct {
    Tex t;
    int w, h;
} s_pix[HIRES_SLOTS];
static ID3D12PipelineState *s_pix_pso[2]; /* without and with the depth */

static int pixel_psos(void) {
    static const D3D12_INPUT_ELEMENT_DESC L[3] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(PropVtx, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(PropVtx, u), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(PropVtx, r), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    ID3DBlob *vs = NULL, *ps = NULL;
    int depth;

    if (s_pix_pso[1] != NULL) {
        return 1;
    }
    if (dx_compile(PIXEL_HLSL, "vs", "vs_5_0", &vs) && dx_compile(PIXEL_HLSL, "ps", "ps_5_0", &ps)) {
        for (depth = 0; depth < 2; depth++) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {0};

            d.pRootSignature = DXS.main_root; /* a view and 16 constants: all this needs */
            d.VS.pShaderBytecode = ID3D10Blob_GetBufferPointer(vs), d.VS.BytecodeLength = ID3D10Blob_GetBufferSize(vs);
            d.PS.pShaderBytecode = ID3D10Blob_GetBufferPointer(ps), d.PS.BytecodeLength = ID3D10Blob_GetBufferSize(ps);
            d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE, d.RasterizerState.DepthClipEnable = TRUE;
            d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            d.DepthStencilState.DepthEnable = depth, d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
            d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
            d.InputLayout.pInputElementDescs = L, d.InputLayout.NumElements = 3;
            d.SampleMask = 0xFFFFFFFFu, d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.NumRenderTargets = 1, d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM, d.DSVFormat = DXGI_FORMAT_D32_FLOAT, d.SampleDesc.Count = 1;
            ID3D12Device_CreateGraphicsPipelineState(DXS.dev, &d, &IID_ID3D12PipelineState, (void **)&s_pix_pso[depth]);
        }
    }
    dx_unblob(&vs), dx_unblob(&ps);
    return s_pix_pso[0] != NULL && s_pix_pso[1] != NULL;
}

/* The slot's texture holding IMG's pixels: *tex is the slot + 1, the same one while the size holds */
static int pixel_tex(const SDL_Surface *img, unsigned *tex, int dirty) {
    D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
    UINT pitch = (UINT)((img->w * 4 + 255) & ~255), off;
    UINT8 *p;
    int i, y;

    if (*tex == 0) {
        for (i = 0; i < HIRES_SLOTS && s_pix[i].t.r != NULL; i++) {
        }
        if (i == HIRES_SLOTS) {
            return 0;
        }
        dirty = 1;
    } else {
        i = (int)*tex - 1;
    }
    if (s_pix[i].t.r == NULL || s_pix[i].w != img->w || s_pix[i].h != img->h) {
        if (s_pix[i].t.r != NULL) {
            dx_submit(); /* nothing in flight reads it any more */
            ID3D12Resource_Release(s_pix[i].t.r);
        }
        s_pix[i].t = dx_texture(img->w, img->h, DXGI_FORMAT_R8G8B8A8_UNORM, 0, D3D12_RESOURCE_STATE_COPY_DEST, NULL);
        if (s_pix[i].t.r == NULL) {
            *tex = 0;
            return 0;
        }
        s_pix[i].w = img->w, s_pix[i].h = img->h;
        dx_srv(&s_pix[i].t, S_COUNT + MAX_IMG + UI_DX_TEX + i, DXGI_FORMAT_R8G8B8A8_UNORM);
        dirty = 1;
    }
    *tex = (unsigned)i + 1;
    if (dirty) {
        dx_list();
        p = dx_ring_alloc(pitch * (UINT)img->h, &off);
        for (y = 0; y < img->h; y++) {
            SDL_memcpy(p + (size_t)y * pitch, (const UINT8 *)img->pixels + (size_t)y * img->pitch, (size_t)img->w * 4);
        }
        dx_trans(&s_pix[i].t, D3D12_RESOURCE_STATE_COPY_DEST);
        dst.pResource = s_pix[i].t.r, dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource = DXS.ring_res, src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, src.PlacedFootprint.Offset = off;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM, src.PlacedFootprint.Footprint.Width = (UINT)img->w;
        src.PlacedFootprint.Footprint.Height = (UINT)img->h, src.PlacedFootprint.Footprint.Depth = 1, src.PlacedFootprint.Footprint.RowPitch = pitch;
        ID3D12GraphicsCommandList_CopyTextureRegion(DXS.list, &dst, 0, 0, 0, &src, NULL);
        dx_trans(&s_pix[i].t, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    return 1;
}

/* The pictures of the models (scene.h), one place each: P->tex is its number + 1. A blink copies its block alone */
static struct {
    Tex t[SP_MAPS];
    int w, h;
} s_pics[MAX_PIC];

/* Descriptor I of the pictures': R's, or nothing's */
void dx_pic_slot(int i, ID3D12Resource *r, int levels) {
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {0};
    D3D12_CPU_DESCRIPTOR_HANDLE h = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.srv_heap);

    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM, sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Texture2D.MipLevels = (UINT)levels;
    h.ptr += (SIZE_T)(PIC_SLOT + i) * DXS.srv_inc;
    ID3D12Device_CreateShaderResourceView(DXS.dev, r, &sd, h);
}

static int scene_pic(ScenePic *p) {
    int i = (int)p->tex[SP_COLOR] - 1, l, y, k, same, r[4];

    if (p->px[SP_COLOR] == NULL) {
        return -1; /* its model left since the frame was made */
    }
    if (!scene_pic_news(p, 0, r) && i >= 0) {
        return PIC_SLOT + i * SP_MAPS;
    }
    if (i < 0) {
        for (i = 0; i < MAX_PIC && s_pics[i].t[SP_COLOR].r != NULL; i++) {
        }
        if (i == MAX_PIC) {
            return -1;
        }
        p->stale = 1;
    }
    dx_list();
    same = s_pics[i].w == p->w && s_pics[i].h == p->h;
    for (k = 0; k < SP_MAPS; k++) {
        same &= (s_pics[i].t[k].r != NULL) == (p->px[k] != NULL);
    }
    if (!same) {
        D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1};
        D3D12_RESOURCE_DESC rd = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, (UINT64)p->w, (UINT)p->h, 1, (UINT16)p->levels, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, 0};

        if (s_pics[i].t[SP_COLOR].r != NULL) {
            dx_submit(); /* (its places in the heap are read by what is in flight) */
            dx_list();
        }
        for (k = 0; k < SP_MAPS; k++) {
            if (s_pics[i].t[k].r != NULL) {
                ID3D12Resource_Release(s_pics[i].t[k].r);
            }
            s_pics[i].t[k] = (Tex){NULL, D3D12_RESOURCE_STATE_COPY_DEST};
            if (p->px[k] != NULL && !OK(ID3D12Device_CreateCommittedResource(DXS.dev, &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&s_pics[i].t[k].r))) {
                s_pics[i].t[k].r = NULL;
            }
            dx_pic_slot(i * SP_MAPS + k, s_pics[i].t[k].r, p->levels);
        }
        s_pics[i].w = p->w, s_pics[i].h = p->h, p->stale = 1;
        if (s_pics[i].t[SP_COLOR].r == NULL) {
            p->tex[SP_COLOR] = 0;
            return -1;
        }
    }
    p->tex[SP_COLOR] = (unsigned)i + 1;
    for (k = 0; k < SP_MAPS; k++) {
        for (l = 0; s_pics[i].t[k].r != NULL && l < p->levels && scene_pic_news(p, l, r); l++) {
            D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
            UINT pitch = (UINT)((r[2] * 4 + 255) & ~255), off;
            UINT8 *up = dx_ring_alloc(pitch * (UINT)r[3], &off);
            int w = SDL_max(1, p->w >> l);

            for (y = 0; y < r[3]; y++) {
                SDL_memcpy(up + (size_t)y * pitch, scene_pic_level(p, k, l) + ((size_t)(r[1] + y) * w + r[0]) * 4, (size_t)r[2] * 4);
            }
            dx_trans(&s_pics[i].t[k], D3D12_RESOURCE_STATE_COPY_DEST); /* (after the ring, which may begin another list) */
            dst.pResource = s_pics[i].t[k].r, dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, dst.SubresourceIndex = (UINT)l;
            src.pResource = DXS.ring_res, src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, src.PlacedFootprint.Offset = off;
            src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM, src.PlacedFootprint.Footprint.Width = (UINT)r[2];
            src.PlacedFootprint.Footprint.Height = (UINT)r[3], src.PlacedFootprint.Footprint.Depth = 1, src.PlacedFootprint.Footprint.RowPitch = pitch;
            ID3D12GraphicsCommandList_CopyTextureRegion(DXS.list, &dst, (UINT)r[0], (UINT)r[1], 0, &src, NULL);
        }
        if (s_pics[i].t[k].r != NULL) {
            dx_trans(&s_pics[i].t[k], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }
    }
    scene_pic_sent(p);
    return PIC_SLOT + i * SP_MAPS;
}

int dx_scene_tex(const SceneDraw *d) {
    return d->pic != NULL ? scene_pic(d->pic) : dx_image_tex(*d->img, d->tex) ? S_COUNT + (int)*d->tex - 1 : -1;
}

int dx_props_pixel(const SDL_Surface *img, unsigned *tex, int dirty, const PropVtx *v, int n, int x1, int y1, int x2, int y2) {
    int s = DXS.scale, prev;
    UINT off, bytes = (UINT)(n * sizeof *v);
    UINT8 *p;
    D3D12_VERTEX_BUFFER_VIEW vb;
    D3D12_VIEWPORT vp = {0, 0, (float)(VRAM_W * s), (float)(VRAM_H * s), 0, 1};
    D3D12_RECT sc = {x1 * s, y1 * s, (x2 + 1) * s, (y2 + 1) * s};
    D3D12_CPU_DESCRIPTOR_HANDLE rtv, dsv;
    D3D12_GPU_DESCRIPTOR_HANDLE g;
    float k[10], jit = v->z >= PROP_FLAT_Z ? 0.0f : 2.0f; /* a 2D tile that moved with the 3D would part from the ones beside it */

    if (s == 0 || img == NULL || n <= 0 || !pixel_psos()) {
        return 0;
    }
    dx_flush(); /* what the game drew before goes under */
    if (!pixel_tex(img, tex, dirty)) {
        return 0;
    }
    dx_list();
    prev = dx_mark(C_3D);
    p = dx_ring_alloc(bytes, &off);
    SDL_memcpy(p, v, bytes);
    vb.BufferLocation = ID3D12Resource_GetGPUVirtualAddress(DXS.ring_res) + off, vb.SizeInBytes = bytes, vb.StrideInBytes = sizeof *v;
    k[0] = VRAM_W, k[1] = VRAM_H;
    k[2] = DXS.jit_px[0] * jit / (VRAM_W * s), k[3] = -DXS.jit_px[1] * jit / (VRAM_H * s);
    k[4] = DXS.fog[0], k[5] = DXS.fog[1], k[6] = DXS.fog[2], k[7] = DXS.fog_shown && DXS.zfar > 0 ? DXS.fog_amount : 0.0f;
    k[8] = DXS.zfar * DXS.fog_from, k[9] = DXS.zfar;
    rtv = dx_rtv_at(R_RT);
    dsv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.dsv_heap);
    g = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap);
    g.ptr += (UINT64)(S_COUNT + MAX_IMG + UI_DX_TEX + (int)*tex - 1) * DXS.srv_inc;
    dx_trans(&DXS.rt, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_OMSetRenderTargets(DXS.list, 1, &rtv, FALSE, &dsv);
    ID3D12GraphicsCommandList_RSSetViewports(DXS.list, 1, &vp);
    ID3D12GraphicsCommandList_RSSetScissorRects(DXS.list, 1, &sc);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(DXS.list, DXS.main_root);
    ID3D12GraphicsCommandList_SetPipelineState(DXS.list, s_pix_pso[g_depth ? 1 : 0]);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 0, g);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(DXS.list, 1, 10, k, 0);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(DXS.list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_IASetVertexBuffers(DXS.list, 0, 1, &vb);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, (UINT)n, 1, 0, 0);
    DXS.depth_used |= g_depth != 0;
    dx_mark(prev);
    return 1;
}
