/* The models the card draws from tables (platform/scene.h), in OpenGL: the tables are buffer textures and the vertex shader reads them by
   the vertex's number. The pixels are the batch's (MAIN_FS), or an image's (scene_shader.c) */
#include "gl.h"
#include "../scene.h"

static const char *HEAD =
    "#version 330 core\n"
    "uniform usamplerBuffer points, polys, list;\n"
    "uniform samplerBuffer rows;\n"
    "uniform vec4 s_place;\n"
    "uniform vec2 s_back, s_look, jit;\n"
    "uniform ivec4 s_arg;\n"
    "#define POINTS(i) texelFetch(points, i)\n"
    "#define POLYS(i) texelFetch(polys, i)\n"
    "#define LIST(i) texelFetch(list, i).xy\n"
    "#define ROWS(i) texelFetch(rows, i)\n";

/* x, y from -1 to 1 and the depth as MAIN_VS has them (1 - 64 / depth), before the division: the card cuts what is behind the camera */
static const char *TAIL_MAIN =
    "out vec2 uv;\n"
    "out vec3 col;\n"
    "out float vw;\n"
    "flat out uvec4 t, lim, tw;\n"
    "flat out uint md, deep;\n"
    "out vec4 nrm;\n"
    "flat out int view;\n"
    "out vec3 at;\n"
    "void main() {\n"
    "    vec4 p, edge; float z; vec2 mv;\n"
    "    scene(gl_VertexID, p, uv, col, z, t, lim, md, mv, edge, nrm, view, at);\n"
    "    tw = uvec4(0u); vw = z; deep = z > 0.0 ? 1u : 0u;\n"
    "    gl_Position = vec4(p.xy + jit * p.w, s_arg.y == 3 ? 0.0 : p.z * 2.0 - p.w, p.w);\n"
    "}\n";
static const char *TAIL_IMG =
    "out vec2 uv;\n"
    "out vec3 col;\n"
    "out float vz;\n"
    "out vec4 nrm;\n"
    "out vec3 at;\n"
    "flat out vec4 edge;\n"
    "flat out int view;\n"
    "flat out uint md;\n"
    "void main() {\n"
    "    vec4 p; vec2 mv; uvec4 t, lim;\n"
    "    scene(gl_VertexID, p, uv, col, vz, t, lim, md, mv, edge, nrm, view, at);\n"
    "    gl_Position = vec4(p.xy + jit * p.w, p.z * 2.0 - p.w, p.w);\n"
    "}\n";

/* the pixels': in MAIN_FS's place its own first line, then what a model's needs */
static const char *FS_HEAD =
    "#version 330 core\n"
    "#define SCENE\n"
    "uniform samplerBuffer rows;\n"
    "uniform vec2 s_back, s_look;\n"
    "uniform ivec4 s_arg;\n"
    "const float grad = 1.0;\n" /* (no upscaler here makes a bigger picture out of several) */
    "#define ROWS(i) texelFetch(rows, i)\n";
static const char *FS_IMG =
    "in vec2 uv;\n"
    "in vec3 col;\n"
    "in float vz;\n"
    "in vec4 nrm;\n"
    "in vec3 at;\n"
    "flat in vec4 edge;\n"
    "flat in int view;\n"
    "flat in uint md;\n"
    "uniform sampler2D tex, relief, shine, glow;\n"
    "uniform vec4 fog;\n"
    "uniform vec2 fogz;\n"
    "uniform int smooth3d;\n"
    "out vec4 frag;\n"
    "#define TEXTURE(p) texture(tex, p)\n"
    "#define GRAD(p, dx, dy) textureGrad(tex, p, dx, dy)\n"
    "#define RELIEF(p, dx, dy) textureGrad(relief, p, dx, dy)\n"
    "#define SHINE(p, dx, dy) textureGrad(shine, p, dx, dy)\n"
    "#define GLOW(p, dx, dy) textureGrad(glow, p, dx, dy)\n"
    "#define LOAD(p) texelFetch(tex, ivec2(p), 0)\n"
    "#define SIZE vec2(textureSize(tex, 0))\n";
