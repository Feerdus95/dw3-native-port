/* The UI runtime's OpenGL 3.3 drawing (platform/ui.h): a draw list's triangles, premultiplied alpha, a scissor per batch. Used by the game's
   OpenGL backend (gl/post.c) and by the UI editor with the same code, so a theme looks the same in both. Loads its own functions through SDL,
   so it needs no more than a current context; every state it changes it puts back. */
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stdint.h>
#include "ui.h"

#define UIGL_FUNCS(X)                                                                                                                   \
    X(glEnable) X(glDisable) X(glScissor) X(glGenTextures) X(glDeleteTextures) X(glBindTexture) X(glTexImage2D) X(glTexSubImage2D) X(glTexParameteri) \
    X(glPixelStorei) X(glDrawArrays) X(glActiveTexture) X(glBlendFuncSeparate) X(glCreateShader) X(glShaderSource)                  \
    X(glCompileShader) X(glGetShaderiv) X(glGetShaderInfoLog) X(glCreateProgram) X(glAttachShader) X(glLinkProgram)                   \
    X(glGetProgramiv) X(glUseProgram) X(glGetUniformLocation) X(glUniform1i) X(glUniform2f) X(glUniform1f) X(glGenVertexArrays) X(glBindVertexArray)  \
    X(glGenBuffers) X(glBindBuffer) X(glBufferData) X(glEnableVertexAttribArray) X(glVertexAttribPointer) X(glIsEnabled)               \
    X(glGetIntegerv) X(glDeleteShader) X(glDeleteProgram) X(glDeleteBuffers) X(glDeleteVertexArrays) X(glColorMask)

#define X(f) static __typeof__(f) *u_##f;
UIGL_FUNCS(X)
#undef X

static const char *VS =
    "#version 330 core\n"
    "layout(location = 0) in vec2 p;\n"
    "layout(location = 1) in vec2 uv;\n"
    "layout(location = 2) in vec4 c;\n"
    "uniform vec2 size;\n"
    "out vec2 v_uv;\n"
    "out vec4 v_c;\n"
    "void main() {\n"
    "    v_uv = uv;\n"
    "    v_c = c;\n"
    "    gl_Position = vec4(p.x / size.x * 2.0 - 1.0, 1.0 - p.y / size.y * 2.0, 0.0, 1.0);\n"
    "}\n";
static const char *FS =
    "#version 330 core\n"
    "uniform sampler2D tex;\n"
    "uniform sampler2D pal;\n"
    "uniform bool indexed;\n"
    "uniform float sub;\n"
    "in vec2 v_uv;\n"
    "in vec4 v_c;\n"
    "out vec4 o;\n"
    "void main() {\n"
    "    vec4 t = texture(tex, v_uv);\n"
    "    if (indexed) t = texelFetch(pal, ivec2(int(t.r * 255.0 + 0.5), 0), 0);\n"
    "    o = t * v_c;\n"
    "    o.rgb = max(o.rgb - sub * o.a, 0.0);\n"
    "}\n";

enum { DEV = 1 };
static GLuint s_prog, s_vao, s_vbo;
static GLint s_size_loc, s_indexed_loc;
static int s_ok = -1;

static GLuint shader(GLenum kind, const char *src) {
    GLuint s = u_glCreateShader(kind);
    GLint ok = 0;

    u_glShaderSource(s, 1, &src, NULL);
    u_glCompileShader(s);
    u_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];

        u_glGetShaderInfoLog(s, sizeof log, NULL, log);
        SDL_Log("ui_gl: shader: %s", log);
        u_glDeleteShader(s);
        return 0;
    }
    return s;
}

static void tex_freed(UiTex *t) {
    if (t->dev == DEV && t->id != 0 && s_ok == 1) {
        GLuint id = t->id;

        u_glDeleteTextures(1, &id);
        id = t->pal_id;
        if (id != 0) u_glDeleteTextures(1, &id);
    }
    t->id = t->pal_id = 0, t->made_gen = 0;
}

