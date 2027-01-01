/* The models the card draws from tables (platform/scene.h), in Direct3D 12: the tables are buffers of the card's own, a frame's bones and
   list are read from the ring, and the vertex shader finds all by the vertex's number. The pixels are the batch's (MAIN_HLSL), or an image's (scene_shader.c) */
#include "dx.h"

static const char *HEAD =
    "#define SCENE\n"
    "#define vec2 float2\n#define vec3 float3\n#define vec4 float4\n#define uvec2 uint2\n#define uvec4 uint4\n#define ivec4 int4\n#define mix lerp\n"
    "#define dFdx ddx\n#define dFdy ddy\n"
    "StructuredBuffer<uint4> points : register(t1);\n"
    "StructuredBuffer<uint4> polys : register(t2);\n"
    "StructuredBuffer<float4> rows : register(t3);\n"
    "StructuredBuffer<uint2> list : register(t4);\n"
    "Texture2D atlas : register(t5);\n"
    "Texture2D relief : register(t6);\n"
    "Texture2D shine : register(t7);\n"
    "Texture2D glow : register(t8);\n"
    "SamplerState smp : register(s0);\n"
    "SamplerState aniso : register(s1);\n"
    "cbuffer S : register(b1) { float4 s_place; int4 s_arg; float2 s_back; float2 s_look; };\n"
    "#define POINTS(i) points[i]\n"
    "#define POLYS(i) polys[i]\n"
    "#define ROWS(i) rows[i]\n"
    "#define LIST(i) list[i]\n"
    "float2 atlas_size() { float w, h; atlas.GetDimensions(w, h); return float2(w, h); }\n"
    "#define TEXTURE(p) atlas.Sample(smp, p)\n"
    "#define GRAD(p, dx, dy) atlas.SampleGrad(aniso, p, dx, dy)\n"
    "#define RELIEF(p, dx, dy) relief.SampleGrad(aniso, p, dx, dy)\n"
    "#define SHINE(p, dx, dy) shine.SampleGrad(aniso, p, dx, dy)\n"
    "#define GLOW(p, dx, dy) glow.SampleGrad(aniso, p, dx, dy)\n"
    "#define LOAD(p) atlas.Load(int3((int2)(p), 0))\n"
    "#define SIZE atlas_size()\n";

static const char *TAIL =
    "VO vs_scene(uint id : SV_VertexID) {\n"
    "    VO o;\n"
    "    float4 p; float z; float2 mv;\n"
    "    scene((int)id, p, o.uv, o.col, z, o.t, o.lim, o.md, mv, o.edge, o.nrm, o.view, o.at);\n"
    "    o.tw = uint4(0, 0, 0, 0); o.vw = z; o.deep = z > 0.0 ? 1u : 0u; o.mv = mv * scale;\n"
    "    o.p = float4(p.x + jit.x * p.w, -p.y + jit.y * p.w, p.z, p.w);\n" /* (clip y runs up) */
    "    return o;\n"
    "}\n"
    "float4 ps_img(VO i) : SV_Target {\n"
    "    float4 c = image(i.uv, i.col, i.edge, i.nrm, i.view, i.at, i.md);\n"
    "    if (c.a == 0.0) discard;\n"
    "    float3 r = c.rgb;\n"
    "    if (fog.a > 0.0) r = lerp(r, fog.rgb / 31.0, fog.a * smoothstep(fogz.x, fogz.y, i.vw));\n"
    "    return float4(r, 1.0);\n"
    "}\n"
    "PM psm_img(VO i) {\n"
    "    PM o;\n"
    "    o.c = ps_img(i);\n"
    "    o.m = float4(i.mv, 0.0, 0.0);\n"
    "    return o;\n"
    "}\n";

enum { P_OPAQUE, P_BLEND, P_SHADOW = P_BLEND + 4, P_WIRE, P_IMAGE, P_IMAGE_BLEND, P_N = P_IMAGE_BLEND + 4 };
static ID3D12RootSignature *s_root;
static ID3D12PipelineState *s_pso[P_N];
static int s_ok;
static struct { ID3D12Resource *r; UINT64 cap; } s_buf[2]; /* the points, the polygons */
static int s_npoint, s_npoly;
static unsigned s_tables, s_serial, s_lists, s_blist;
static UINT s_rows, s_list; /* in the ring */