static const char *FS_IMG_MAIN =
    "void main() {\n"
    "    vec4 c = image(uv, col, edge, nrm, view, at, md);\n"
    "    if (c.a == 0.0) discard;\n"
    "    if (fog.a > 0.0) c.rgb = mix(c.rgb, fog.rgb / 31.0, fog.a * smoothstep(fogz.x, fogz.y, vz));\n"
    "    frag = vec4(c.rgb, 1.0);\n"
    "}\n";

enum { B_POINT, B_POLY, B_ROW, B_LIST, B_N };
static GLuint s_prog[2], s_buf[B_N], s_tex[B_N], s_vao; /* from VRAM, from an atlas */
static struct { GLint place, back, look, jit, arg, pass, scale, smooth3d, truecolor, fog, fogz; } s_u[2];
static int s_tried, s_npoint, s_npoly;
static unsigned s_tables, s_serial;

int gl_scene_ready(void) {
    static const GLenum FMT[B_N] = {GL_RGBA32UI, GL_RGBA32UI, GL_RGBA32F, GL_RG32UI};
    static const char *NAME[B_N] = {"points", "polys", "rows", "list"}, *MAP[SP_MAPS] = {NULL, "relief", "shine", "glow"};
    const char *main_vs[5] = {HEAD, SCENE_COMMON, SCENE_BODY, TAIL_MAIN, ""}, *img_vs[5] = {HEAD, SCENE_COMMON, SCENE_BODY, TAIL_IMG, ""};
    const char *main_fs[5] = {FS_HEAD, SCENE_COMMON, SDL_strchr(MAIN_FS, '\n'), "", ""}, *img_fs[5] = {FS_HEAD, SCENE_COMMON, FS_IMG, SCENE_PIXEL, FS_IMG_MAIN};
    GLint most = 0;
    int i, k;

    if (s_tried || GLS.scale == 0) {
        return s_prog[1] != 0;
    }
    s_tried = 1;
    GL(glGetIntegerv)(GL_MAX_TEXTURE_BUFFER_SIZE, &most);
    if (most < 1 << 20 || !GLS.fbo_depth) {
        LOG("scene: this card's buffer textures hold %d: the models are drawn the other way", most);
        return 0;
    }
    if ((s_prog[0] = gl_program_of(main_vs, main_fs, 5)) == 0 || (s_prog[1] = gl_program_of(img_vs, img_fs, 5)) == 0) {
        return 0;
    }
    GL(glGenVertexArrays)(1, &s_vao);
    GL(glGenBuffers)(B_N, s_buf);
    GL(glGenTextures)(B_N, s_tex);
    for (i = 0; i < B_N; i++) {
        GL(glBindBuffer)(GL_TEXTURE_BUFFER, s_buf[i]);
        GL(glBufferData)(GL_TEXTURE_BUFFER, 64, NULL, GL_STREAM_DRAW);
        GL(glBindTexture)(GL_TEXTURE_BUFFER, s_tex[i]);
        GL(glTexBuffer)(GL_TEXTURE_BUFFER, FMT[i], s_buf[i]);
    }
    for (k = 0; k < 2; k++) {
#define U(n) s_u[k].n = GL(glGetUniformLocation)(s_prog[k], #n)
        GL(glUseProgram)(s_prog[k]);
        for (i = 0; i < B_N; i++) {
            GL(glUniform1i)(GL(glGetUniformLocation)(s_prog[k], NAME[i]), 3 + i);
        }
        U(jit), U(pass), U(scale), U(smooth3d), U(truecolor), U(fog), U(fogz);
#undef U
        s_u[k].place = GL(glGetUniformLocation)(s_prog[k], "s_place"), s_u[k].back = GL(glGetUniformLocation)(s_prog[k], "s_back");
        s_u[k].look = GL(glGetUniformLocation)(s_prog[k], "s_look"), s_u[k].arg = GL(glGetUniformLocation)(s_prog[k], "s_arg");
        GL(glUniform1i)(GL(glGetUniformLocation)(s_prog[k], k == 0 ? "vram" : "tex"), 0);
        for (i = 1; i < SP_MAPS; i++) {
            GL(glUniform1i)(GL(glGetUniformLocation)(s_prog[k], MAP[i]), 3 + B_N + i - 1);
        }
    }
    return 1;
}