int ui_gl_init(void) {
    GLuint vs, fs;
    GLint ok = 0;

    if (s_ok >= 0) return s_ok;
    s_ok = 0;
#define X(f) if ((u_##f = (__typeof__(f) *)SDL_GL_GetProcAddress(#f)) == NULL) return 0;
    UIGL_FUNCS(X)
#undef X
    if ((vs = shader(GL_VERTEX_SHADER, VS)) == 0 || (fs = shader(GL_FRAGMENT_SHADER, FS)) == 0) return 0;
    s_prog = u_glCreateProgram();
    u_glAttachShader(s_prog, vs);
    u_glAttachShader(s_prog, fs);
    u_glLinkProgram(s_prog);
    u_glDeleteShader(vs);
    u_glDeleteShader(fs);
    u_glGetProgramiv(s_prog, GL_LINK_STATUS, &ok);
    if (!ok) return 0;
    s_size_loc = u_glGetUniformLocation(s_prog, "size"), s_indexed_loc = u_glGetUniformLocation(s_prog, "indexed");
    u_glGenVertexArrays(1, &s_vao);
    u_glGenBuffers(1, &s_vbo);
    u_glBindVertexArray(s_vao);
    u_glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    u_glEnableVertexAttribArray(0);
    u_glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVtx), (const void *)0);
    u_glEnableVertexAttribArray(1);
    u_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVtx), (const void *)8);
    u_glEnableVertexAttribArray(2);
    u_glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UiVtx), (const void *)16);
    u_glBindVertexArray(0);
    ui_tex_freed = tex_freed;
    return s_ok = 1;
}

void ui_gl_shutdown(void) {
    if (s_ok != 1) return;
    u_glDeleteProgram(s_prog);
    u_glDeleteBuffers(1, &s_vbo);
    u_glDeleteVertexArrays(1, &s_vao);
    ui_tex_freed = NULL;
    s_ok = -1;
}

int ui_gl_uploads;      /* textures sent to the card since the last frame's log (ui_game.c reads and clears them) */
long ui_gl_upload_bytes;

static void one_texture(GLenum format, int w, int h, const void *px) {
    u_glPixelStorei(GL_UNPACK_ALIGNMENT, format == GL_RED ? 1 : 4);
    u_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    u_glTexImage2D(GL_TEXTURE_2D, 0, format == GL_RED ? GL_R8 : GL_RGBA8, w, h, 0, format, GL_UNSIGNED_BYTE, px);
    u_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    ui_gl_uploads++, ui_gl_upload_bytes += (long)w * h * (format == GL_RED ? 1 : 4);
}

/* an indexed texture's pixels on unit 0 and its colours on unit 1 */
static void bind_indexed(UiTex *t) {
    GLuint id[2] = {t->id, t->pal_id};

    if (t->dev != DEV || t->id == 0) {
        u_glGenTextures(2, id);
        t->id = id[0], t->pal_id = id[1], t->dev = DEV, t->made_gen = 0;
    }
    u_glActiveTexture(GL_TEXTURE1);
    u_glBindTexture(GL_TEXTURE_2D, id[1]);
    if (t->made_gen != t->gen) {
        one_texture(GL_RGBA, 256, 1, t->pal);
        u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    }
    u_glActiveTexture(GL_TEXTURE0);
    u_glBindTexture(GL_TEXTURE_2D, id[0]);
    if (t->made_gen != t->gen) {
        one_texture(GL_RED, t->w, t->h, t->ix);
        u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); /* between two indices there is no colour */
        u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        t->made_gen = t->gen;
    }
}