static ID3D12PipelineState *pso(int k, ID3DBlob *vs, ID3DBlob *ps) {
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {0};
    D3D12_RENDER_TARGET_BLEND_DESC *b = &d.BlendState.RenderTarget[0];
    ID3D12PipelineState *p = NULL;
    int two = DXS.data_motion && k != P_SHADOW;

    d.pRootSignature = s_root;
    d.VS.pShaderBytecode = ID3D10Blob_GetBufferPointer(vs), d.VS.BytecodeLength = ID3D10Blob_GetBufferSize(vs);
    d.PS.pShaderBytecode = ID3D10Blob_GetBufferPointer(ps), d.PS.BytecodeLength = ID3D10Blob_GetBufferSize(ps);
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE, d.RasterizerState.DepthClipEnable = TRUE;
    dx_blend_of(b, k >= P_BLEND && k < P_SHADOW ? k - P_BLEND : k >= P_IMAGE_BLEND ? k - P_IMAGE_BLEND : -1);
    if (k == P_SHADOW) { /* as dx_mask_pso: the largest of what overlaps */
        b->BlendEnable = TRUE, b->SrcBlend = b->DestBlend = b->SrcBlendAlpha = b->DestBlendAlpha = D3D12_BLEND_ONE, b->BlendOp = b->BlendOpAlpha = D3D12_BLEND_OP_MAX;
    }
    if (two) {
        d.BlendState.IndependentBlendEnable = TRUE;
        d.BlendState.RenderTarget[1].RenderTargetWriteMask = k == P_OPAQUE || k == P_IMAGE ? D3D12_COLOR_WRITE_ENABLE_ALL : 0;
    }
    d.DepthStencilState.DepthEnable = k != P_SHADOW && k != P_WIRE;
    d.DepthStencilState.DepthWriteMask = k == P_OPAQUE || k == P_IMAGE ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    d.SampleMask = 0xFFFFFFFFu, d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = two ? 2 : 1, d.RTVFormats[0] = k == P_SHADOW ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    d.RTVFormats[1] = two ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_UNKNOWN;
    d.DSVFormat = DXGI_FORMAT_D32_FLOAT, d.SampleDesc.Count = 1;
    if (!OK(ID3D12Device_CreateGraphicsPipelineState(DXS.dev, &d, &IID_ID3D12PipelineState, (void **)&p))) {
        SDL_Log("d3d12: the models' pipeline %d", k);
    }
    return p;
}