static void send(int b, const void *p, size_t bytes, GLenum use) {
    GL(glBindBuffer)(GL_TEXTURE_BUFFER, s_buf[b]);
    GL(glBufferData)(GL_TEXTURE_BUFFER, (GLsizeiptr)bytes, p, use);
}

#define MAX_ANISOTROPY 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY: of every card, but of OpenGL itself only from 4.6 */
static int texture(const SceneDraw *d) {
    ScenePic *p = d->pic;
    int l, r[4], k, all = p != NULL && p->stale;

    GL(glActiveTexture)(GL_TEXTURE0);
    if (p == NULL) {
        return gl_image_prepare(*d->img, d->tex);
    }
    if (p->px[SP_COLOR] == NULL) {
        return 0; /* its model left since the frame was made */
    }
    if (!scene_pic_news(p, 0, r)) {
        return p->tex[SP_COLOR] != 0;
    }
    for (k = 0; k < SP_MAPS; k++) {
        if (p->px[k] == NULL) {
            continue;
        }
        if (p->tex[k] == 0) {
            p->tex[k] = gl_texture(GL_RGBA8, p->w, p->h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR), p->stale = all = 1;
            GL(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            if (SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic") || SDL_GL_ExtensionSupported("GL_ARB_texture_filter_anisotropic")) {
                GL(glTexParameteri)(GL_TEXTURE_2D, MAX_ANISOTROPY, 8);
            }
        }
        GL(glBindTexture)(GL_TEXTURE_2D, p->tex[k]);
        for (l = 0; l < p->levels && scene_pic_news(p, l, r); l++) {
            int w = SDL_max(1, p->w >> l), h = SDL_max(1, p->h >> l);

            if (all) {
                GL(glTexImage2D)(GL_TEXTURE_2D, l, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, scene_pic_level(p, k, l));
            } else {
                GL(glPixelStorei)(GL_UNPACK_ROW_LENGTH, w);
                GL(glTexSubImage2D)(GL_TEXTURE_2D, l, r[0], r[1], r[2], r[3], GL_RGBA, GL_UNSIGNED_BYTE, scene_pic_level(p, k, l) + ((size_t)r[1] * w + r[0]) * 4);
            }
        }
        GL(glPixelStorei)(GL_UNPACK_ROW_LENGTH, 0);
        GL(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, p->levels - 1);
    }
    scene_pic_sent(p);
    return 1;
}

void gl_scene(const SceneData *data, const SceneDraw *d) {
    int s = GLS.scale, img = d->img != NULL || d->pic != NULL, w = d->clip[2] - d->clip[0] + 1, h = d->clip[3] - d->clip[1] + 1, i;
    float jit = d->kind == SD_BLEND || (d->kind == SD_OPAQUE && d->table != 0) ? 2.0f : 0.0f; /* (not a model of the field's: what is around it is 2D) */
    float fog = GLS.fog_shown && GLS.zfar > 0 ? GLS.fog_amount : 0.0f;

    if (!gl_scene_ready() || d->n <= 0 || w <= 0 || h <= 0) {
        return;
    }
    gl_flush();
    if (img && !texture(d)) {
        return;
    }
    GL(glActiveTexture)(GL_TEXTURE0);
    gl_upload_blocks(d->need);
    if (s_tables != data->tables || s_npoint != data->npoint || s_npoly != data->npoly) {
        /* ponytail: the tables whole each time they grow, a few MB as a fight or a technique loads; only what is new if one ever weighs */
        send(B_POINT, data->point, (size_t)data->npoint * sizeof *data->point, GL_STATIC_DRAW);
        send(B_POLY, data->poly, (size_t)data->npoly * sizeof *data->poly, GL_STATIC_DRAW);
        s_tables = data->tables, s_npoint = data->npoint, s_npoly = data->npoly;
    }
    if (s_serial != data->serial) {
        send(B_ROW, data->row, (size_t)data->nrow * sizeof *data->row, GL_STREAM_DRAW);
        send(B_LIST, data->list, (size_t)data->nlist * sizeof *data->list, GL_STREAM_DRAW);
        s_serial = data->serial;
    }
    gl_query_begin(PF_GPU);
    GL(glBindFramebuffer)(GL_FRAMEBUFFER, d->kind == SD_SHADOW ? GLS.mask_fbo : GLS.fbo);
    GL(glViewport)(0, 0, VRAM_W * s, VRAM_H * s);
    GL(glEnable)(GL_SCISSOR_TEST);
    GL(glScissor)(d->clip[0] * s, d->clip[1] * s, w * s, h * s);
    GL(glUseProgram)(s_prog[img]);
    GL(glBindVertexArray)(s_vao);
    for (i = 0; i < B_N; i++) {
        GL(glActiveTexture)(GL_TEXTURE3 + (GLenum)i);
        GL(glBindTexture)(GL_TEXTURE_BUFFER, s_tex[i]);
    }
    GL(glActiveTexture)(GL_TEXTURE0);
    for (i = 1; d->pic != NULL && i < SP_MAPS; i++) {
        if (d->pic->px[i] != NULL) {
            GL(glActiveTexture)(GL_TEXTURE3 + B_N + (GLenum)i - 1);
            GL(glBindTexture)(GL_TEXTURE_2D, d->pic->tex[i]);
        }
    }
    GL(glActiveTexture)(GL_TEXTURE0);
    GL(glBindTexture)(GL_TEXTURE_2D, d->pic != NULL ? d->pic->tex[SP_COLOR] : img ? *d->tex : GLS.vram_tex);
    GL(glUniform4f)(s_u[img].place, d->place[0], d->place[1], d->place[2], d->place[3]);
    GL(glUniform4i)(s_u[img].arg, d->first, d->kind, d->dither, scene_arg(d));
    GL(glUniform2f)(s_u[img].back, d->k, d->k); /* (no upscaler here takes the motion) */
    GL(glUniform2f)(s_u[img].look, !img ? 0.0f : d->pic == NULL ? 1.0f : d->pic->sharp ? 3.0f : 2.0f, SDL_max(0.4f, 1.0f / (float)s));
    GL(glUniform2f)(s_u[img].jit, GLS.jit_px[0] * jit / (float)(VRAM_W * s), GLS.jit_px[1] * jit / (float)(VRAM_H * s));
    GL(glUniform4f)(s_u[img].fog, GLS.fog[0], GLS.fog[1], GLS.fog[2], fog);
    GL(glUniform2f)(s_u[img].fogz, GLS.zfar * GLS.fog_from, GLS.zfar);
    GL(glUniform1i)(s_u[img].smooth3d, g_smooth_3d);
    if (!img) {
        GL(glUniform1f)(s_u[0].scale, (float)s);
        GL(glUniform1i)(s_u[0].truecolor, g_true_color);
        GL(glUniform1i)(s_u[0].pass, d->kind == SD_OPAQUE ? 1 : d->kind == SD_WIRE ? 0 : 2);
    }
    if (d->kind == SD_OPAQUE || d->kind == SD_BLEND) {
        GL(glEnable)(GL_DEPTH_TEST);
        GL(glDepthFunc)(GL_LEQUAL);
        GL(glDepthMask)(d->kind == SD_OPAQUE);
    }
    GL(glDisable)(GL_BLEND);
    if (d->kind == SD_BLEND || d->kind == SD_SHADOW) {
        gl_blend(d->kind == SD_SHADOW ? 5 : d->semi);
    }
    GL(glDrawArrays)(GL_TRIANGLES, 0, d->n * 6);
    GL(glDisable)(GL_BLEND);
    GL(glDisable)(GL_POLYGON_OFFSET_FILL);
    GL(glBlendEquation)(GL_FUNC_ADD);
    GL(glDepthMask)(GL_FALSE);
    GL(glDisable)(GL_DEPTH_TEST);
    GL(glDisable)(GL_SCISSOR_TEST);
    GL(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    gl_query_end(d->n * 6 * 16);
    if (d->kind == SD_OPAQUE && !img) {
        GLS.zframe = SDL_max(GLS.zframe, d->zfar);
    } else if (d->kind == SD_SHADOW && d->box[0] < d->box[2] && d->box[1] < d->box[3]) {
        GLS.mask_box[0] = SDL_min(GLS.mask_box[0], d->box[0]), GLS.mask_box[1] = SDL_min(GLS.mask_box[1], d->box[1]);
        GLS.mask_box[2] = SDL_max(GLS.mask_box[2], d->box[2]), GLS.mask_box[3] = SDL_max(GLS.mask_box[3], d->box[3]);
    }
}