/* the texture on the card, made or remade when its pixels changed; bound to unit 0 */
static void bind(UiTex *t) {
    GLuint id = t->dev == DEV ? t->id : 0;

    u_glUniform1i(s_indexed_loc, t->ix != NULL);
    if (t->ix != NULL) {
        bind_indexed(t);
        return;
    }
    if (id == 0) {
        u_glGenTextures(1, &id);
        t->id = id, t->dev = DEV, t->made_gen = 0;
    }
    u_glBindTexture(GL_TEXTURE_2D, id);
    if (t->made_gen != t->gen && t->made_gen != 0 && t->dy1 > t->dy0) { /* the rows a text atlas gained */
        u_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        u_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        u_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, t->dy0, t->w, t->dy1 - t->dy0, GL_RGBA, GL_UNSIGNED_BYTE, t->px + (size_t)t->dy0 * t->w * 4);
        ui_gl_uploads++, ui_gl_upload_bytes += (long)(t->dy1 - t->dy0) * t->w * 4;
        t->made_gen = t->gen, t->dy0 = t->h, t->dy1 = 0;
    }
    if (t->made_gen != t->gen) {
        one_texture(GL_RGBA, t->w, t->h, t->px);
        t->made_gen = t->gen, t->dy0 = t->h, t->dy1 = 0;
    }
    u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, t->nearest ? GL_NEAREST : GL_LINEAR);
    u_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, t->nearest ? GL_NEAREST : GL_LINEAR);
}

/* draws the list over the current framebuffer, w x h pixels; the vertices' y grows downward */
double ui_gl_ms; /* CPU time of the draws since the last log (ui_game.c reads and clears it) */

static void gl_draw(const UiDrawList *l, int w, int h);

void ui_gl_draw(const UiDrawList *l, int w, int h) {
    Uint64 t0 = SDL_GetPerformanceCounter();

    gl_draw(l, w, h);
    ui_gl_ms += (SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

static void gl_draw(const UiDrawList *l, int w, int h) {
    GLint prog = 0, vao = 0, abuf = 0, tex = 0, tex1 = 0, blend, scis;
    int i;

    if (l == NULL || l->nb == 0 || l->nv == 0 || w <= 0 || h <= 0 || ui_gl_init() != 1) return;
    u_glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    u_glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    u_glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &abuf);
    u_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
    u_glActiveTexture(GL_TEXTURE1);
    u_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    blend = u_glIsEnabled(GL_BLEND), scis = u_glIsEnabled(GL_SCISSOR_TEST);
    u_glUseProgram(s_prog);
    u_glUniform2f(s_size_loc, (float)w, (float)h);
    u_glUniform1f(u_glGetUniformLocation(s_prog, "sub"), l->sub);
    u_glUniform1i(u_glGetUniformLocation(s_prog, "tex"), 0);
    u_glUniform1i(u_glGetUniformLocation(s_prog, "pal"), 1);
    u_glActiveTexture(GL_TEXTURE0);
    u_glBindVertexArray(s_vao);
    u_glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    u_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)l->nv * sizeof(UiVtx), l->v, GL_STREAM_DRAW);
    u_glEnable(GL_BLEND);
    u_glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    u_glEnable(GL_SCISSOR_TEST);
    for (i = 0; i < l->nb; i++) {
        const UiBatch *b = &l->b[i];
        int x = b->clip[0], y = h - b->clip[1] - b->clip[3];

        bind(b->tex);
        u_glScissor(x, y, b->clip[2], b->clip[3]);
        u_glDrawArrays(GL_TRIANGLES, b->first, b->count);
    }
    if (!scis) u_glDisable(GL_SCISSOR_TEST);
    if (!blend) u_glDisable(GL_BLEND);
    u_glActiveTexture(GL_TEXTURE1);
    u_glBindTexture(GL_TEXTURE_2D, (GLuint)tex1);
    u_glActiveTexture(GL_TEXTURE0);
    u_glBindTexture(GL_TEXTURE_2D, (GLuint)tex);
    u_glBindBuffer(GL_ARRAY_BUFFER, (GLuint)abuf);
    u_glBindVertexArray((GLuint)vao);
    u_glUseProgram((GLuint)prog);
}
