/* The Direct3D 12 renderer's props: the stage's billboards, meshes, particles and leaves, and the field's 3D models
   (gl/images.c and gl/shaders.c's PROP_* and PINST_VS are the same drawing in OpenGL) */
#include "dx.h"

/* A draw's constants, as PROPS_HLSL's cbuffer lays them out */
typedef struct {
    float size[2], jit[2], fog[4], fogz[2], usedepth, usefd;
    float cam[3][4], camp[4], clk[4], wnd[2], mmesh[2];
    float pc[4], pa[4], pb[4], ptint[4];
    float clearz, pad[3];
} PropK;

static const char *PROPS_HLSL =
    "Texture2D tx : register(t0);\n"
    "Texture2D<float> sdepth : register(t1);\n" /* the stage's depth: what hides a prop */
    "Texture2D<float> fdepth : register(t2);\n" /* the fighters' depth: a blade under one is trodden down */
    "SamplerState smp : register(s0);\n"
    "cbuffer K : register(b0) {\n"
    "    float2 size; float2 jit; float4 fog; float2 fogz; float usedepth; float usefd;\n"
    "    float4 cam0, cam1, cam2;\n"          /* the world to the view: a row, its offset */
    "    float4 camp;\n"                      /* focal length, screen offset x, y, the wide screen's 0.75 or 1 */
    "    float4 clk;\n"                       /* the frame clock, brightness, the drawing offset */
    "    float2 wnd; float2 mmesh;\n"         /* the billboards' wind; the mesh's lowest y and height */
    "    float4 pc, pa, pb, ptint;\n"         /* centre, radius; top, fall, wind, above; sizes, floor, count; tint, fog */
    "    float clearz;\n"
    "};\n"
    "struct VO { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 col : TEXCOORD1; float vz : TEXCOORD2; };\n"
    "static const uint TRI[6] = {0, 1, 2, 1, 3, 2};\n"
    "static const uint TRD[6] = {0, 1, 2, 0, 2, 3};\n"
    "static const float3 PAL[10] = {float3(58, 102, 34), float3(92, 140, 52), float3(74, 118, 38), float3(120, 156, 62),\n"
    "    float3(110, 120, 40), float3(150, 160, 70), float3(128, 86, 36), float3(170, 124, 60), float3(96, 70, 34), float3(136, 104, 52)};\n"
    "VO kill() { VO o; o.p = float4(2.0, 2.0, 2.0, 1.0); o.uv = 0.0; o.col = 0.0; o.vz = 1.0; return o; }\n"
    /* a place on the screen (VRAM pixels, view depth) to the clip space: the depth as MAIN_HLSL, so the two compare */
    "VO at(float3 s, float2 tc, float4 c) {\n"
    "    VO o;\n"
    "    o.p = float4(s.x / size.x * 2.0 - 1.0, 1.0 - s.y / size.y * 2.0, clamp(1.0 - 64.0 / s.z, 0.0, 1.0), 1.0) * s.z;\n"
    "    o.p.xy += jit * o.p.w;\n"
    "    o.uv = tc; o.col = c; o.vz = s.z;\n"
    "    return o;\n"
    "}\n"
    "VO put(float3 s, float2 tc, float4 c) { s.xy += clk.zw; return at(s, tc, c); }\n"
    "float3 view(float3 p) { float4 q = float4(p, 1.0); return float3(dot(cam0, q), dot(cam1, q), dot(cam2, q)); }\n"
    "bool project(float3 p, out float3 s) {\n"
    "    float3 v = view(p);\n"
    "    s = float3(0.0, 0.0, 1.0);\n"
    "    if (v.z <= camp.x * 0.5) return false;\n"
    "    s = float3(camp.x * v.x / v.z * camp.w + camp.y, camp.x * v.y / v.z + camp.z, v.z);\n"
    "    return true;\n"
    "}\n"
    "uint hsh(uint x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }\n"
    "float rnd(uint x) { return float(hsh(x) >> 8) / 16777216.0; }\n"
    "float2 windat(float t, float w) {\n" /* stagefx.c's wind_at */
    "    float gust = 0.6 + 0.4 * sin(t * 0.011) * sin(t * 0.0037 + 1.0);\n"
    "    float dir = 0.6 + 0.5 * sin(t * 0.0013);\n"
    "    return float2(cos(dir), sin(dir)) * 18.0 * w * gust;\n"
    "}\n"
    /* 0-1: how much a fighter stands on, or is covered by, the blade from S0 (its foot) to S1 (its tip); hw: its half width, pixels */
    "float trodden(float3 s0, float3 s1, float hw) {\n"
    "    if (usefd == 0.0) return 0.0;\n"
    "    float2 dim; fdepth.GetDimensions(dim.x, dim.y);\n"
    "    float2 k = dim / size, a = s0.xy + clk.zw, b = s1.xy + clk.zw;\n"
    "    float r = max(hw, 3.0), sum = 0.0;\n"
    "    for (int j = 0; j < 7; j++) {\n"
    "        float2 p = j < 5 ? lerp(a, b, float(j) * 0.25) : lerp(a, b, 0.5) + float2(j == 5 ? -r : r, 0.0);\n"
    "        float f = fdepth.Load(int3(int2(p * k), 0));\n"
    "        if (f < 1.0) sum += 1.0 - smoothstep(clearz * 0.4, clearz, abs(64.0 / (1.0 - f) - s0.z));\n"
    "    }\n"
    "    return min(sum / 3.0, 1.0);\n"
    "}\n"

    /* triangles already on the screen (PropVtx) */
    "VO vs_tri(float3 p : POSITION, float2 uv : TEXCOORD0, float4 col : COLOR) { return at(p, uv, col); }\n"

    /* a billboard (PInst) */
    "VO vs_inst(uint vid : SV_VertexID, float3 ipos : POSITION, float4 idim : TEXCOORD0, float ifixed : TEXCOORD1, float4 icol : COLOR) {\n"
    "    uint c = TRI[vid % 6];\n"
    "    float w = idim.x, h = idim.y;\n"
    "    float3 base = float3(ipos.x, -ipos.y, ipos.z), top = float3(base.x, base.y - h, base.z), s0, s1;\n"
    "    float4 cc = float4(saturate(icol.rgb * clk.y), icol.a);\n"
    "    float2 tc = float2(float(c & 1), float(c >> 1));\n"
    "    if (idim.z > 0.0) {\n" /* the tip leans and swings in the wind */
    "        float move = 0.5 + sin(clk.x * 0.042 + (base.x + base.z) * 0.0004);\n"
    "        top.xz += wnd / 18.0 * idim.z * h * 0.3 * move;\n"
    "    }\n"
    "    if (ifixed < 0.5) {\n"
    "        bool ok0 = project(base, s0), ok1 = project(top, s1);\n"
    "        if (!ok0 || !ok1) return kill();\n"
    "        float hw = w * 0.5 * (camp.x / s0.z) * camp.w, press = trodden(s0, s1, hw);\n"
    "        if (press > 0.0) {\n" /* flattened to a sixth under or before a foot */
    "            h *= 1.0 - 0.85 * press, top = base + (top - base) * (1.0 - 0.85 * press);\n"
    "            if (!project(top, s1)) return kill();\n"
    "        }\n"
    "        float full = h * (camp.x / s0.z);\n"
    "        if (s0.y - s1.y < full * 0.6) s1.y = s0.y - full * 0.6;\n" /* from above it keeps 60% of its height */
    "        float r = s0.z / s1.z, side = (c & 1) == 1 ? 1.0 : -1.0;\n"
    "        if (c < 2) return put(float3(s1.x + side * hw * r, s1.y, s1.z), tc, cc);\n"
    "        return put(float3(s0.x + side * hw, s0.y, s0.z), tc, cc);\n"
    "    }\n"
    "    float a = idim.w * 0.017453293, rx = cos(a) * w * 0.5, rz = sin(a) * w * 0.5;\n" /* flat in the world, turned about the vertical */
    "    float3 mine = float3(0.0, 0.0, 1.0);\n"
    "    bool all4 = true;\n"
    "    for (uint j = 0; j < 4; j++) {\n"
    "        float side = (j & 1) == 1 ? 1.0 : -1.0;\n"
    "        float3 pw = float3(base.x + rx * side, base.y, base.z + rz * side), s;\n"
    "        if (j < 2) pw += float3(top.x - base.x, -h, top.z - base.z);\n"
    "        if (!project(pw, s)) all4 = false;\n"
    "        if (j == c) mine = s;\n"
    "    }\n"
    "    if (!all4) return kill();\n"
    "    return put(mine, tc, cc);\n"
    "}\n"

    /* an emitter's particle (LEAF false) or a leaf of the stage's: worked out from its number */
    "VO part(uint vid, uint i, bool leaf) {\n"
    "    uint k = vid % 6, c;\n"
    "    if (float(i) >= pb.w) return kill();\n"
    "    float vfall = pa.y * (5.0 + rnd(i * 7u + 1u) * 6.0) * 0.89;\n" /* the average of its fall's slowing at the swing's ends */
    "    float L = max((pa.x + pa.w * 0.5 - pb.z) / vfall, 1.0);\n"
    "    float ph = clk.x + rnd(i * 7u + 2u) * L, cyc = floor(ph / L), age = ph - cyc * L;\n"
    "    uint hs = i * 7919u + uint(cyc) * 104729u + 13u;\n"
    "    float a0 = rnd(hs) * 6.2831853, r = sqrt(rnd(hs + 1u)) * pc.w;\n"
    "    float psize = pb.x + rnd(hs + 2u) * (pb.y - pb.x), phase = rnd(hs + 3u) * 6.2831853;\n"
    "    float spin = (rnd(hs + 4u) - 0.5) * 0.12, ang = rnd(hs + 5u) * 6.2831853 + spin * age;\n"
    "    float ts = clk.x - age;\n"
    "    float2 w0 = windat(clk.x - age * 0.5, pa.z), ws = windat(ts, pa.z) * 120.0;\n" /* the wind it was carried by, and upwind of where it came in */
    "    float dx = w0.x * age + 9.0 / 0.045 * (cos(0.045 * ts + phase) - cos(0.045 * clk.x + phase));\n"
    "    float dz = w0.y * age + 6.0 / 0.037 * (sin(0.037 * clk.x + phase) - sin(0.037 * ts + phase));\n"
    "    float3 wp = float3(pc.x + cos(a0) * r - ws.x + dx, -(pc.y + pa.x + pa.w * 0.5 - vfall * age), pc.z + sin(a0) * r - ws.y + dz), s;\n"
    "    if (!project(wp, s)) return kill();\n"
    "    float hp = psize * (camp.x / s.z) * 0.5;\n"
    "    if (hp < 0.35) return kill();\n"
    "    float flip = 0.25 + 0.75 * abs(cos(clk.x * 0.06 + phase * 2.0)), cs = cos(ang), sn = sin(ang), lx, ly;\n"
    "    float4 cc;\n"
    "    if (!leaf) {\n"
    "        c = TRI[k];\n"
    "        lx = ((c & 1) == 1 ? 0.5 : -0.5) * flip * 2.0, ly = c < 2 ? -1.0 : 1.0;\n"
    "        cc = float4(saturate(ptint.rgb * clk.y), ptint.a);\n"
    "    } else {\n" /* a diamond along its length, narrow across, one side lit */
    "        c = TRD[k];\n"
    "        lx = (c == 1 ? 0.45 : c == 3 ? -0.45 : 0.0) * flip, ly = c == 0 ? -1.0 : c == 2 ? 1.0 : 0.0;\n"
    "        uint sh = uint(rnd(hs + 6u) * 5.0) % 5;\n"
    "        cc = float4(saturate(PAL[sh * 2 + (c == 1 ? 1 : 0)] / 255.0 * clk.y), 1.0);\n"
    "    }\n"
    "    s.x += (lx * cs - ly * sn) * hp * camp.w;\n"
    "    s.y += (lx * sn + ly * cs) * hp;\n"
    "    return put(s, leaf ? float2(0.5, 0.5) : float2(float(c & 1), float(c >> 1)), cc);\n"
    "}\n"
    "VO vs_part(uint vid : SV_VertexID, uint i : SV_InstanceID) { return part(vid, i, false); }\n"
    "VO vs_leaf(uint vid : SV_VertexID, uint i : SV_InstanceID) { return part(vid, i, true); }\n"

    /* a mesh's vertex, of an instance (PModel) */
    "VO vs_model(float3 ipos : POSITION, float2 uv : TEXCOORD0, float3 vnrm : NORMAL, float4 mi0 : TEXCOORD1, float4 mi1 : TEXCOORD2, float4 mi2 : TEXCOORD3) {\n"
    "    VO o;\n"
    "    float sc = mi0.w, a = mi1.x * 0.017453293, ca = cos(a), sa = sin(a), height = mmesh.y * sc;\n"
    "    float lx = ipos.x * sc, ly = (ipos.y - mmesh.x) * sc, lz = ipos.z * sc, rel = saturate(ly / height);\n"
    "    float move = 0.5 + sin(clk.x * 0.042 + (mi0.x + mi0.z) * 0.0004), bend = mi1.y / 18.0 * height * 0.3 * move;\n"
    "    float2 wd = wnd * (bend * rel * rel);\n"
    "    float3 v = view(float3(mi0.x + lx * ca + lz * sa + wd.x, -(mi0.y + ly), mi0.z - lx * sa + lz * ca + wd.y));\n"
    "    float nx = vnrm.x * ca + vnrm.z * sa, nz = -vnrm.x * sa + vnrm.z * ca;\n"
    "    float shade = 0.55 + 0.45 * max((nx * 0.35 + vnrm.y * 0.8 + nz * 0.45) / 0.98, 0.0);\n" /* from above and a side */
    "    o.col = float4(saturate(mi2.rgb * clk.y * shade), mi1.z);\n"
    "    o.uv = uv; o.vz = v.z;\n"
    /* put() and project() in clip space: linear in the view's x, y, z, so the card clips what is behind the camera */
    "    float2 off = camp.yz + clk.zw;\n"
    "    float2 ndc = float2(camp.x * v.x * camp.w, camp.x * v.y) * 2.0 / size + (off * 2.0 / size - 1.0) * v.z;\n"
    "    o.p = float4(ndc.x, -ndc.y, v.z - 64.0, v.z);\n" /* z: (1 - 64 / z) * z, as at()'s */
    "    o.p.xy += jit * o.p.w;\n"
    "    return o;\n"
    "}\n"

    "float4 ps(VO i) : SV_Target {\n"
    "    float4 t = tx.Sample(smp, i.uv);\n" /* premultiplied */
    "    if (t.a < 0.5) discard;\n"
    "    if (usedepth > 0.0 && i.p.z > sdepth.Load(int3(int2(i.p.xy), 0)) + 0.0001) discard;\n"
    "    float3 c = t.rgb / t.a * i.col.rgb;\n"
    "    if (fog.a > 0.0) c = lerp(c, fog.rgb / 31.0, fog.a * i.col.a * smoothstep(fogz.x, fogz.y, i.vz));\n"
    "    return float4(c, 1.0);\n"
    "}\n";