/* All it needs, made at start */
void dx_scene_warm(void) {
    D3D12_DESCRIPTOR_RANGE range[3] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0}, {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 5, 0, 0}, {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, SP_MAPS - 1, 6, 0, 0}};
    D3D12_ROOT_PARAMETER rp[9] = {0};
    D3D12_STATIC_SAMPLER_DESC ss[2] = {{0}};
    D3D12_ROOT_SIGNATURE_DESC rsd = {0};
    ID3DBlob *vs = NULL, *ps = NULL, *pi = NULL, *pm = NULL; /* PS: without the motion, for the shadows */
    char *src = NULL;
    int i;

    for (i = 0; i < 2; i++) {
        rp[2 * i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, rp[2 * i].DescriptorTable.NumDescriptorRanges = 1;
        rp[2 * i].DescriptorTable.pDescriptorRanges = &range[i], rp[2 * i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        rp[2 * i + 1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, rp[2 * i + 1].Constants.ShaderRegister = (UINT)i;
        rp[2 * i + 1].Constants.Num32BitValues = i == 0 ? 16 : 12, rp[2 * i + 1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
    for (i = 4; i < 8; i++) {
        rp[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV, rp[i].Descriptor.ShaderRegister = (UINT)i - 3, rp[i].ShaderVisibility = i == 6 ? D3D12_SHADER_VISIBILITY_ALL : D3D12_SHADER_VISIBILITY_VERTEX; /* (the rows: the pixels' light) */
    }
    rp[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, rp[8].DescriptorTable.NumDescriptorRanges = 1; /* a picture's other maps */
    rp[8].DescriptorTable.pDescriptorRanges = &range[2], rp[8].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    for (i = 0; i < MAX_PIC * SP_MAPS; i++) {
        dx_pic_slot(i, NULL, 1);
    }
    for (i = 0; i < 2; i++) {
        ss[i].Filter = i == 0 ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_ANISOTROPIC, ss[i].MaxAnisotropy = 8, ss[i].ShaderRegister = (UINT)i;
        ss[i].AddressU = ss[i].AddressV = ss[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        ss[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL, ss[i].MaxLOD = D3D12_FLOAT32_MAX;
    }
    rsd.NumParameters = 9, rsd.pParameters = rp, rsd.NumStaticSamplers = 2, rsd.pStaticSamplers = ss;
    if ((s_root = dx_root(&rsd)) != NULL && SDL_asprintf(&src, "%s%s%s%s%s%s", HEAD, SCENE_COMMON, MAIN_HLSL, SCENE_BODY, SCENE_PIXEL, TAIL) > 0 && dx_compile(src, "vs_scene", "vs_5_0", &vs) &&
        dx_compile(src, DXS.data_motion ? "psm_img" : "ps_img", "ps_5_0", &pi) && dx_compile(src, "ps", "ps_5_0", &ps) && (!DXS.data_motion || dx_compile(src, "psm", "ps_5_0", &pm))) {
        s_ok = 1;
        for (i = 0; i < P_N; i++) {
            s_pso[i] = pso(i, vs, i >= P_IMAGE ? pi : i == P_SHADOW || pm == NULL ? ps : pm);
            s_ok &= s_pso[i] != NULL;
        }
    }
    if (!s_ok) {
        SDL_Log("d3d12: the models are drawn the other way");
    }
    SDL_free(src);
    dx_unblob(&vs), dx_unblob(&pi), dx_unblob(&ps), dx_unblob(&pm);
}

int dx_scene_ready(void) {
    return s_ok;
}

static int table(int i, const void *p, UINT bytes) {
    UINT off;
    UINT8 *up = dx_ring_alloc(bytes, &off);

    SDL_memcpy(up, p, bytes);
    if (s_buf[i].cap < bytes) {
        if (s_buf[i].r != NULL) {
            dx_release_later(s_buf[i].r);
        }
        s_buf[i].cap = (UINT64)bytes * 2;
        if ((s_buf[i].r = dx_buffer(D3D12_HEAP_TYPE_DEFAULT, s_buf[i].cap, D3D12_RESOURCE_STATE_COMMON, NULL)) == NULL) {
            s_buf[i].cap = 0;
            return 0;
        }
    } else if (s_blist == DXS.lists) { /* (in another list it is COMMON again, and a copy takes it from there) */
        dx_barrier(s_buf[i].r, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    }
    ID3D12GraphicsCommandList_CopyBufferRegion(DXS.list, s_buf[i].r, 0, DXS.ring_res, off, bytes);
    dx_barrier(s_buf[i].r, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    return 1;
}

void dx_scene(const SceneData *data, const SceneDraw *d) {
    static const float half[4] = {0.5f, 0.5f, 0.5f, 0.5f}, quarter[4] = {0.25f, 0.25f, 0.25f, 0.25f};
    int s = DXS.scale, slot = S_VRAM, prev, jit = d->kind == SD_BLEND || (d->kind == SD_OPAQUE && d->table != 0); /* (not a model of the field's: what is around it is 2D) */
    D3D12_VIEWPORT vp = {0, 0, (float)(VRAM_W * s), (float)(VRAM_H * s), 0, 1};
    D3D12_RECT sc = {d->clip[0] * s, d->clip[1] * s, (d->clip[2] + 1) * s, (d->clip[3] + 1) * s};
    D3D12_GPU_DESCRIPTOR_HANDLE g = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap), a = g;
    D3D12_GPU_VIRTUAL_ADDRESS ring;
    Consts k = {{VRAM_W, VRAM_H}, {0, 0}, {0, 0, 0, 0}, {0, 0}, (float)s, 1, 0, g_true_color, g_smooth_3d, 1};
    struct { float place[4]; int arg[4]; float back[2], look[2]; } v = {{0}, {d->first, d->kind, d->dither, scene_arg(d)}, {d->k, d->was}, {0, SDL_max(0.4f, 1.0f / (float)SDL_max(s, 1))}};

    if (s == 0 || !s_ok || d->n <= 0 || sc.right <= sc.left || sc.bottom <= sc.top || DXS.depth.r == NULL || (d->kind == SD_SHADOW && DXS.mask.r == NULL)) {
        return;
    }
    dx_flush();
    dx_list();
    if ((d->img != NULL || d->pic != NULL) && (slot = dx_scene_tex(d)) < 0) {
        return;
    }
    dx_upload_blocks(d->need);
    /* the ring: a list that starts over in the middle would leave behind what was put in it, so all is there before anything is set */
    dx_list();
    if (s_tables != data->tables || s_npoint != data->npoint || s_npoly != data->npoly) {
        /* ponytail: the tables whole each time they grow, a few MB as a fight or a technique loads; only what is new if one ever weighs */
        if (!table(0, data->point, (UINT)data->npoint * sizeof *data->point) || !table(1, data->poly, (UINT)data->npoly * sizeof *data->poly)) {
            return;
        }
        s_tables = data->tables, s_npoint = data->npoint, s_npoly = data->npoly, s_blist = DXS.lists;
    }
    if (s_serial != data->serial || s_lists != DXS.lists) {
        UINT rows = (UINT)data->nrow * sizeof *data->row;
        UINT8 *p = dx_ring_alloc(rows + (UINT)data->nlist * sizeof *data->list, &s_rows);

        SDL_memcpy(p, data->row, rows);
        SDL_memcpy(p + rows, data->list, (size_t)data->nlist * sizeof *data->list);
        s_list = s_rows + rows, s_serial = data->serial, s_lists = DXS.lists;
    }
    prev = dx_mark(d->kind == SD_SHADOW ? C_MASK : C_3D);
    SDL_memcpy(v.place, d->place, sizeof v.place);
    v.look[0] = d->pic != NULL ? (d->pic->sharp ? 3.0f : 2.0f) : d->img != NULL ? 1.0f : 0.0f;
    if (DXS.do_f3 && DXS.p_h > 0 && DXS.f3_h > DXS.p_h) {
        k.grad = (float)DXS.p_h / (float)DXS.f3_h;
    }
    k.jit[0] = (float)jit * DXS.jit_px[0] * 2.0f / (float)(VRAM_W * s), k.jit[1] = -(float)jit * DXS.jit_px[1] * 2.0f / (float)(VRAM_H * s);
    k.fog[0] = DXS.fog[0], k.fog[1] = DXS.fog[1], k.fog[2] = DXS.fog[2], k.fog[3] = DXS.fog_shown && DXS.zfar > 0 ? DXS.fog_amount : 0.0f;
    k.fogz[0] = DXS.zfar * DXS.fog_from, k.fogz[1] = DXS.zfar;
    k.pass = d->kind == SD_OPAQUE ? 1 : d->kind == SD_WIRE ? 0 : 2;
    dx_trans(&DXS.vram, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (d->kind == SD_SHADOW) {
        D3D12_CPU_DESCRIPTOR_HANDLE m = dx_rtv_at(R_MASK), dsv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.dsv_heap);

        dx_trans(&DXS.mask, D3D12_RESOURCE_STATE_RENDER_TARGET);
        ID3D12GraphicsCommandList_OMSetRenderTargets(DXS.list, 1, &m, FALSE, &dsv);
    } else {
        dx_targets(d->kind == SD_OPAQUE && d->table != 0, d->clip);
    }
    ID3D12GraphicsCommandList_RSSetViewports(DXS.list, 1, &vp);
    ID3D12GraphicsCommandList_RSSetScissorRects(DXS.list, 1, &sc);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(DXS.list, s_root);
    ID3D12GraphicsCommandList_SetPipelineState(DXS.list, s_pso[d->kind == SD_SHADOW ? P_SHADOW : d->kind == SD_WIRE ? P_WIRE : d->kind == SD_BLEND ? (slot != S_VRAM ? P_IMAGE_BLEND : P_BLEND) + d->semi : slot != S_VRAM ? P_IMAGE : P_OPAQUE]);
    ID3D12GraphicsCommandList_OMSetBlendFactor(DXS.list, d->semi == 0 ? half : quarter);
    g.ptr += (UINT64)S_VRAM * DXS.srv_inc, a.ptr += (UINT64)slot * DXS.srv_inc;
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 0, g);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(DXS.list, 1, 16, &k, 0);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 2, a);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(DXS.list, 3, 12, &v, 0);
    a = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap), a.ptr += (UINT64)((d->pic != NULL ? slot : PIC_SLOT) + 1) * DXS.srv_inc;
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 8, a);
    ring = ID3D12Resource_GetGPUVirtualAddress(DXS.ring_res);
    ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(DXS.list, 4, ID3D12Resource_GetGPUVirtualAddress(s_buf[0].r));
    ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(DXS.list, 5, ID3D12Resource_GetGPUVirtualAddress(s_buf[1].r));
    ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(DXS.list, 6, ring + s_rows);
    ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(DXS.list, 7, ring + s_list);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(DXS.list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, (UINT)d->n * 6, 1, 0, 0);
    dx_mark(prev);
    if (d->kind == SD_OPAQUE) {
        DXS.depth_used = 1;
        if (slot == S_VRAM) {
            DXS.zframe = SDL_max(DXS.zframe, d->zfar);
        }
    } else if (d->kind == SD_SHADOW && d->box[0] < d->box[2] && d->box[1] < d->box[3]) {
        DXS.mask_box[0] = SDL_min(DXS.mask_box[0], d->box[0]), DXS.mask_box[1] = SDL_min(DXS.mask_box[1], d->box[1]);
        DXS.mask_box[2] = SDL_max(DXS.mask_box[2], d->box[2]), DXS.mask_box[3] = SDL_max(DXS.mask_box[3], d->box[3]);
    }
}