enum { V_TRI, V_INST, V_PART, V_LEAF, V_MODEL, V_N };
static ID3D12RootSignature *s_root;
static ID3D12PipelineState *s_pso[V_N][2]; /* without and with the depth */
static int s_tried;
static ID3D12Resource *s_buf[1024]; /* the tables and meshes kept on the card: a handle is its place here + 1 */
static UINT s_bufsize[1024];

/* The pipelines, all made the first time any is wanted (a stage's list is loaded then, not in the middle of a fight) */
static int props_psos(void) {
#define E(name, i, fmt, slot, off, per) {name, i, fmt, slot, off, per ? D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA : D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, per}
    static const D3D12_INPUT_ELEMENT_DESC TRI[3] = {
        E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(PropVtx, x), 0), E("TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(PropVtx, u), 0),
        E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(PropVtx, r), 0)};
    static const D3D12_INPUT_ELEMENT_DESC INST[4] = {
        E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(PInst, pos), 1), E("TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(PInst, w), 1),
        E("TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, offsetof(PInst, fixed), 1), E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(PInst, c), 1)};
    static const D3D12_INPUT_ELEMENT_DESC MODEL[6] = {
        E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, 0), E("TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, 0), E("NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 20, 0),
        E("TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(PModel, pos), 1), E("TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(PModel, rot), 1),
        E("TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(PModel, tint), 1)};
#undef E
    static const struct {
        const char *entry;
        const D3D12_INPUT_ELEMENT_DESC *layout;
        UINT n;
    } V[V_N] = {{"vs_tri", TRI, 3}, {"vs_inst", INST, 4}, {"vs_part", NULL, 0}, {"vs_leaf", NULL, 0}, {"vs_model", MODEL, 6}};
    D3D12_DESCRIPTOR_RANGE range[2] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0}, {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 1, 0, 0}};
    D3D12_ROOT_PARAMETER rp[3] = {0};
    D3D12_STATIC_SAMPLER_DESC ss = {0};
    D3D12_ROOT_SIGNATURE_DESC rsd = {0};
    ID3DBlob *ps = NULL;
    int i, depth;

    if (s_tried) {
        return s_root != NULL;
    }
    s_tried = 1;
    for (i = 0; i < 2; i++) {
        rp[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, rp[i].DescriptorTable.NumDescriptorRanges = 1;
        rp[i].DescriptorTable.pDescriptorRanges = &range[i], rp[i].ShaderVisibility = i == 0 ? D3D12_SHADER_VISIBILITY_PIXEL : D3D12_SHADER_VISIBILITY_ALL;
    }
    rp[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV, rp[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    ss.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR, ss.AddressU = ss.AddressV = ss.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    ss.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL, ss.MaxLOD = D3D12_FLOAT32_MAX;
    rsd.NumParameters = 3, rsd.pParameters = rp, rsd.NumStaticSamplers = 1, rsd.pStaticSamplers = &ss;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    s_root = dx_root(&rsd);
    if (s_root == NULL || !dx_compile(PROPS_HLSL, "ps", "ps_5_0", &ps)) {
        s_root = NULL;
        return 0;
    }
    for (i = 0; i < V_N; i++) {
        ID3DBlob *vs = NULL;

        if (!dx_compile(PROPS_HLSL, V[i].entry, "vs_5_0", &vs)) {
            continue; /* that kind is left out */
        }
        for (depth = 0; depth < 2; depth++) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {0};

            d.pRootSignature = s_root;
            d.VS.pShaderBytecode = ID3D10Blob_GetBufferPointer(vs), d.VS.BytecodeLength = ID3D10Blob_GetBufferSize(vs);
            d.PS.pShaderBytecode = ID3D10Blob_GetBufferPointer(ps), d.PS.BytecodeLength = ID3D10Blob_GetBufferSize(ps);
            d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE, d.RasterizerState.DepthClipEnable = TRUE;
            d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            d.DepthStencilState.DepthEnable = depth, d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
            d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
            d.InputLayout.pInputElementDescs = V[i].layout, d.InputLayout.NumElements = V[i].n;
            d.SampleMask = 0xFFFFFFFFu, d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.NumRenderTargets = 1, d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM, d.DSVFormat = DXGI_FORMAT_D32_FLOAT, d.SampleDesc.Count = 1;
            if (!OK(ID3D12Device_CreateGraphicsPipelineState(DXS.dev, &d, &IID_ID3D12PipelineState, (void **)&s_pso[i][depth]))) {
                SDL_Log("d3d12: the props' pipeline %s", V[i].entry);
            }
        }
        dx_unblob(&vs);
    }
    dx_unblob(&ps);
    return 1;
}

/* What every kind of prop sets: the targets, the image, the depths, the fog, K's common part. The vertex buffers and the draw
   are the caller's. FOGO: NULL for the battle's fog, else {r, g, b, amount, start} */
static int props_begin(int kind, PropK *k, const SDL_Surface *img, unsigned *tex, int x1, int y1, int x2, int y2, const float *fogo, int *prev) {
    int s = DXS.scale, fight;
    float zf = DXS.zfar > 0 ? DXS.zfar : 24000.0f;
    UINT off;
    UINT8 *p;
    D3D12_VIEWPORT vp = {0, 0, (float)(VRAM_W * s), (float)(VRAM_H * s), 0, 1};
    D3D12_RECT sc = {x1 * s, y1 * s, (x2 + 1) * s, (y2 + 1) * s};
    D3D12_CPU_DESCRIPTOR_HANDLE rtv, dsv;
    D3D12_GPU_DESCRIPTOR_HANDLE g0, g1;

    if (s == 0 || img == NULL || x2 < x1 || y2 < y1 || !props_psos() || s_pso[kind][g_depth != 0] == NULL) {
        return 0;
    }
    dx_flush(); /* what the game drew before goes under */
    if (!dx_image_tex(img, tex)) {
        return 0;
    }
    fight = g_depth && gte_in_battle(); /* (a field's models: not by the last battle's) */
    k->size[0] = VRAM_W, k->size[1] = VRAM_H;
    k->jit[0] = DXS.jit_px[0] * 2.0f / (VRAM_W * s), k->jit[1] = -DXS.jit_px[1] * 2.0f / (VRAM_H * s);
    k->usedepth = fight && DXS.sd_valid, k->usefd = fight && DXS.fd_valid, k->clearz = PROP_CLEAR;
    if (fogo != NULL) { /* the list's own fog: colour 0-255, how much, where it starts (0-1 of the far side) */
        k->fog[0] = fogo[0] / 255.0f * 31.0f, k->fog[1] = fogo[1] / 255.0f * 31.0f, k->fog[2] = fogo[2] / 255.0f * 31.0f, k->fog[3] = fogo[3];
        k->fogz[0] = zf * fogo[4], k->fogz[1] = zf;
    } else {
        k->fog[0] = DXS.fog[0], k->fog[1] = DXS.fog[1], k->fog[2] = DXS.fog[2], k->fog[3] = DXS.fog_shown && DXS.zfar > 0 ? DXS.fog_amount : 0.0f;
        k->fogz[0] = DXS.zfar * DXS.fog_from, k->fogz[1] = DXS.zfar;
    }
    dx_list();
    p = dx_ring_alloc(sizeof *k, &off); /* (first: a full ring starts a new list, without what is set below) */
    SDL_memcpy(p, k, sizeof *k);
    *prev = dx_mark(C_3D);
    rtv = dx_rtv_at(R_RT);
    dsv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(DXS.dsv_heap);
    g0 = g1 = ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(DXS.srv_heap);
    g0.ptr += (UINT64)(S_COUNT + (int)*tex - 1) * DXS.srv_inc, g1.ptr += (UINT64)S_TD * DXS.srv_inc;
    dx_trans(&DXS.rt, D3D12_RESOURCE_STATE_RENDER_TARGET);
    if (k->usefd != 0) { /* read by the vertices too */
        dx_trans(&DXS.fd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    ID3D12GraphicsCommandList_OMSetRenderTargets(DXS.list, 1, &rtv, FALSE, &dsv);
    ID3D12GraphicsCommandList_RSSetViewports(DXS.list, 1, &vp);
    ID3D12GraphicsCommandList_RSSetScissorRects(DXS.list, 1, &sc);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(DXS.list, s_root);
    ID3D12GraphicsCommandList_SetPipelineState(DXS.list, s_pso[kind][g_depth != 0]);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 0, g0);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(DXS.list, 1, g1);
    ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(DXS.list, 2, ID3D12Resource_GetGPUVirtualAddress(DXS.ring_res) + off);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(DXS.list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    DXS.depth_used |= g_depth != 0;
    return 1;
}

static void props_cam(PropK *k, const PCam *c) {
    SDL_memcpy(k->cam, c->row, sizeof k->cam);
    k->camp[0] = c->h, k->camp[1] = c->ofx, k->camp[2] = c->ofy, k->camp[3] = c->wide;
    k->clk[0] = c->t, k->clk[1] = c->bright, k->clk[2] = c->ox, k->clk[3] = c->oy;
    k->wnd[0] = c->wind[0], k->wnd[1] = c->wind[1];
}

/* The buffer of handle B from its FIRST element of STRIDE bytes (SV_InstanceID and the instances count from there) */
static D3D12_VERTEX_BUFFER_VIEW buf_view(unsigned b, int first, UINT stride) {
    D3D12_VERTEX_BUFFER_VIEW v = {0};

    v.BufferLocation = ID3D12Resource_GetGPUVirtualAddress(s_buf[b - 1]) + (UINT64)first * stride;
    v.SizeInBytes = s_bufsize[b - 1] - (UINT)first * stride, v.StrideInBytes = stride;
    return v;
}

/* Triangles textured with an image of the port's own (renderer.h's PropVtx), cut out by its alpha and by the depth */
void dx_props(const SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2, const float *fogo) {
    PropK k = {0};
    UINT off, bytes = (UINT)(SDL_max(n, 0) * sizeof *v);
    UINT8 *p;
    D3D12_VERTEX_BUFFER_VIEW vb;
    int prev;

    if (n <= 0 || DXS.scale == 0) {
        return;
    }
    dx_flush();
    if (!dx_image_tex(img, tex)) { /* both here, before the vertices: they may start the ring over */
        return;
    }
    dx_list();
    if (DXS.ring_off + bytes + 4096 > (UINT)(DXS.slot + 1) * (RING / FIF)) { /* the vertices and K in the same list */
        dx_submit();
        dx_list();
    }
    p = dx_ring_alloc(bytes, &off);
    SDL_memcpy(p, v, bytes);
    vb.BufferLocation = ID3D12Resource_GetGPUVirtualAddress(DXS.ring_res) + off, vb.SizeInBytes = bytes, vb.StrideInBytes = sizeof *v;
    if (!props_begin(V_TRI, &k, img, tex, x1, y1, x2, y2, fogo, &prev)) {
        return;
    }
    ID3D12GraphicsCommandList_IASetVertexBuffers(DXS.list, 0, 1, &vb);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, (UINT)n, 1, 0, 0);
    dx_mark(prev);
}

/* A table (PInst, PModel, a mesh) uploaded once; 0 when it can't */
unsigned dx_buf_make(const void *p, unsigned long bytes) {
    ID3D12Resource *r;
    UINT off;
    UINT8 *up;
    int i;

    if (DXS.scale == 0 || bytes == 0 || bytes > RING / FIF || !props_psos()) {
        return 0;
    }
    for (i = 0; i < (int)SDL_arraysize(s_buf) && s_buf[i] != NULL; i++) {
    }
    if (i == SDL_arraysize(s_buf) || (r = dx_buffer(D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_COMMON, NULL)) == NULL) {
        SDL_Log("d3d12: no room for a prop's table (%lu bytes)", bytes);
        return 0;
    }
    dx_list();
    up = dx_ring_alloc((UINT)bytes, &off);
    SDL_memcpy(up, p, bytes);
    ID3D12GraphicsCommandList_CopyBufferRegion(DXS.list, r, 0, DXS.ring_res, off, bytes);
    dx_barrier(r, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    s_buf[i] = r, s_bufsize[i] = (UINT)bytes;
    return (unsigned)i + 1;
}

unsigned dx_inst_make(const PInst *v, int n) {
    return n > 0 ? dx_buf_make(v, (unsigned long)n * sizeof *v) : 0;
}

void dx_inst_free(unsigned b) {
    if (b != 0 && s_buf[b - 1] != NULL) {
        dx_submit(); /* nothing in flight reads it any more */
        ID3D12Resource_Release(s_buf[b - 1]);
        s_buf[b - 1] = NULL;
    }
}

void dx_mesh_make(GMesh *g, const float *v, int n) {
    g->n = 0, g->vao = 0;
    if (n > 0 && (g->vbo = dx_buf_make(v, (unsigned long)n * 8 * sizeof(float))) != 0) {
        g->n = n;
    }
}

/* N instances of the mesh G, from FIRST of the table INST (PModel), with image IMG: one draw */
void dx_props_model(const SDL_Surface *img, unsigned *tex, const GMesh *g, float miny, float h, unsigned inst, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fogo) {
    PropK k = {0};
    D3D12_VERTEX_BUFFER_VIEW vb[2];
    int prev;

    if (n <= 0 || g->n <= 0 || inst == 0) {
        return;
    }
    props_cam(&k, cam);
    k.mmesh[0] = miny, k.mmesh[1] = h;
    if (!props_begin(V_MODEL, &k, img, tex, x1, y1, x2, y2, fogo, &prev)) {
        return;
    }
    vb[0] = buf_view(g->vbo, 0, 8 * sizeof(float)), vb[1] = buf_view(inst, first, sizeof(PModel));
    ID3D12GraphicsCommandList_IASetVertexBuffers(DXS.list, 0, 2, vb);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, (UINT)g->n, (UINT)n, 0, 0);
    dx_mark(prev);
}

/* N billboards of the table B from FIRST, with image IMG, by the camera */
void dx_props_inst(const SDL_Surface *img, unsigned *tex, unsigned b, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fogo) {
    PropK k = {0};
    D3D12_VERTEX_BUFFER_VIEW vb;
    int prev;

    if (n <= 0 || b == 0) {
        return;
    }
    props_cam(&k, cam);
    if (!props_begin(V_INST, &k, img, tex, x1, y1, x2, y2, fogo, &prev)) {
        return;
    }
    vb = buf_view(b, first, sizeof(PInst));
    ID3D12GraphicsCommandList_IASetVertexBuffers(DXS.list, 0, 1, &vb);
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, 6, (UINT)n, 0, 0);
    dx_mark(prev);
}

/* An emitter's particles, or the stage's leaves (P->leaf): no data at all, each one's place is worked out from its number */
void dx_props_part(const SDL_Surface *img, unsigned *tex, const PPart *p, const PCam *cam, int x1, int y1, int x2, int y2, const float *fogo) {
    PropK k = {0};
    int prev;

    if (p->count <= 0) {
        return;
    }
    props_cam(&k, cam);
    SDL_memcpy(k.pc, p->center, sizeof p->center), k.pc[3] = p->radius;
    k.pa[0] = p->top, k.pa[1] = p->fall, k.pa[2] = p->wind, k.pa[3] = p->above;
    k.pb[0] = p->size[0], k.pb[1] = p->size[1], k.pb[2] = p->floor, k.pb[3] = (float)p->count;
    k.ptint[0] = p->tint[0] / 255.0f, k.ptint[1] = p->tint[1] / 255.0f, k.ptint[2] = p->tint[2] / 255.0f, k.ptint[3] = SDL_clamp(p->fog, 0.0f, 1.0f);
    if (!props_begin(p->leaf ? V_LEAF : V_PART, &k, img, tex, x1, y1, x2, y2, fogo, &prev)) {
        return;
    }
    ID3D12GraphicsCommandList_DrawInstanced(DXS.list, 6, (UINT)p->count, 0, 0);
    dx_mark(prev);
}
