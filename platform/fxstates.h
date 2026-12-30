/* What isn't one of the game's seven elements' impacts: earth's, light's and nature's (extra_elements), the states, the help a Digimon gives
   itself, the flourishes of physical techniques and what leaves the user as it launches one. fxelements.h includes this and has what it draws
   with; each keeps the idea of the game's own effect in its place (its number beside it), and the stage makes it larger and richer. */

/* wears the whole picture away to pieces, AMOUNT of 1 */
static void erode(float amount) {
    if (amount <= 0) {
        return;
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (px[y * W + x] != 0 && nz(x * 2 / 3, y * 2 / 3) < amount) {
                px[y * W + x] = 0;
            }
        }
    }
}

/* COLOR at ALPHA of 255 over what the picture has there */
static void over(int x, int y, Uint32 color, float alpha) {
    Uint32 *p;
    float a, b, o;
    if (x < 0 || y < 0 || x >= W || y >= H || alpha < 1) {
        return;
    }
    p = &px[y * W + x];
    if (alpha >= 254.5f || (*p == 0 && alpha >= 24)) { /* nothing to blend with */
        *p = (color & 0xFFFFFF) | (Uint32)SDL_min(alpha + 0.5f, 255.0f) << 24;
        return;
    }
    a = alpha / 255, b = (float)(*p >> 24) / 255 * (1 - a), o = a + b;
    if (o * 255 >= 24) { /* what is fainter isn't drawn: nothing fades to a veil */
        Uint32 c = (Uint32)(o * 255 + 0.5f) << 24;
        for (int i = 0; i < 24; i += 8) {
            c |= (Uint32)(((color >> i & 255) * a + (*p >> i & 255) * b) / o + 0.5f) << i;
        }
        *p = c;
    }
}

/* a flat shape of N corners (up to 64) at (x0, y0), SX and SY its units, turned by ROT: FILL inside and a line of EDGE, HALF its width, round it */
static void shape(const float (*p)[2], int n, float x0, float y0, float sx, float sy, float rot, Uint32 fill, Uint32 edge, float half) {
    const float c = cosf(rot), d = sinf(rot);
    float q[64][2], by0 = 1e9f, by1 = -1e9f, at[64];
    n = SDL_min(n, 64);
    for (int i = 0; i < n; i++) {
        const float u = p[i][0] * sx, v = p[i][1] * sy;
        q[i][0] = x0 + u * c - v * d, q[i][1] = y0 + u * d + v * c;
        by0 = SDL_min(by0, q[i][1]), by1 = SDL_max(by1, q[i][1]);
    }
    for (int y = SDL_max(0, (int)(by0 * Z)); fill != 0 && y < SDL_min(H, (int)(by1 * Z) + 1); y++) {
        const float Y = (y + 0.5f) / Z;
        int m = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            if ((q[i][1] > Y) != (q[j][1] > Y)) {
                float v = q[i][0] + (q[j][0] - q[i][0]) * (Y - q[i][1]) / (q[j][1] - q[i][1]);
                int o = m++;
                for (; o > 0 && at[o - 1] > v; o--) {
                    at[o] = at[o - 1];
                }
                at[o] = v;
            }
        }
        for (int i = 0; i + 1 < m; i += 2) {
            for (int x = SDL_max(0, (int)(at[i] * Z + 0.5f)); x < SDL_min(W, (int)(at[i + 1] * Z + 0.5f)); x++) {
                px[y * W + x] = fill;
            }
        }
    }
    for (int i = 0, j = n - 1; half > 0 && i < n; j = i++) {
        line(q[j][0], q[j][1], q[i][0], q[i][1], half, edge);
    }
}

/* a bent stem through N points, W[i] its half width at each (0 at a pointed end): a dark edge, its body, and the light along one side of it */
static void brush(const float (*p)[2], const float *w, int n, Uint32 edge, Uint32 body, Uint32 light) {
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 1; i < n; i++) {
            const float ex = p[i][0] - p[i - 1][0], ey = p[i][1] - p[i - 1][1], l = dist(ex, ey) + 0.01f;
            const int m = SDL_clamp((int)(fabsf(w[i] - w[i - 1]) * 4), 1, 12);
            for (int j = 0; j < m; j++) { /* its width goes down in steps too small to see */
                const float u = (float)j / m, v = (float)(j + 1) / m, h = w[i - 1] + (w[i] - w[i - 1]) * (u + v) / 2, o = pass == 2 ? h * 0.38f : 0, nx = ey / l * o, ny = -ex / l * o,
                            half = pass == 0 ? h + 0.9f : pass == 1 ? h : h * 0.32f;
                if (h > 0.15f && (pass < 2 || h > 0.8f)) {
                    line(p[i - 1][0] + ex * u + nx, p[i - 1][1] + ey * u + ny, p[i - 1][0] + ex * v + nx, p[i - 1][1] + ey * v + ny, half, pass == 0 ? edge : pass == 1 ? body : light);
                }
            }
        }
    }
}

/* the angle of (x, y) in turns, 0 to 1 from the left; quick, and right to a thousandth */
static float turns(float y, float x) {
    const float ax = fabsf(x), ay = fabsf(y), a = SDL_min(ax, ay) / (SDL_max(ax, ay) + 1e-6f), s = a * a;
    float r = (((-0.0464965f * s + 0.1593142f) * s - 0.3276228f) * s * a + a) * 0.159155f;
    r = ay > ax ? 0.25f - r : r;
    r = x < 0 ? 0.5f - r : r;
    return y < 0 ? 0.5f - r : 0.5f + r;
}

/* the game's own burst, the torn crown that opens most of these: a band WIDE at R of (x0, y0), pale and see-through (ALPHA of 255), whole all
   round, both its edges torn into teeth of three sizes that burn out softly in the gold of FRINGE; TURN tears them anew */
static void corona(float x0, float y0, float R, float wide, float alpha, float turn, Ramp fringe) {
    enum { TEETH = 720 };
    const float g0 = wide * 0.5f, far = R + wide;
    float torn[2][TEETH + 1];
    for (int e = 0; e < 2; e++) { /* how far out of its middle the band goes, inwards and outwards, all round */
        const int in = e * 400 + (int)turn * 7;
        for (int i = 0; i <= TEETH; i++) {
            static const int MANY[2][3] = {{11, 25, 58}, {15, 38, 90}};
            static const float DEEP[3] = {0.3f, 0.26f, 0.2f};
            const float a = (float)(i % TEETH) / TEETH; /* its inner edge, the shorter, has fewer */
            float v = 0.76f;
            for (int o = 0; o < 3; o++) {
                const float c = a * MANY[e][o], s = floorf(c);
                v += DEEP[o] * ((1 - fabsf(2 * (c - s) - 1)) * (0.3f + 1.1f * hsh((int)s, 611 + in + o * 60)) - 0.25f);
            }
            torn[e][i] = v * g0;
        }
    }
    for (int y = SDL_max(0, (int)((y0 - far) * Z)); y < SDL_min(H, (int)((y0 + far) * Z) + 1); y++) {
        for (int x = SDL_max(0, (int)((x0 - far) * Z)); x < SDL_min(W, (int)((x0 + far) * Z) + 1); x++) {
            const float dx = (x + 0.5f) / Z - x0, dy = (y + 0.5f) / Z - y0, l2 = dx * dx + dy * dy, o = l2 < far * far ? sqrtf(l2) - R : far;
            if (fabsf(o) < wide) {
                const float a = turns(dy, dx) * TEETH, m = (torn[o > 0][SDL_clamp((int)a, 0, TEETH)] - fabsf(o)) / g0; /* 0 at its torn edge */
                if (m > 0) {
                    over(x, y, m < 0.36f ? blend(fringe[2], fringe[3], m / 0.36f) : blend(fringe[4], fringe[6], sat((m - 0.36f) / 0.16f)), alpha * SDL_min(1.0f, 0.22f + m * 2.2f));
                }
            }
        }
    }
}

/* a filled shape of N corners (up to 24) round (x0, y0), S its unit, turned by ROT and as wide as WIDE of 1; lit from above, with a dark edge */
static void poly(const float (*p)[2], int n, float x0, float y0, float s, float rot, float wide, float heat, Ramp r) {
    const float c = cosf(rot), d = sinf(rot);
    float q[24][2], bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    for (int i = 0; i < n; i++) {
        const float u = p[i][0] * s * wide, v = p[i][1] * s;
        q[i][0] = x0 + u * c - v * d, q[i][1] = y0 + u * d + v * c;
        bx0 = SDL_min(bx0, q[i][0]), bx1 = SDL_max(bx1, q[i][0]), by0 = SDL_min(by0, q[i][1]), by1 = SDL_max(by1, q[i][1]);
    }
    for (int y = SDL_max(0, (int)(by0 * Z)); y < SDL_min(H, (int)(by1 * Z) + 1); y++) {
        const float Y = (y + 0.5f) / Z;
        unsigned char at[24]; /* the sides this row meets, or runs close to */
        int sides = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            if (Y > SDL_min(q[i][1], q[j][1]) - 0.9f && Y < SDL_max(q[i][1], q[j][1]) + 0.9f) {
                at[sides++] = (unsigned char)i;
            }
        }
        for (int x = SDL_max(0, (int)(bx0 * Z)); x < SDL_min(W, (int)(bx1 * Z) + 1); x++) {
            const float X = (x + 0.5f) / Z;
            float near = 1e9f, lit;
            int in = 0;
            for (int m = 0; m < sides; m++) {
                const int i = at[m], j = i ? i - 1 : n - 1;
                const float ex = q[j][0] - q[i][0], ey = q[j][1] - q[i][1], dx = X - q[i][0], dy = Y - q[i][1], u = sat((dx * ex + dy * ey) / (ex * ex + ey * ey + 1e-4f));
                if ((q[i][1] > Y) != (q[j][1] > Y) && dx < ex * dy / ey) {
                    in ^= 1;
                }
                near = SDL_min(near, (dx - ex * u) * (dx - ex * u) + (dy - ey * u) * (dy - ey * u));
            }
            if (in) {
                lit = 0.62f - 0.5f * ((X - x0) * 0.4f + (Y - y0)) / (s + 0.01f) * 0.6f;
                px[y * W + x] = r[near < 0.75f ? 0 : SDL_clamp((int)(lit * heat * 7), 1, 6)];
            }
        }
    }
}

/* a filled ellipse, lit from above, of the ramp's colours LO to HI */
static void disc(float x0, float y0, float rx, float ry, int lo, int hi, Ramp r) {
    if (rx < 0.4f || ry < 0.4f) {
        return;
    }
    for (int y = SDL_max(0, (int)((y0 - ry) * Z)); y < SDL_min(H, (int)((y0 + ry) * Z) + 1); y++) {
        for (int x = SDL_max(0, (int)((x0 - rx) * Z)); x < SDL_min(W, (int)((x0 + rx) * Z) + 1); x++) {
            const float u = ((x + 0.5f) / Z - x0) / rx, v = ((y + 0.5f) / Z - y0) / ry, l = u * u + v * v;
            if (l < 1) {
                px[y * W + x] = r[SDL_clamp((int)(lo + (hi - lo + 1) * (0.55f - 0.25f * u - 0.45f * v - 0.35f * (l > 0.8f))), lo, hi)];
            }
        }
    }
}

/* a bent line through N points, WA to WB its half widths: dark at its edge and bright in its middle, whole where its pieces meet */
static void tube(const float (*p)[2], int n, float wa, float wb, float heat, Ramp edge, Ramp r) {
    for (int pass = edge != NULL ? 0 : 1; pass < 4; pass++) {
        static const float WIDE[4] = {1, 1, 0.66f, 0.3f};
        const Uint32 color = pass == 0 ? edge[0] : r[SDL_clamp((int)((0.3f + 0.24f * pass) * heat * 7), 0, 6)];
        for (int i = 1; i < n; i++) {
            line(p[i - 1][0], p[i - 1][1], p[i][0], p[i][1], (wa + (wb - wa) * i / (n - 1)) * WIDE[pass] + (pass == 0 ? 1.1f : 0), color);
        }
    }
}

/* how large something that pops up is Q pictures after it does: past its size, and back */
static float pop(float q) { return q <= 0 ? 0 : smo(q / 3.5f) * (1 + 0.28f * SDL_max(0.0f, 1 - fabsf(q - 4) / 3)); }

static void star(float x, float y, float s, float heat, Ramp r) { /* a small one of four points */
    if (s > 0.4f) {
        stroke(x - s, y, x + s, y, 0.3f + s * 0.05f, 0.3f, heat, r);
        stroke(x, y - s * 1.4f, x, y + s * 1.4f, 0.3f + s * 0.05f, 0.3f, heat, r);
    }
}

/* the torn ring most of them open with, U of 1 out to S */
static void flare(float x, float y, float s, float u, Ramp r) {
    if (u > 0 && u < 1) {
        const float e = 1 - (1 - u) * (1 - u), R = s * (0.25f + 0.75f * e);
        wave(px, x, y, R, s * 0.3f * (1 - 0.5f * u), u * 0.7f, u + s_chance % 7, 1.2f - 0.6f * u, r);
        ringl(x, y, R, R * 0.92f, 1.8f * (1 - u) + 0.4f, 0, 0, 1.3f - 0.6f * u, r);
    }
}

/* a letter of no alphabet, by its SEED */
static void glyph(float x, float y, float s, int seed, float heat, Ramp r) {
    for (int i = 0; i < 4; i++) {
        const int a = (int)(hsh(seed, i) * 9), b = (a + 1 + (int)(hsh(seed, i + 9) * 4)) % 9;
        stroke(x + (a % 3 - 1) * s * 0.6f, y + (a / 3 - 1) * s, x + (b % 3 - 1) * s * 0.6f, y + (b / 3 - 1) * s, s * 0.17f, s * 0.12f, heat, r);
    }
}

/* a magic circle of RX by RY, turned by TURN: two rings with letters between them, a third, and triangles */
static void sigil(float x, float y, float rx, float ry, float turn, int letters, float gap, Ramp r, Ramp in) {
    const float w = SDL_clamp(rx * 0.018f, 0.5f, 1.4f);
    ringl(x, y, rx, ry, w * 1.3f, gap, turn, 1.1f, r);
    ringl(x, y, rx * 0.8f, ry * 0.8f, w, gap, -turn, 0.9f, r);
    ringl(x, y, rx * 0.42f, ry * 0.42f, w, gap, turn, 1, r);
    for (int i = 0; i < letters; i++) {
        const float a = turn + i * 6.2832f / letters;
        if (hsh(i, 311) >= gap) {
            glyph(x + cosf(a) * rx * 0.9f, y + sinf(a) * ry * 0.9f, SDL_min(rx * 0.055f, ry * 0.075f), i + 40, 1, r);
        }
    }
    for (int i = 0; i < 3 && gap < 0.6f; i++) { /* a triangle and another, the other way */
        for (int m = 0; m < 2; m++) {
            const float a = (m ? turn * 1.6f + 1.047f : -turn * 1.6f) + i * 2.0944f, b = a + 2.0944f, R = m ? 0.42f : 0.8f;
            stroke(x + cosf(a) * rx * R, y + sinf(a) * ry * R, x + cosf(b) * rx * R, y + sinf(b) * ry * R, w * 0.8f, w * 0.8f, 0.85f, m ? in : r);
        }
    }
}

/* motes that drift up from the ground all over */
static void motes(int n, float wide, float tall, float s, Ramp a, Ramp b) {
    for (int i = 0; i < n; i++) {
        const float st = hsh(i, 321) * (end - 9), q = (t - st) / (8 + 6 * hsh(i, 322));
        if (q > 0 && q < 1) {
            const float x = cx + (hsh(i, 323) * 2 - 1) * wide + sinf(q * 5 + i) * 4, y = base - hsh(i, 324) * tall * 0.7f - q * tall * 0.4f, z = s * (0.5f + hsh(i, 325)) * sinf(q * 3.1416f);
            if (i % 3) {
                disc(x, y, z * 0.55f, z * 0.55f, 3, 6, i & 1 ? a : b);
            } else {
                star(x, y, z * 2, 1.3f, i & 1 ? a : b);
            }
        }
    }
}

/* ---- earth, light and nature ---- */

static void rock(float x, float y, float s, float rot, int seed, Ramp r) {
    float p[9][2];
    for (int i = 0; i < 9; i++) {
        const float a = i * 0.698f, d = 0.72f + 0.36f * hsh(seed, i + 330);
        p[i][0] = cosf(a) * d, p[i][1] = sinf(a) * d * 0.86f;
    }
    poly((const float(*)[2])p, 9, x, y, s, rot, 1, 0.72f, r);
    for (int i = 0; i < 2 && s > 4; i++) { /* its cracks */
        const float a = rot + hsh(seed, i + 340) * 6.28f;
        stroke(x + cosf(a) * s * 0.1f, y + sinf(a) * s * 0.1f, x + cosf(a) * s * 0.62f, y + sinf(a) * s * 0.55f, s * 0.05f, 0.25f, 0.1f, r);
    }
}
static void dust(float x, float s, float q, int seed) { /* thrown up where something heavy moves the ground */
    if (q > 0 && q < 13) {
        for (int i = 0; i < 5; i++) {
            const float u = q / 13, d = (i - 2) * 13 * s * (0.5f + u);
            piece(px, PUFF + (i + seed) % 4, x + d, base - 4 * s * u - 3, (8 + 8 * u) * s, 0.75f, i + u + seed, 0.95f - 0.3f * u, 0.2f + 0.65f * u, 0.4f * u, smoke, 150);
        }
        for (int i = 0; i < 7; i++) {
            const float a = -2.7f + 2.3f * hsh(seed, i + 350), v = (2.2f + 2.6f * hsh(seed, i + 360)) * (0.5f + 0.5f * s), y = base + sinf(a) * v * q + 0.3f * q * q;
            if (y < base + 6) {
                rock(x + cosf(a) * v * q, y, (1.4f + 2.2f * hsh(seed, i + 370)) * s, q * 0.4f, seed + i, blk);
            }
        }
    }
}

/* a stone or a clod: a broken shape of flat sides, those that look up to the left lit and those that look down dark */
static void chunk(float x, float y, float s, float rot, int seed, Uint32 dark, Uint32 mid, Uint32 light) {
    float p[7][2];
    if (s < 0.8f) {
        return;
    }
    for (int i = 0; i < 7; i++) {
        const float a = rot + (i + 0.5f * hsh(seed, i + 500)) * 0.8976f, d = s * (0.74f + 0.4f * hsh(seed, i + 507));
        p[i][0] = x + cosf(a) * d * 1.12f, p[i][1] = y + sinf(a) * d * 0.86f;
    }
    shape((const float(*)[2])p, 7, 0, 0, 1, 1, 0, mid, 0, 0);
    for (int i = 0, j = 6; i < 7 && s > 1.6f; j = i++) {
        const float q[3][2] = {{x - s * 0.12f, y - s * 0.1f}, {p[j][0], p[j][1]}, {p[i][0], p[i][1]}}, l = ((p[i][1] - p[j][1]) * -0.55f + (p[i][0] - p[j][0]) * 0.83f) / (dist(p[i][0] - p[j][0], p[i][1] - p[j][1]) + 0.01f);
        if (l > 0.45f || l < -0.3f) {
            shape(q, 3, 0, 0, 1, 1, 0, l > 0 ? light : dark, 0, 0);
        }
    }
    shape((const float(*)[2])p, 7, 0, 0, 1, 1, 0, 0, blk[0], SDL_min(0.7f, s * 0.2f));
}

/* loose earth round the foot of what came out of it, HALF wide */
static void heap(float x, float b, float half, float s, int seed) {
    const int n = SDL_clamp((int)(half / (3.2f * s)) + 2, 3, 18);
    for (int o = 0; o < 2 && s > 0.15f; o++) {
        for (int i = o; i < n; i += 2) {
            const float u = (i + 0.5f) / n * 2 - 1, z = s * (2.6f + 2.6f * hsh(seed, i + 520)) * (1.15f - 0.5f * u * u);
            chunk(x + u * half, b + 1 + o * 2 * s - z * 0.25f, z, i, seed + i, smoke[0], smoke[1 + (i + seed) % 2], smoke[3]);
        }
    }
}

/* dust that rolls out and up from (x, b), Q pictures old: round clouds lit from above, that shrink away */
static void billow(float x, float b, float wide, float s, float q, float last, int n, int seed) {
    const float u = q / last;
    for (int o = 0; o < 3 && u > 0 && u < 1; o++) { /* the light first and the body over it: only a rim stays lit */
        for (int i = 0; i < n; i++) {
            const float a = (i + 0.5f) / n * 2 - 1, r = s * (0.7f + 0.7f * hsh(seed, i + 540)) * smo(u * 5 + 0.3f) * (1 - smo((u - 0.4f - 0.25f * (1 - fabsf(a)) * (0.6f + 0.4f * hsh(seed, i + 550))) / 0.35f)) * (1.1f - 0.4f * fabsf(a)),
                        X = x + a * wide * (0.55f + 0.5f * sqrtf(u)), Y = b - r * 0.5f - s * u * (0.4f + 1.1f * hsh(seed, i + 560)) * (1.2f - fabsf(a)), m = o == 0 ? r + 0.8f : o == 1 ? r : r * 0.86f - 0.4f, d = o == 2 ? r * 0.13f + 0.5f : 0;
            if (r > 1.6f) {
                line(X + d * 0.6f, Y + d, X + d * 0.6f + 0.1f, Y + d, m, smoke[o == 0 ? 1 : o == 1 ? 5 : 4]);
            }
        }
    }
}

/* stones thrown up from (x, b), Q pictures ago */
static void thrown(float x, float b, float wide, float s, float q, int n, int seed, Ramp r) {
    for (int i = 0; i < n && q > 0; i++) {
        const float a = -2.75f + 2.35f * hsh(seed + i, 570), v = (3.2f + 4 * hsh(seed + i, 571)) * (0.6f + 0.4f * s), y = b + sinf(a) * v * q + 0.55f * q * q;
        if (y < SDL_max(b, base) + 5) {
            chunk(x + (hsh(seed + i, 572) * 2 - 1) * wide + cosf(a) * v * q, y, s * (1.3f + 3.4f * hsh(seed + i, 573) * hsh(seed + i, 574)) * smo((end - 1 - t) / 3), q * 0.45f + i, seed + i, r[1], r[2 + i % 2], r[4]);
        }
    }
}

/* a block torn out of the ground. A point of its front is told by U, 0 to 1 across it, and V, 0 at its foot and 1 at its broken top */
typedef struct {
    float x, b, half, tall, tilt, out, slope, taper; /* OUT of 1 out of the ground, SLOPE of its top, TAPER: how much narrower that is */
    int seed;
} Crag;

static void on_crag(const Crag *c, float u, float v, float back, float *to) {
    const int l = SDL_clamp((int)(v * 4), 0, 3), m = SDL_clamp((int)(u * 5), 0, 4);
    const float f = sat(v * 4 - l), g = u * 5 - m, a = hsh(c->seed, l + 580), b = hsh(c->seed, l + 590), h = hsh(c->seed, m + 600),
                x0 = -1 + c->taper * v + 0.26f * (a + (hsh(c->seed, l + 581) - a) * f - 0.5f), x1 = 1 - c->taper * v + 0.26f * (b + (hsh(c->seed, l + 591) - b) * f - 0.5f),
                top = 1 + c->slope * (u - 0.5f) + 0.24f * (h + (hsh(c->seed, m + 601) - h) * g - 0.5f),
                X = (x0 + (x1 - x0) * u + back * 0.46f) * c->half, Y = (v > 0 ? v * top : v) * c->tall + back * 0.36f * c->half, C = cosf(c->tilt), S = sinf(c->tilt);
    to[0] = c->x + X * C + Y * S, to[1] = c->b + X * S - Y * C + (1 - c->out) * c->tall * 1.35f;
}

/* a piece of it, N corners of U, V and how far back; what is still under the ground isn't drawn */
static void patch(const Crag *c, const float (*p)[3], int n, Uint32 fill, Uint32 edge, float half) {
    float q[64][2], a[2], z[2];
    int m = 0;
    on_crag(c, p[n - 1][0], p[n - 1][1], p[n - 1][2], a);
    for (int i = 0; i < n && m < 62; i++, a[0] = z[0], a[1] = z[1]) {
        on_crag(c, p[i][0], p[i][1], p[i][2], z);
        if ((a[1] > c->b) != (z[1] > c->b)) {
            q[m][0] = a[0] + (z[0] - a[0]) * (c->b - a[1]) / (z[1] - a[1]), q[m++][1] = c->b;
        }
        if (z[1] <= c->b) {
            q[m][0] = z[0], q[m++][1] = z[1];
        }
    }
    if (m > 2) {
        shape((const float(*)[2])q, m, 0, 0, 1, 1, 0, fill, edge, half);
    }
}

static void crack(const Crag *c, float u, float v, float u1, float v1, float w, int seed) { /* one across its front, thinner as it goes */
    float a[2], b[2];
    on_crag(c, u, v, 0, a);
    for (int i = 1; i < 5; i++, a[0] = b[0], a[1] = b[1]) {
        const float f = i / 4.0f, j = i < 4 ? (hsh(seed, i + 610) - 0.5f) * 0.16f : 0;
        on_crag(c, u + (u1 - u) * f + j, v + (v1 - v) * f, 0, b);
        if (a[1] < c->b && b[1] < c->b) {
            line(a[0], a[1], b[0], b[1], w * (1.1f - 0.8f * f), ramp[0]);
        }
    }
}

static void crag(const Crag *c, float split) { /* SPLIT of 1: how far its cracks have run */
    static const float LAYER[6] = {-0.5f, 0, 0.25f, 0.5f, 0.75f, 1};
    static const float DARK[5] = {0.3f, 0.75f, 0.1f, 0.6f, 0};
    const float soil = SDL_min(0.3f, 0.2f * c->half / c->tall), line_w = 0.8f;
    float p[24][3];
    int i, j, s;
    if (c->out <= 0.02f) {
        return;
    }
    for (i = 0; i < 6; i++) { /* the dark side */
        const float v = i < 5 ? 1 - i / 4.0f : -0.5f;
        p[i][0] = p[11 - i][0] = 1, p[i][1] = p[11 - i][1] = v, p[i][2] = 0, p[11 - i][2] = 1;
    }
    patch(c, (const float(*)[3])p, 12, ramp[1], ramp[0], line_w);
    for (i = 0; i < 6; i++) { /* the top, bare earth */
        p[i][0] = p[11 - i][0] = i / 5.0f, p[i][1] = p[11 - i][1] = 1, p[i][2] = 0, p[11 - i][2] = 0.86f + 0.28f * hsh(c->seed, i + 620);
    }
    patch(c, (const float(*)[3])p, 12, alt[3], ramp[0], line_w);
    for (i = 0; i < 18; i++) { /* the front's outline */
        p[i][0] = i < 6 ? 0 : i < 12 ? (i - 6) / 5.0f : 1, p[i][1] = i < 6 ? (i ? (i - 1) / 4.0f : -0.5f) : i < 12 ? 1 : i < 17 ? 1 - (i - 12) / 4.0f : -0.5f, p[i][2] = 0;
    }
    patch(c, (const float(*)[3])p, 18, ramp[3], 0, 0);
    for (s = 0; s < 3; s++) { /* the front: three planes that meet in broken ridges, and the layers of the rock across them */
        for (j = 0; j < 5; j++) {
            for (i = 0; i < 4; i++) {
                const float v = LAYER[j + (i > 1)], w = v < 0 || v > 0.99f || (s == 0 && (i == 0 || i == 3)) || (s == 2 && (i == 1 || i == 2)) ? v : v + 0.13f * (hsh(c->seed, (j + (i > 1)) * 4 + s + (i == 1 || i == 2) + 630) - 0.5f);
                const int r = s + (i == 1 || i == 2);
                p[i][0] = r == 0 ? 0 : r == 3 ? 1 : (r == 1 ? 0.36f : 0.74f) + 0.24f * (hsh(c->seed, j + (i > 1) + r * 8 + 660) - 0.5f), p[i][1] = w, p[i][2] = 0;
            }
            i = 4;
            if (j == 4) { /* up to the broken top */
                const float l = p[3][0], w = p[2][0] - l;
                for (i = 0; i < 6; i++) {
                    p[i + 2][0] = l + w * (1 - i / 5.0f), p[i + 2][1] = 1, p[i + 2][2] = 0;
                }
                i = 8;
            }
            patch(c, (const float(*)[3])p, i, blend(ramp[4 - s], ramp[3 - s], DARK[j]), 0, 0);
        }
    }
    for (i = 0; i < 22; i++) { /* the crust, that hangs over it in lumps */
        const float u = i < 11 ? i / 10.0f : (21 - i) / 10.0f;
        p[i][0] = u, p[i][1] = i < 11 ? 1 : 1 - soil * (0.45f + ((21 - i) & 1 ? 0.9f : 0.2f) * hsh(c->seed, i + 690)), p[i][2] = 0;
    }
    patch(c, (const float(*)[3])p, 22, alt[1], alt[0], 0.5f);
    for (i = 0; i < 4; i++) { /* darker earth in patches on the top */
        const float u = 0.14f + 0.22f * i + 0.1f * hsh(c->seed, i + 720), w = 0.05f + 0.07f * hsh(c->seed, i + 724), d = 0.3f + 0.4f * hsh(c->seed, i + 728);
        const float q[5][3] = {{u - w, 1, d}, {u - w * 0.2f, 1, d + 0.16f}, {u + w, 1, d + 0.08f}, {u + w * 0.7f, 1, d - 0.1f}, {u - w * 0.5f, 1, d - 0.12f}};
        patch(c, q, 5, alt[2], 0, 0);
    }
    if (split > 0) { /* and the cracks, each a Y */
        const float u = 0.42f + 0.2f * (hsh(c->seed, 730) - 0.5f), w = SDL_min(1.6f, c->half * 0.045f) + 0.3f, m = 0.6f - 0.1f * split;
        crack(c, u + 0.06f, 1, u, m, w, c->seed);
        crack(c, u, m, u - 0.3f * split, m - 0.4f * split, w * 0.8f, c->seed + 1);
        crack(c, u, m, u + 0.26f * split, m - 0.46f * split, w * 0.8f, c->seed + 2);
        crack(c, 1, 0.66f, 1 - 0.2f * split, 0.5f, w * 0.7f, c->seed + 3);
    }
    for (i = 0; i < 18; i++) { /* its outline last, over all that */
        p[i][0] = i < 6 ? 0 : i < 12 ? (i - 6) / 5.0f : 1, p[i][1] = i < 6 ? (i ? (i - 1) / 4.0f : -0.5f) : i < 12 ? 1 : i < 17 ? 1 - (i - 12) / 4.0f : -0.5f, p[i][2] = 0;
    }
    patch(c, (const float(*)[3])p, 18, 0, ramp[0], line_w);
}

static void crumbs(const Crag *c, float from, float last, int n) { /* earth and pebbles that keep falling from its edges */
    for (int i = 0; i < n; i++) {
        const float st = from + hsh(c->seed + i, 740) * last, q = t * STEPS / (end - 1) - st;
        float a[2];
        on_crag(c, i & 1 ? 1 - 0.2f * hsh(c->seed + i, 741) : 0.6f * hsh(c->seed + i, 741), 1, 0, a);
        a[0] += (i & 1 ? 0.9f : -0.7f) * q, a[1] += 0.45f * q * q;
        if (q > 0 && a[1] < c->b) {
            chunk(a[0], a[1], (1.2f + 1.7f * hsh(c->seed + i, 742)) * smo((end - 1 - t) / 3), q, i, smoke[0], i % 3 ? smoke[2] : ramp[3], i % 3 ? smoke[4] : ramp[4]);
        }
    }
}

/* a fault along the ground from (x0, y0) to (x1, y1), RUN of 1 as far as it has got, W its half width */
static void rift(float x0, float y0, float x1, float y1, float run, float w, int seed) {
    float p[50][2];
    for (int o = 0; o < 2 && w > 0.3f && run > 0.02f; o++) { /* its broken lip, and the dark in it */
        for (int i = 0; i < 50; i++) {
            const int j = i < 25 ? i : 49 - i;
            const float u = SDL_min(j / 24.0f, run), open = w * sat((run - u) * 5), h = open * (o ? 0.6f : 1) * (0.5f + 0.9f * hsh(seed, i + 750)) * (i < 25 ? -1 : 1);
            p[i][0] = x0 + (x1 - x0) * u + (hsh(seed, j + 860) - 0.5f) * 7, p[i][1] = y0 + (y1 - y0) * u + (j & 1 ? 1 : -1) * SDL_min(w, 4.0f) * (0.2f + 0.9f * hsh(seed, j + 805)) + h + (o ? open * 0.15f : 0);
        }
        shape((const float(*)[2])p, 50, 0, 0, 1, 1, 0, o ? blk[0] : ramp[2], ramp[0], o ? 0 : 0.7f);
    }
}

static void crazed(float l, int n, float w, int seed) { /* cracks that run out from the middle along the ground and fork */
    for (int i = 0; i < n && w > 0.2f; i++) {
        const float a = (i + 0.6f * hsh(seed, i + 800)) * 6.2832f / n, z = l * (0.6f + 0.5f * hsh(seed, i + 810));
        float x = cx, y = base + 3;
        for (int m = 1; m < 5; m++) {
            const float b = a + (hsh(i + seed, m + 820) - 0.5f) * 0.5f, X = cx + cosf(b) * z * m / 4, Y = base + 3 + sinf(b) * z * 0.22f * m / 4;
            line(x, y, X, Y, w * (1.1f - 0.24f * m), ramp[0]);
            if (m == 2) {
                line(X, Y, X + cosf(a + 0.7f) * z * 0.3f, Y + sinf(a + 0.7f) * z * 0.1f, w * 0.4f, ramp[0]);
            }
            x = X, y = Y;
        }
    }
}

static float heave(float q, float last) { /* it bursts out, goes a little too far and settles */
    return q <= 0 ? 0 : q < last ? 1.1f * (1 - (1 - q / last) * (1 - q / last)) : 1 + 0.1f * SDL_max(0.0f, 1 - (q - last) / 3);
}

/* the ground breaks: a block heaves up; three crash together; a fault runs by and plates stand up along it; a great crag rises and splits */
static void fx_quake(void) {
    const float u = t * STEPS / (end - 1), kk = k * (J < 2 ? 1 : 0.86f), go = 23, big = SDL_min(reach, 1.3f);
    Crag c[9];
    int n = 0, i;
    float shake = (F & 1 ? 1 : -1) * k;
    if (t >= end - 1) { /* the last picture is empty */
        return;
    }
    if (J == 0) {
        static const float AT[4][7] = {{-2, 0, 31, 42, -0.1f, 5, 0.12f}, {-45, 1, 16, 21, -0.36f, 8, 0.2f}, {46, 2, 18, 25, 0.32f, 9.5f, -0.2f}, {22, 7, 12, 12, 0.2f, 11, 0}};
        const float up = smo((u + 1) / 5) * smo((go + 6 - u) / 5);
        crazed(76 * k * smo(u / 6), 9, 1.7f * k * up, 1);
        if (u < 7) { /* first the ground swells */
            float p[16][2];
            for (i = 0; i < 16; i++) {
                const float a = i < 11 ? i / 10.0f * 2 - 1 : 1 - (i - 10) / 3.0f;
                p[i][0] = cx + a * 42 * k, p[i][1] = i < 11 ? base + 2 - (1 - a * a) * (23 + 8 * hsh(i, 830)) * k * up : base + 2 + (1 - a * a) * 5 * k;
            }
            shape((const float(*)[2])p, 16, 0, 0, 1, 1, 0, smoke[2], blk[0], 0.9f);
            for (i = 0; i < 5; i++) { /* and splits open at its top */
                const float a = (i - 2) * 0.42f, l = 30 * k * up;
                const float q[4][2] = {{cx - 2.4f * k * up, base - 25 * k * up}, {cx + a * l * 0.7f, base - (15 - 3 * fabsf(a)) * k * up}, {cx + a * l * 1.5f, base - 1}, {cx + a * l * 0.7f + 3 * k * up, base - (18 - 3 * fabsf(a)) * k * up}};
                shape(q, 4, 0, 0, 1, 1, 0, ramp[0], 0, 0);
            }
        }
        for (i = 0; i < 4; i++) {
            c[n++] = (Crag){cx + AT[i][0] * k * side, base + AT[i][1], AT[i][2] * k, AT[i][3] * k, AT[i][4] * side, heave(u - AT[i][5], 4), AT[i][6], 0.1f, i + 1};
        }
    } else if (J == 1) {
        const float hit = 12, in = sat((u - 7) / (hit - 7)), at = in * in * in;
        crazed(96 * k * smo(u / 5), 11, 1.8f * k * smo((go + 6 - u) / 5), 2);
        c[n++] = (Crag){cx + 3 * side, base - 4, 27 * k, 66 * k, 0.08f * side, heave(u - hit, 3), 0.2f, 0.16f, 3};
        for (i = 0; i < 2; i++) { /* two come out leaning away, then slam into each other */
            const float d = i ? 1 : -1;
            c[n++] = (Crag){cx + d * (68 - 30 * at) * k, base + 1 + 2 * i, (i ? 29 : 32) * k, (i ? 40 : 45) * k, d * (0.42f - 0.86f * at), heave(u - 1.5f - i, 4), -0.35f * d, 0.06f, 4 + i};
        }
    } else if (J == 2) {
        const float run = smo(u / 11), shut = smo((30 - u) / 6);
        rift(cx - 172 * side, base + 3, cx + 172 * side, base + 16, run, 5 * shut, 5);
        for (i = 0; i < 7; i++) {
            const float a = i / 3.0f - 1, h = 1 - 0.5f * fabsf(a);
            c[n++] = (Crag){cx + a * 134 * side, base - 7 + i * 2.4f, (18 + 10 * h) * kk, (22 + 44 * h * h) * kk * big, (0.3f + (i & 1 ? 0.1f : -0.12f)) * side, heave(u - 2.5f - i * 1.5f, 3.5f), (i & 1 ? -0.1f : -0.35f) * side, 0.06f, 10 + i};
        }
    } else {
        const float part = smo((u - 13) / 4);
        crazed(150 * smo(u / 5), 13, 2.4f * smo((30 - u) / 5), 3);
        for (i = 0; i < 4; i++) { /* the ground tilts up round it */
            const float d = i & 1 ? 1 : -1;
            c[n++] = (Crag){cx + d * (i < 2 ? 90 : 132), base - 2 + i, (i < 2 ? 30 : 24), (i < 2 ? 46 : 28), d * (0.34f + 0.05f * i), heave(u - 5 - i, 4), -0.3f * d, 0.08f, 20 + i};
        }
        for (i = 0; i < 2; i++) { /* the crag, two halves that lean apart */
            const float d = i ? 1 : -1;
            c[n++] = (Crag){cx + d * (33 + 5 * part), base + 3, 35, (i ? 82 : 98) * big, d * 0.2f * part, sat(smo((u - 1) / 9)) * 1.0f, -0.42f * d, 0.12f, 30 + i};
        }
    }
    for (i = 0; i < n; i++) { /* in the end they sink back, shaking */
        const float st = go - 0.5f + (J == 2 ? i * 0.6f : i * 0.4f), q = sat((u - st) / (J == 3 ? 6.5f : 4.5f));
        c[i].out *= 1 - q * q, c[i].x += q > 0 ? shake : 0;
    }
    for (i = 0; i < n; i++) {
        const float s = c[i].half / 26, st = J == 0 ? (i ? 7 + 1.4f * i : 5) : J == 1 ? (i ? 0.5f + i : 12) : J == 2 ? 2.5f + i * 1.5f : i < 4 ? 5 + i : 1, sink = go + 1 + i * 0.5f;
        if (J == 3 && i == 4 && u > 12) { /* the dark rock at the back of the split */
            const float open = smo((u - 12.5f) / 4), low = c[4].out, top = 82 * big;
            float p[11][2];
            for (int m = 0; m < 11 && low > 0.05f; m++) {
                const float a = m / 5.0f - 1;
                p[m][0] = cx + 5 * open + a * 27 * open * smo(low * 2), p[m][1] = m == 0 || m == 10 ? base + 2 : base + 2 - top * low * open * (0.8f + 0.2f * hsh(m, 845));
            }
            if (low > 0.05f) {
                shape((const float(*)[2])p, 11, 0, 0, 1, 1, 0, ramp[1], ramp[0], 0.8f);
            }
        }
        crag(&c[i], smo((u - st - 3) / 6));
        crumbs(&c[i], st + 2, go - st, 5 + 2 * J);
        if (c[i].out > 0.02f) {
            heap(c[i].x + c[i].half * 0.15f, c[i].b + 1, c[i].half * 1.35f, smo((u - st) / 3) * smo((31 - u) / 4) * SDL_min(k, 1.2f), i * 20);
        }
        billow(c[i].x, c[i].b + 3, c[i].half * 1.7f, 9 * SDL_min(s, 1.4f), u - st, 9, 7, i * 10);
        thrown(c[i].x, c[i].b, c[i].half * 0.7f, SDL_min(s, 1.5f), u - st, 6 + 2 * J, i * 30, ramp);
        billow(c[i].x, c[i].b + 3, c[i].half * 1.6f, 10 * SDL_min(s, 1.4f), u - sink, SDL_min(8.0f, 31 - sink), 8, i * 10 + 5);
    }
    if (J == 1 || J == 3) { /* the blow: where the two meet, or where the crag bursts open */
        const float q = u - (J == 1 ? 12 : 13), y = J == 1 ? base - 34 * k : base - 72 * big;
        thrown(cx, y, 18 * k, 1.5f * k, q, 14 + 4 * J, 300, ramp);
        if (q >= 0 && q < 4) {
            float p[20][2];
            for (i = 0; i < 20; i++) {
                const float r = (i & 1 ? 9 : 24 + 14 * hsh(i, 850)) * k * (1 - 0.2f * q);
                p[i][0] = cosf(i * 0.314f) * r, p[i][1] = sinf(i * 0.314f) * r;
            }
            shape((const float(*)[2])p, 20, cx, y, 1, 1, 0, ramp[5], ramp[2], 1);
            shape((const float(*)[2])p, 20, cx, y, 0.55f, 0.55f, 0, ramp[6], 0, 0);
        }
    }
    for (i = 0; J == 3 && i < (bad ? 6 : 13); i++) { /* rocks rain down and break */
        const float st = 10 + i * 0.95f, q = u - st, x = cx + (hsh(i, 860) * 2 - 1) * 140, s = 7 + 8 * hsh(i, 861), y = -10 + (base + 14) * q * q / 25;
        if (q > 0 && q < 5) {
            chunk(x + q * 2, y, s, q * 0.5f, i + 70, ramp[1], ramp[3], ramp[4]);
        } else if (q >= 5) {
            thrown(x + 10, base + 3, 2, s * 0.16f, q - 5, 5, 400 + i * 6, ramp);
            billow(x + 10, base + 5, s * 1.3f, s * 0.6f, q - 5, SDL_min(6.0f, 26 - st), 4, i);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* rocks that fall on it and break */
static void fx_boulders(void) {
    const int n = bad ? SDL_max(1, many - 1) : many;
    int i, m;
    for (i = 0; i < n; i++) {
        const float st = i * (end - 17) / SDL_max(1, n - 1), q = t - st, s = (i == 0 ? 1.25f : 0.72f + 0.3f * hsh(i, 401)) * k * (good && i == 0 ? 1.35f : 1), R = 23 * s,
                    x = cx + (i ? (hsh(i, 402) * 2 - 1) * (44 + 26 * J) : 0), y1 = i % 3 == 0 ? cy : base - R * 0.6f;
        if (q > 0 && q < 6) {
            const float u = q / 6, y = -30 + (y1 + 30) * u * u;
            for (m = 0; m < 4; m++) {
                const float d = (m - 1.5f) * R * 0.45f;
                stroke(x + d, y - R, x + d, y - R * (2 + 2 * u + hsh(i, m + 403)), 1, 0.25f, 0.5f, ramp);
            }
            rock(x, y, R, q * 0.35f, i + 3, ramp);
        } else if (q >= 6) {
            const float z = q - 6, u = z / 11;
            if (u < 1) {
                if (z < 3) {
                    piece(px, STAR, x, y1, R * (2.1f - 0.3f * z), 1, i, 1.7f, 0.1f, 0, alt, 255);
                }
                ringl(x, y1 + R * 0.4f, R * (1 + 2.4f * smo(u)), R * (0.3f + 0.7f * smo(u)), 2.2f * (1 - u), 0.6f * u, i, 1, alt);
                for (m = 0; m < 6 + 2 * J; m++) {
                    const float a = -3 + 2.9f * hsh(i * 9 + m, 404), v = (2.6f + 3.2f * hsh(i * 9 + m, 405)) * (0.6f + 0.4f * s);
                    rock(x + cosf(a) * v * z, SDL_min(base + 4, y1 + sinf(a) * v * z + 0.34f * z * z), R * (0.2f + 0.26f * hsh(i * 9 + m, 406)) * (1 - 0.6f * u), z * 0.5f, m, ramp);
                }
                for (m = 0; m < 4; m++) {
                    piece(px, PUFF + m, x + (m - 1.5f) * R * (0.7f + u), y1 + R * 0.3f - 5 * u, R * (0.6f + 0.6f * u), 0.85f, m + u, 0.95f, 0.22f + 0.7f * u, 0.5f * u, smoke, 150);
                }
            }
        }
    }
    critical(cx, cy, ramp, alt);
}

/* light bursts into long stars, with a ring that opens round each */
static void fx_rays(void) {
    const int n = bad ? SDL_max(1, many - 1) : many;
    const float life = bad ? 12 : 16;
    int i, m;
    for (i = n - 1; i >= 0; i--) {
        const float *p = J < 2 ? NEAR_AT[i % 4] : WIDE_AT[i % 8], sc = (J < 2 ? 0.95f : J < 3 ? 0.7f : 0.92f) * (bad ? 0.8f : 1), x = cx + (i ? p[0] * sc * side : 0), y = cy + (i ? p[1] * sc * 0.92f : 0),
                    q = t - i * (end - life) / SDL_max(1, n - 1), u = q / life, s = (i ? 48 - 2 * J : 66) * k;
        if (u <= 0 || u >= 1) {
            continue;
        }
        flare(x, y, s * 0.85f, (u - 0.1f) * 1.15f, i & 1 ? alt : ramp);
        for (m = 0; m < (bad ? 6 : 12); m++) {
            const float a = m * 6.2832f / (bad ? 6 : 12) + 0.26f + i + u * 0.5f, in = SDL_max(0.0f, u - 0.35f) * 1.5f;
            spike(px, x, y, a, s * in * in, s * (0.45f + 0.35f * hsh(i, m + 411)) * smo(u * 4), 4 * k * (1 - u), 0.95f - 0.4f * u, m & 1 ? alt : ramp);
        }
        for (m = 0; m < 4; m++) { /* the cross */
            const float in = SDL_max(0.0f, u - 0.5f) * 2, l = m & 1 ? 1.45f : 1;
            spike(px, x, y, m * 1.5708f, s * l * in * in * 0.8f, s * l * smo(u * 5), 5 * k * (1 - 0.8f * u), 1.6f, ramp);
        }
        if (u < 0.6f) {
            piece(px, PUFF + 1, x, y, s * 0.36f * (1 - u), 1, u, 2.4f, 0.12f, 0, ramp, 255);
        }
    }
    if (good) { /* a halo that holds over it all */
        const float g = smo((t - 6) / 6), R = (54 + 8 * J) * k;
        ringl(cx, cy, R * g, R * g * 0.34f, 2.6f, 0.9f * sat((t - end + 8) / 8), t * 0.15f, 1.5f, alt);
        ringl(cx, cy, R * g * 1.12f, R * g * 0.4f, 1, 0.9f * sat((t - end + 8) / 8), -t * 0.15f, 1.1f, ramp);
    }
    motes(bad ? 6 : 14 + 9 * J, 70 + 28 * J, 120, 2.6f, ramp, alt);
    critical(cx, cy, ramp, alt);
}

/* columns of light from the sky, a halo at the foot of each, and feathers */
static void fx_halo(void) {
    static const float AT[5] = {0, -62, 64, -118, 120};
    const int n = SDL_min(bad ? SDL_max(1, many - 1) : many, 5);
    int i, m;
    for (i = n - 1; i >= 0; i--) {
        const float st = i * 3.2f, q = t - st, wear = sat((t - end + 7) / 7), x = cx + AT[i] * side, half = (i ? 13 : 21) * k * (good ? 1.2f : 1), g = smo(q / 4) * (1 - 0.55f * wear), b = base - (i & 1 ? 3 : 0);
        if (q <= 0) {
            continue;
        }
        ringl(x, b, half * (1.4f + 0.7f * smo(q / 8)), half * (0.4f + 0.2f * smo(q / 8)), 2, 0.8f * wear, t * 0.2f, 1.2f, alt);
        for (int y = 0; y < SDL_min(H, (int)(b * Z)); y++) { /* the column: soft streaks that fall */
            const float h = b - (y + 0.5f) / Z, hw = half * g * (0.86f + 0.2f * nz(i * 40, (int)(h * 1.2f + t * 9)));
            for (int X = SDL_max(0, (int)((x - hw) * Z)); X < SDL_min(W, (int)((x + hw) * Z) + 1); X++) {
                const float u = ((X + 0.5f) / Z - x) / hw, v = 1.2f * (1 - u * u) + (nz((int)(u * 22) + i * 31, (int)(h * 0.22f + t * 3)) - 0.5f) * 1.1f - wear * 1.4f;
                if (v > 0.1f) {
                    px[y * W + X] = ramp[SDL_clamp((int)(v * 5.4f), 0, 6)];
                }
            }
        }
        for (m = 0; m < 3; m++) { /* halos that come down it */
            const float c = fmodf(q * 0.11f + m / 3.0f, 1), y = b - (1 - c) * 150;
            if (wear < 0.5f && g > 0.8f) {
                ringl(x, y, half * (1.25f + 0.2f * c), half * 0.36f, 1.6f, 0.15f, m + t * 0.2f, 1.3f, m & 1 ? ramp : alt);
            }
        }
    }
    for (i = 0; i < (bad ? 3 : 6 + 4 * J); i++) { /* feathers */
        const float st = hsh(i, 421) * (end - 14), q = t - st, x = cx + (hsh(i, 422) * 2 - 1) * (56 + 26 * J) + sinf(q * 0.35f + i) * 9, y = cy - 66 + q * 5.2f, a = sinf(q * 0.35f + i) * 0.8f + 0.4f, s = (5 + 3 * hsh(i, 423)) * SDL_min(k, 1.3f);
        if (q > 0 && q < 15) {
            stroke(x, y, x + cosf(a) * s, y + sinf(a) * s, s * 0.32f, s * 0.12f, 1.3f, i & 1 ? ramp : alt);
            stroke(x, y, x - cosf(a) * s, y - sinf(a) * s, s * 0.32f, 0.3f, 1.1f, i & 1 ? ramp : alt);
        }
    }
    motes(bad ? 5 : 12 + 8 * J, 70 + 26 * J, 130, 2.4f, ramp, alt);
    critical(cx, cy, ramp, alt);
}

static void leaf(float x, float y, float s, float rot, float wide, Ramp r) {
    static const float P[8][2] = {{-1, 0}, {-0.45f, -0.42f}, {0.2f, -0.44f}, {0.75f, -0.18f}, {1.1f, 0}, {0.7f, 0.2f}, {0.15f, 0.44f}, {-0.5f, 0.4f}};
    poly(P, 8, x, y, s, rot, wide, 1.05f, r);
    stroke(x - cosf(rot) * s * 0.8f * wide, y - sinf(rot) * s * 0.8f, x + cosf(rot) * s * 0.8f * wide, y + sinf(rot) * s * 0.8f, 0.3f, 0.3f, 1.2f, r);
}

/* ---- vines: each a line of points from its root to its tip, with its half width and how near it is (1 in front, 0 behind) at each ---- */
#define STEM 49
typedef struct {
    float p[STEM][2], w[STEM], s[STEM];
} Stem;

/* a green of the vines (7, dark to light), darker as it is further back and BROWN of 1 like wood */
static Uint32 bark(int i, float near_, float brown) { return blend(blend(ramp[i], smoke[SDL_max(i - 1, 0)], brown), blk[0], 0.62f * (1 - near_)); }

/* a smooth line through the N points C, as much of it as UP of 1, WIDE at its root and pointed at its tip */
static void bend(Stem *v, const float (*c)[2], int n, float up, float wide) {
    for (int i = 0; i < STEM; i++) {
        const float at = (float)i / (STEM - 1), u = at * up * (n - 1);
        const int m = SDL_clamp((int)u, 0, n - 2);
        const float f = u - m, *a = c[SDL_max(m - 1, 0)], *b = c[m], *d = c[m + 1], *e = c[SDL_min(m + 2, n - 1)];
        for (int o = 0; o < 2; o++) {
            v->p[i][o] = 0.5f * (2 * b[o] + (d[o] - a[o]) * f + (2 * a[o] - 5 * b[o] + 4 * d[o] - e[o]) * f * f + (3 * b[o] - a[o] - 3 * d[o] + e[o]) * f * f * f);
        }
        v->w[i] = wide * SDL_min(1.0f, 0.4f + up) * powf(1 - at, 0.75f), v->s[i] = 1;
    }
}

/* its points A to B: a dark edge, a dark body, a lighter one towards the light and the light itself */
static void stem(const Stem *v, int a, int b, float brown) {
    for (int pass = 0; pass < 4; pass++) {
        for (int i = a + 1; i <= b; i++) {
            const float *p = v->p[i - 1], *q = v->p[i], ex = q[0] - p[0], ey = q[1] - p[1], l = dist(ex, ey) + 0.01f, h = (v->w[i] + v->w[i - 1]) / 2, lit = (ey * -0.6f + ex * 0.8f) / l,
                        o = h * lit * (pass == 2 ? 0.26f : pass == 3 ? 0.5f : 0), nx = ey / l * o, ny = -ex / l * o;
            if ((pass == 0 && ((i == a + 1 && a > 0) || (i == b && b < STEM - 1))) || (pass > 1 && h < 0.9f)) {
                continue; /* where it goes behind, its edge stays open */
            }
            const float *e = v->p[SDL_max(i - 2, 0)], *g = v->p[SDL_min(i + 1, STEM - 1)], mx = (9 * (p[0] + q[0]) - e[0] - g[0]) / 16 + nx, my = (9 * (p[1] + q[1]) - e[1] - g[1]) / 16 + ny, /* rounded at its middle */
                        half = pass == 0 ? h + 0.9f : pass == 1 ? h : h * (pass == 2 ? 0.7f : 0.24f);
            const Uint32 color = pass == 0 ? blk[0] : bark(pass == 3 ? 4 : pass, v->s[i], brown);
            if (h < 2) {
                line(p[0] + nx, p[1] + ny, q[0] + nx, q[1] + ny, half, color);
            } else {
                line(p[0] + nx, p[1] + ny, mx, my, half, color), line(mx, my, q[0] + nx, q[1] + ny, half, color);
            }
        }
    }
}

/* a hooked thorn, its point pale */
static void thorn(float x, float y, float a, float l, float w, float near_, float brown) {
    static const float P[7][2] = {{-0.1f, -0.5f}, {0.3f, -0.36f}, {0.66f, -0.1f}, {1, 0.42f}, {0.6f, 0.26f}, {0.28f, 0.3f}, {-0.1f, 0.5f}}, Q[5][2] = {{-0.1f, 0.05f}, {0.6f, 0.02f}, {1, 0.42f}, {0.6f, 0.26f}, {-0.1f, 0.5f}};
    if (l > 1) {
        shape(P, 7, x, y, l, w, a, bark(5, near_, brown * 0.7f), blk[0], 0.6f);
        shape(Q, 5, x, y, l, w, a, bark(3, near_, brown * 0.7f), 0, 0);
    }
}

/* a leaf from its stalk at (x, y): one half in the light and one in the shade, its veins between; OPEN of 1 how wide */
static void foliage(float x, float y, float s, float rot, float open, float near_, float brown) {
    static const float P[13][2] = {{0, 0}, {0.18f, -0.2f}, {0.42f, -0.34f}, {0.66f, -0.3f}, {0.86f, -0.16f}, {1.12f, 0.04f}, {0.84f, 0.17f}, {0.62f, 0.3f}, {0.4f, 0.33f}, {0.18f, 0.2f}, {0, 0}, {0.5f, 0.03f}, {1.12f, 0.04f}};
    static const float LOW[8][2] = {{0, 0}, {0.5f, 0.03f}, {1.12f, 0.04f}, {0.84f, 0.17f}, {0.62f, 0.3f}, {0.4f, 0.33f}, {0.18f, 0.2f}, {0, 0}};
    const float c = cosf(rot), d = sinf(rot);
    if (s < 1.5f) {
        return;
    }
    shape(P, 10, x, y, s, s * open, rot, bark(c > 0 ? 4 : 3, near_, brown), blk[0], 0.7f);
    shape(LOW, 8, x, y, s, s * open, rot, bark(c > 0 ? 2 : 4, near_, brown), 0, 0);
    line(x, y, x + c * s, y + d * s, 0.45f, bark(1, near_, brown));
    for (int i = 0; i < 4 && s > 7; i++) {
        const float u = 0.28f + 0.2f * (i / 2) + 0.05f * (i & 1), o = (i & 1 ? 0.2f : -0.2f) * open;
        line(x + c * s * u, y + d * s * u, x + (c * (u + 0.17f) - d * o) * s, y + (d * (u + 0.17f) + c * o) * s, 0.3f, bark(1, near_, brown));
    }
}

/* what grows on it from A to B: thorns every STEP points, L long, and LEAVES of S on every third */
static void sprout(const Stem *v, int a, int b, int step, float l, float s, float brown) {
    for (int i = SDL_max(a, 1); i <= b && i < STEM - 1; i++) {
        const float r = atan2f(v->p[i + 1][1] - v->p[i - 1][1], v->p[i + 1][0] - v->p[i - 1][0]), d = i / step & 1 ? 1 : -1, z = 0.55f + 0.45f * SDL_min(1.0f, (STEM - i) / 24.0f);
        if (i % step == 0) {
            thorn(v->p[i][0] - sinf(r) * d * v->w[i] * 0.75f, v->p[i][1] + cosf(r) * d * v->w[i] * 0.75f, r + d * 1.25f, l * z, l * 0.52f * z * -d, v->s[i], brown);
        }
        if (s > 0 && i % (step * 3) == step + step / 2) {
            foliage(v->p[i][0] + sinf(r) * d * v->w[i] * 0.7f, v->p[i][1] - cosf(r) * d * v->w[i] * 0.7f, s * z, r - d * (0.9f + 0.2f * sinf(t * 0.4f + i)), 1, v->s[i], brown);
        }
    }
}

/* the stretches of it that are behind (FRONT 0) or in front (1), with what grows on them */
static void strands(const Stem *v, int front, int step, float l, float s, float brown) {
    for (int a = 0, b; a < STEM - 1; a = b) {
        for (b = a + 1; b < STEM - 1 && (v->s[b] > 0.5f) == (v->s[a + 1] > 0.5f); b++) {
        }
        if ((v->s[a + 1] > 0.5f) == front) {
            stem(v, a, b, brown);
            sprout(v, a + 1, b - 1, step, l, s, brown);
        }
    }
}

/* a cut of light, pointed at both ends */
static void gash(float x, float y, float a, float l, float w) {
    static const float P[8][2] = {{-1, 0}, {-0.4f, -0.7f}, {0.05f, -1}, {0.5f, -0.6f}, {1, 0}, {0.45f, 0.7f}, {-0.05f, 1}, {-0.5f, 0.6f}};
    if (w > 0.4f) {
        shape(P, 8, x, y, l, w, a, ramp[5], ramp[3], 0.8f);
        shape(P, 8, x, y, l * 0.8f, w * 0.5f, a, ramp[6], 0, 0);
    }
}

static void adrift(float x, float y, float s, float q, float last, int seed) { /* a leaf that comes off and rocks as it falls */
    if (q > 0 && q < last) {
        const float a = hsh(seed, 870) * 6.28f, v = 2 + 3 * hsh(seed, 871), g = v * 5 * (1 - expf(-q / 5));
        foliage(x + cosf(a) * g * k + sinf(q * 0.5f + seed) * 5, y + sinf(a) * g * k * 0.8f + 1.1f * q, s * smo((last - q) / 4), a + sinf(q * 0.5f + seed) * 1.2f, 0.35f + 0.65f * fabsf(cosf(q * 0.45f + seed)), 1, J == 3 && seed % 3 ? 0.8f : 0);
    }
}

static void furrows(const Stem *v, int seed, float brown) { /* of old bark, where it is thick, and its knots */
    for (int m = 3; m < STEM - 12; m += 2) {
        const float *p = v->p[m], *q = v->p[m + 2], z = (hsh(seed * 50 + m, 900) * 1.2f - 0.6f) * v->w[m], r = atan2f(q[1] - p[1], q[0] - p[0]), x = -sinf(r) * z, y = cosf(r) * z;
        if (v->s[m] < 0.5f && v->s[m] > 0.2f) {
            continue;
        }
        line(p[0] + x, p[1] + y, q[0] + x, q[1] + y, 0.5f, bark(0, v->s[m], brown));
        if (m % 12 == seed % 4 * 3 + 1 && v->s[m] > 0.7f) {
            disc(p[0], p[1], v->w[m] * 0.42f, v->w[m] * 0.5f, 0, 1, blk);
            line(p[0] - v->w[m] * 0.1f, p[1] - v->w[m] * 0.1f, p[0], p[1], v->w[m] * 0.2f, bark(3, 1, brown + 0.2f));
        }
    }
}

/* two tendrils that rear up and lash across it */
static void whips(float u) {
    const float mid = base - cy;
    for (int i = 0; i < 2; i++) {
        static const float REAR[7][2] = {{58, -5}, {76, 26}, {84, 58}, {70, 88}, {46, 92}, {38, 76}, {48, 66}}; /* how far out, and how high */
        const float ACROSS[7][2] = {{58, -5}, {44, 12}, {20, mid - 16 * k}, {-10, mid + 10 * k}, {-38, mid + 36 * k}, {-58, mid + 40 * k}, {-58, mid + 26 * k}};
        const float d = (i ? 1 : -1) * side, st = i * 4, hit = 7.5f + st, off = smo((u - 22 - i) / 6), up = smo((u - st) / 5) * (1 - off);
        float c[7][2];
        Stem v;
        for (int m = 0; m < 7; m++) { /* the tip comes last, as a whip's does */
            const float w = smo((u - hit + 2.5f - m * 0.12f) / 2.6f) * (1 - 0.55f * off), q = u - hit, wave = q > 0 ? sinf(q * 2.2f + m) * expf(-q / 4) * 6 * (m > 0) : 0;
            c[m][0] = cx + d * ((REAR[m][0] + (ACROSS[m][0] - REAR[m][0]) * w) * (m ? k : 1) + (m > 0 && w < 0.1f ? 3 * sinf(u * 0.9f + m) : 0)), c[m][1] = base - (REAR[m][1] * k + (ACROSS[m][1] - REAR[m][1] * k) * w) + wave;
        }
        if (up > 0.02f) {
            bend(&v, (const float(*)[2])c, 7, up, 3.8f * k);
            stem(&v, 0, STEM - 1, 0);
            sprout(&v, 5, STEM - 5, 6, 4.2f * k, 11 * k * up, 0);
            heap(c[0][0], base + 3, 10, 0.75f * smo(u - st) * smo((31 - u) / 3), i * 30 + 7);
        }
        billow(c[0][0], base + 4, 15, 6, u - st, 7, 5, i);
    }
    for (int i = 0; i < 2; i++) {
        const float q = u - 7.5f - i * 4, d = (i ? 1 : -1) * side;
        if (q >= 0 && q < 5) {
            gash(cx, cy, atan2f(-52, -84 * d), 62 * k * smo(0.5f + q / 3), 5.5f * k * (1 - q / 5));
        }
        for (int m = 0; m < 5; m++) {
            adrift(cx, cy, 9 * k, q, 13, i * 9 + m);
        }
    }
}

/* a vine that climbs round it, and a thin one after it; they tighten and show their thorns */
static void coil(float u) {
    const float off = smo((u - 23) / 7), grip = smo((u - 14) / 2.5f) * (1 - off), tall = (base - cy) + 52 * k, throb = grip * sinf((u - 14) * 1.4f) * 1.6f;
    Stem v[2];
    for (int o = 0; o < 2; o++) {
        const float up = smo((u - o * 3) / 12) * (1 - off), turns = o ? 2.5f : 2.9f;
        for (int i = 0; i < STEM; i++) { /* no two turns alike: each leans its own way */
            const float at = (float)i / (STEM - 1), h = at * up, a = (SDL_max(h - 0.03f, 0.0f) * turns + (o ? 0.8f : 0.34f)) * 6.2832f * side, lean = 9 * sinf(h * 9 + 1 + o * 2),
                        R = (54 - 20 * h + 6 * sinf(h * 17 + o) - (14 - 4 * h) * grip * smo(h * 6) + 10 * off + throb) * k * (1 - smo((h - 0.86f) * 6) * 0.55f);
            v[o].p[i][0] = cx + cosf(a) * R + 3 * sinf(h * 7), v[o].p[i][1] = base - 2 - h * (tall - 14) - 8 * smo(h * 14) + sinf(a) * R * 0.27f + cosf(a) * lean * k * smo(h * 5), v[o].w[i] = (o ? 2.8f : 7) * k * SDL_min(1.0f, 0.3f + up) * (1 - 0.35f * smo(at * 5)) * powf(1 - at, 0.8f), v[o].s[i] = sat(0.5f + 0.9f * sinf(a));
        }
    }
    for (int o = 0; o < 4; o++) {
        if (u > (o & 1) * 3 + 0.5f && off < 0.97f) {
            strands(&v[o & 1], o > 1, o & 1 ? 4 : 3, (o & 1 ? 4 : 5 + 7 * grip) * k, o > 1 ? (o & 1 ? 9 : 14) * k : 0, 0);
        }
        if (o & 1) { /* the thin one's root is behind */
            const int w = o == 1;
            heap(v[w].p[0][0], base + (w ? -14 : 14) * k, (w ? 8 : 17) * k, (w ? 0.7f : 1.2f) * smo(u - w * 3) * smo((31 - u) / 3), 9 + w);
            billow(v[w].p[0][0], base + (w ? -13 : 15) * k, 20 * k, 8, u - w * 3, 8, 6, 3 + w);
        }
    }
    for (int i = 0; i < 6; i++) { /* where they bite */
        const float q = u - 15.5f - i * 0.8f, y = cy + (i - 2.5f) * 15 * k * (i & 1 ? 1 : -1);
        if (q > 0 && q < 4) {
            gash(cx + (i & 1 ? 20 : -20) * k, y, (i & 1 ? -0.5f : 0.5f) + 0.3f * hsh(i, 880), 19 * k * smo(0.4f + q / 2), 3.4f * k * (1 - q / 4));
        }
        adrift(cx + (i & 1 ? 26 : -26) * k, y, 11 * k, q, 14, i + 20);
    }
}

/* thick roots that break the ground in a ring and close over it as a cage, then drive their spikes in */
static void cage(float u) {
    const float shut = smo((u - 9) / 4), off = smo((u - 24) / 6.5f), tall = (base - cy) + 58 * k, bite = smo((u - 14) / 2.5f) * (1 - smo((u - 23) / 3));
    for (int o = 0; o < 2; o++) {
        for (int i = 0; i < 9; i++) { /* those behind first, from the sides in */
            static const float AT[9] = {-0.95f, 0.92f, -0.42f, 0.4f, 0, -1, 1, -0.46f, 0.5f};
            const float a = AT[i], st = 0.5f + (i % 5) * 1.1f, up = smo((u - st) / 8) * (1 - off), open = (1 - shut) * 34 * (a < 0 ? -1 : 1) * (0.4f + 0.6f * fabsf(a)), b = base + (i < 5 ? -11 : 5) + 6 * (1 - fabsf(a)) * (i < 5 ? -1 : 1), near_ = i < 5 ? 0.12f : 1,
                        wide = (i < 5 ? 6.5f : 9.5f) * k * SDL_min(1.0f, 0.86f + 0.2f * hsh(i, 890)), z = (hsh(i, 891) * 2 - 1) * 11 * k; /* Z: no two bend alike */
            const float c[6][2] = {{cx + a * 66 * k, b - wide * 0.4f}, {cx + a * 84 * k + open * 0.3f + z, b - tall * 0.24f}, {cx + a * 78 * k + open - z, b - tall * 0.52f}, {cx + a * 52 * k + open * 1.7f + z * 1.6f, b - tall * 0.8f},
                                   {cx + a * 14 * k + open * 2.1f, b - tall * (1.02f - 0.1f * (1 - shut))}, {cx - a * 26 * k + open * 2.2f + (a == 0 ? 9 : 0), b - tall * (1.08f - 0.24f * (1 - shut))}};
            Stem v;
            if ((i < 5) != (o == 0) || up <= 0.07f) {
                continue;
            }
            bend(&v, c, 6, up, wide);
            for (int m = 0; m < STEM; m++) { /* gnarled: it swells at its knots */
                v.w[m] *= 1 + 0.2f * sinf(m * 0.9f + i) * hsh(i, m / 7 + 895), v.s[m] = near_;
            }
            stem(&v, 0, STEM - 1, 0.62f);
            furrows(&v, i, 0.6f);
            for (int m = 9; m < STEM - 6; m += 7) { /* the spikes, that turn in and grow as it closes; moss leaves on the other side */
                const float r = atan2f(v.p[m + 1][1] - v.p[m - 1][1], v.p[m + 1][0] - v.p[m - 1][0]), d = (a == 0 ? m & 1 : a < 0) ? 1 : -1, l = (7 + 21 * bite) * k * SDL_min(1.0f, up * 1.4f) * (1 - 0.4f * m / STEM);
                thorn(v.p[m][0] - sinf(r) * d * v.w[m] * 0.6f, v.p[m][1] + cosf(r) * d * v.w[m] * 0.6f, r + d * 1.35f, l, (4 + 4 * bite) * k * d, near_, 0.35f);
                if (near_ > 0.5f && m % 2) {
                    foliage(v.p[m + 2][0], v.p[m + 2][1], 13 * k * up, r - d * 1.2f, 1, 1, 0);
                }
            }
            heap(c[0][0], b + 3, wide * 1.9f, 1.25f * smo(u - st) * smo((31 - u) / 3), i * 11);
            billow(c[0][0], b + 4, wide * 2.4f, 9, u - st, 8, 5, i);
            thrown(c[0][0], b, 6, 1.1f, u - st, 5, i * 9, smoke);
        }
    }
    for (int i = 1; i < 7; i++) {
        const float q = u - 15 - (i & 3) * 0.7f, d = i & 1 ? 1 : -1, y = cy + (i - 3.5f) * 12 * k;
        if (q > 0 && q < 4) {
            gash(cx + d * 22 * k, y, d * 0.1f * (i - 3.5f), 20 * k * smo(0.4f + q / 2), 3.6f * k * (1 - q / 4));
        }
    }
}

/* a trunk of three that plait themselves up it, bramble all round, and thorns as long as a lance that run it through; it withers and bursts */
static void bramble(float u) {
    const float brown = smo((u - 20) / 4), burst = u - 25.5f, tall = (base - cy) + 74 * k, up = smo(u / 10), grip = smo((u - 10) / 3);
    int i, m, o;
    if (burst < 0) {
        Stem v[3], b[10], horn;
        for (i = 0; i < 10; i++) { /* the bramble: hoops that spring from the ground and come down again further out */
            const float d = i & 1 ? 1 : -1, x0 = cx + d * (20 + 9 * (i / 2)), l = (52 + 13 * (i / 2)), h = (74 - 8 * (i / 2) + 16 * hsh(i, 910)), g = smo((u - 3 - i * 0.7f) / 7);
            const float c[6][2] = {{x0, base - 4}, {x0 + d * l * 0.12f, base - h * 0.6f}, {x0 + d * l * 0.45f, base - h}, {x0 + d * l * 0.85f, base - h * 0.74f}, {x0 + d * l, base - h * 0.3f}, {x0 + d * l * 0.8f, base - h * 0.05f}};
            bend(&b[i], c, 6, g, 4.6f);
            for (m = 0; m < STEM; m++) {
                b[i].s[m] = i % 4 < 2 ? 0.1f : 1;
            }
        }
        for (i = 0; i < 3; i++) {
            for (m = 0; m < STEM; m++) {
                const float at = (float)m / (STEM - 1), h = at * up, a = h * 10 + i * 2.0944f, top = SDL_max(0.0f, h - 0.8f) * 5, R = (25 - 7 * grip - 9 * h) * k * (1 + 0.3f * smo((0.18f - h) * 6));
                v[i].p[m][0] = cx + sinf(a) * R * (1 - 0.6f * SDL_min(top, 1.0f)) + (i - 1) * 24 * k * top * top, v[i].p[m][1] = base - 6 - h * tall + (i != 1 ? 10 * top * top * top : -6 * top), v[i].w[m] = 8 * k * SDL_min(1.0f, 0.4f + up) * powf(1 - at, 0.62f), v[i].s[m] = sat(0.5f + 0.6f * cosf(a));
            }
        }
        for (o = 0; o < 2; o++) {
            for (i = 0; i < 10; i++) {
                if (u > 3 + i * 0.7f && (i % 4 >= 2) == o) {
                    stem(&b[i], 0, STEM - 1, brown);
                    sprout(&b[i], 3, STEM - 4, 4, 7, 13 * (1 - 0.5f * brown), brown);
                }
            }
            for (i = 0; o && i < 4; i++) { /* the great thorns, that come out of the ground on both sides and run it through: its nearer strands pass over them */
                const float d = i & 1 ? 1 : -1, q = u - 12 - i * 1.1f, x = cx + d * (i < 2 ? 128 : 92), h = (i < 2 ? 66 : 118) * k;
                const float c[4][2] = {{x, base - 4}, {x - d * (i < 2 ? 42 : 24), base - h * 0.4f}, {cx + d * (i < 2 ? 20 : 26), base - h * 0.76f}, {cx - d * (i < 2 ? 70 : 42) * k, base - h * 1.08f}};
                if (q > 0) {
                    bend(&horn, c, 4, smo(q / 2.4f), 9 * k);
                    for (m = 0; m < STEM; m++) { /* straight-sided, as a thorn is */
                        horn.w[m] = 9 * k * SDL_min(1.0f, 0.3f + q / 2.4f) * (1 - (float)m / (STEM - 1));
                    }
                    stem(&horn, 0, STEM - 1, brown * 0.8f);
                    for (m = STEM / 3; m < STEM - 1; m++) { /* pale towards the point */
                        line(horn.p[m][0], horn.p[m][1], horn.p[m + 1][0], horn.p[m + 1][1], horn.w[m] * (0.05f + 0.8f * (m - STEM / 3) / (STEM * 2 / 3)), bark(5, 1, brown * 0.8f));
                    }
                    heap(x, base + 3, 18, 1.6f, i + 40);
                    if (q < 4) {
                        gash(cx + d * 8, base - h * 0.86f, 1.5708f - d * 0.5f, 36 * k * smo(0.4f + q / 2), 5 * k * (1 - q / 4));
                    }
                }
            }
            for (i = 0; i < 3; i++) {
                strands(&v[i], o, 5, 9 * k, o ? 16 * k * (1 - 0.4f * brown) : 0, brown);
                if (o) {
                    furrows(&v[i], i + 3, brown * 0.7f);
                }
            }
        }
    }
    heap(cx, base + 2, 62 * k, 1.7f * smo(u / 2) * smo((31 - u) / 4), 3);
    billow(cx, base + 6, 70 * k, 12, u, 9, 11, 1);
    thrown(cx, base, 40, 1.3f, u, 14, 5, smoke);
    for (i = 0; i < 84 && burst > -0.4f; i++) { /* splinters, and the leaves */
        const float q = burst + 0.4f, a = i * 2.399f, v = (6 + 11 * hsh(i, 920)) * k, g = v * 3 * (1 - expf(-q / 3)), low = i % 5 < 2, h = hsh(i, 921) * tall * (low ? 0.35f : 1), s = (7 + 13 * hsh(i, 922)) * k * smo((6 - q) / 4);
        static const float P[5][2] = {{-1, 0.1f}, {-0.3f, -1}, {1, -0.2f}, {0.2f, 0.9f}, {-0.5f, 0.6f}}, LIT[4][2] = {{-0.8f, 0}, {-0.3f, -0.8f}, {0.9f, -0.2f}, {0, 0.1f}};
        const float x = cx + (hsh(i, 923) * 2 - 1) * (low ? 105 : 26 * k) + cosf(a) * g, y = base - h + sinf(a) * g * 0.7f + 0.5f * q * q;
        if (s > 1 && i % 3) {
            shape(P, 5, x, y, s, s * 0.2f, a + q * 0.3f, smoke[1 + i % 3], blk[0], 0.7f);
            shape(LIT, 4, x, y, s, s * 0.2f, a + q * 0.3f, smoke[3 + i % 3], 0, 0);
        } else if (s > 1) {
            foliage(x, y, s, a + q * 0.4f, 0.4f + 0.6f * fabsf(cosf(q + i)), 1, i % 2 ? 0.9f : 0.15f);
        }
    }
}

static void fx_vines(void) {
    static void (*const HOW[4])(float) = {whips, coil, cage, bramble};
    if (t < end - 1) { /* the last picture is empty */
        HOW[SDL_clamp(J, 0, 3)](t * STEPS / (end - 1));
    }
    critical(cx, cy, ramp, alt);
}

/* a storm of leaves that cut as they turn round it */
static void fx_leaves(void) {
    const int n = bad ? 12 + 3 * J : 26 + 12 * J + (good ? 14 : 0);
    int i;
    for (i = 0; i < 2 + J; i++) { /* the air that carries them */
        const float q = (t - i * 3) / (end - 6), a = i * 2.1f + t * 0.35f, R = (44 + 16 * i) * k;
        if (q > 0 && q < 1) {
            ringl(cx, cy + (i - 1) * 13 * k, R * smo(q * 3), R * 0.34f * smo(q * 3), 1.5f, 0.45f + 0.4f * q, a, 0.9f, ramp);
        }
    }
    for (i = 0; i < n; i++) {
        const float st = hsh(i, 451) * 6, life = end - st - 4 * hsh(i, 452), q = (t - st) / life, a = i * 2.399f + q * (7 + 3 * hsh(i, 453)) * side, R = (12 + (58 + 22 * J) * hsh(i, 454) * smo(q * 2.5f) + 60 * SDL_max(0.0f, q - 0.75f)) * k,
                    x = cx + cosf(a) * R * 1.15f, y = cy + sinf(a) * R * 0.55f + (hsh(i, 455) * 2 - 1) * 34 * k - q * 16, s = (7 + 6 * hsh(i, 456)) * SDL_min(k, 1.35f) * smo(q * 6) * smo((1 - q) * 5);
        if (q > 0 && q < 1 && s > 0.8f) {
            stroke(x, y, cx + cosf(a - 0.3f * side) * R * 1.15f, y + (sinf(a - 0.3f * side) - sinf(a)) * R * 0.55f, 0.7f, 0.2f, 0.5f, ramp);
            leaf(x, y, s, a + 1.57f + q * 9, 0.45f + 0.55f * fabsf(cosf(q * 13 + i)), i % 3 ? ramp : alt);
        }
    }
    for (i = 0; i < (bad ? 2 : SDL_min(many, 8)); i++) { /* and the cuts */
        const float *p = J < 2 ? NEAR_AT[i % 4] : WIDE_AT[i], q = t - 3 - i * (end - 14) / SDL_max(1, many - 1), a = i * 2.2f + 0.5f, l = 40 * k * smo(q / 3);
        if (q > 0 && q < 8) {
            const float x = cx + p[0] * 0.7f * side, y = cy + p[1] * 0.7f, in = smo((q - 3) / 5);
            stroke(x - cosf(a) * l * (1 - 2 * in), y - sinf(a) * l * (1 - 2 * in), x + cosf(a) * l, y + sinf(a) * l, 0.3f, 2.6f * k * (1 - 0.7f * in), 1.6f, i & 1 ? alt : ramp);
        }
    }
    if (good) {
        flare(cx, cy, 84 * k, (t - 4) / 12, alt);
    }
    critical(cx, cy, ramp, alt);
}

/* ---- the states a technique leaves its target in ---- */

/* a skull, OPEN of 1 its mouth */
static void skull(float x, float y, float s, float open, Ramp r) {
    static const float HEAD[14][2] = {{-0.5f, -0.95f}, {0.5f, -0.95f}, {0.92f, -0.55f}, {1, -0.05f}, {0.82f, 0.32f}, {0.55f, 0.42f}, {0.5f, 0.72f}, {0, 0.78f}, {-0.5f, 0.72f}, {-0.55f, 0.42f}, {-0.82f, 0.32f}, {-1, -0.05f}, {-0.92f, -0.55f}, {-0.7f, -0.8f}},
                       JAW[6][2] = {{-0.48f, 0}, {0.48f, 0}, {0.42f, 0.36f}, {0.2f, 0.46f}, {-0.2f, 0.46f}, {-0.42f, 0.36f}};
    if (s < 2) {
        return;
    }
    poly(JAW, 6, x, y + s * (0.6f + 0.35f * open), s, 0, 1, 0.9f, r);
    poly(HEAD, 14, x, y, s, 0, 1, 1.15f, r);
    for (int i = -1; i < 2; i += 2) {
        disc(x + i * s * 0.42f, y - s * 0.02f, s * 0.29f, s * 0.31f, 0, 0, blk);
        disc(x + i * s * 0.42f, y, s * 0.1f, s * 0.1f, 5, 6, alt);
        stroke(x + i * s * 0.2f, y + s * 0.52f, x + i * s * 0.2f, y + s * 0.74f, s * 0.035f, s * 0.035f, 0, blk);
    }
    stroke(x, y + s * 0.2f, x, y + s * 0.34f, s * 0.05f, s * 0.12f, 0, blk);
}

static void bubble(float x, float y, float s, float u, int seed) { /* it swells, and bursts at the end */
    if (u <= 0 || u >= 1) {
        return;
    }
    if (u < 0.82f) {
        s *= smo(u * 3);
        disc(x, y, s, s, 0, 3, ramp);
        ringl(x, y, s, s, 0.8f, 0, 0, 1.1f, ramp);
        disc(x - s * 0.35f, y - s * 0.4f, s * 0.24f, s * 0.2f, 6, 6, ramp);
    } else {
        for (int i = 0; i < 5; i++) {
            const float a = i * 1.257f + seed, d = s * (0.9f + 5 * (u - 0.82f));
            drop(x + cosf(a) * d, y + sinf(a) * d, cosf(a), sinf(a), s * 0.17f, ramp);
        }
    }
}

/* poison (19): it bubbles up round it, and a skull comes out of the fumes; (51), each turn's, the bubbles alone */
static void fx_poison(void) {
    const int n = (bad ? 6 : 9 + 5 * J) * (look ? 1 : 2) + (good ? 8 : 0);
    int i;
    puffs(bad ? 4 : 7 + 3 * J, cx, base - 6, 40 + 12 * J, 58 * k, 17 * k, 0, end - 3, ramp, 150);
    puffs(bad ? 3 : 5 + 2 * J, cx, cy + 8, 34 + 10 * J, 30, 13 * k, 3, end - 5, blk, 130);
    for (i = 0; i < n; i++) {
        const float st = hsh(i, 501) * (end - 13), u = (t - st) / (9 + 5 * hsh(i, 502));
        bubble(cx + (hsh(i, 503) * 2 - 1) * (40 + 17 * J) + sinf(u * 6 + i) * 3, base - 4 - u * (34 + 62 * hsh(i, 504)) * k, (2.2f + 5.4f * hsh(i, 505) * hsh(i, 505)) * SDL_min(k, 1.35f), u, i);
    }
    if (look == 0) {
        const float q = t - (bad ? 6 : 5), rise = smo(q / 9);
        if (t < end - 1) {
            skull(cx, cy + 14 - 22 * rise, (17 + 2 * J) * k * pop(q * 0.8f) * smo((end - 1 - t) / 4), 0.4f + 0.5f * sinf(t * 0.9f), alt); /* the status icon's green */
        }
    }
    critical(cx, cy, ramp, alt);
}

/* the way from A to B, U of 1, for a colour */
static Uint32 between(Uint32 a, Uint32 b, float u) {
    Uint32 c = 0xFF000000;
    for (int i = 0; i < 24; i += 8) {
        c |= (Uint32)((a >> i & 255) + ((float)(b >> i & 255) - (float)(a >> i & 255)) * sat(u) + 0.5f) << i;
    }
    return c;
}

/* the whole picture goes as one thing, LEFT of 1 of it to be seen */
static void fade(float left) {
    if (left >= 1) {
        return;
    }
    for (int i = 0; i < W * H; i++) {
        if (px[i] != 0) {
            const Uint32 a = (Uint32)((px[i] >> 24) * sat(left));
            px[i] = a < 24 ? 0 : a << 24 | (px[i] & 0xFFFFFF);
        }
    }
}

/* a flat closed shape whose outline runs smoothly through N points (up to 40; one given twice is a corner): FILL, only where the picture is ON
   (0: anywhere), and a line of EDGE, HALF its width */
static void curve(const float (*p)[2], int n, float x0, float y0, float sx, float sy, float rot, Uint32 fill, Uint32 on, Uint32 edge, float half) {
    const float c = cosf(rot), d = sinf(rot);
    float q[200][2], by0 = 1e9f, by1 = -1e9f, at[48];
    int m = 0;
    n = SDL_min(n, 40);
    for (int i = 0; i < n; i++) {
        const float *a = p[(i + n - 1) % n], *b = p[i], *e = p[(i + 1) % n], *f = p[(i + 2) % n];
        for (int j = 0; j < 5; j++, m++) {
            const float u = j / 5.0f;
            float v[2];
            for (int o = 0; o < 2; o++) {
                v[o] = 0.5f * (2 * b[o] + (e[o] - a[o]) * u + (2 * a[o] - 5 * b[o] + 4 * e[o] - f[o]) * u * u + (3 * b[o] - a[o] - 3 * e[o] + f[o]) * u * u * u);
            }
            v[0] *= sx, v[1] *= sy;
            q[m][0] = x0 + v[0] * c - v[1] * d, q[m][1] = y0 + v[0] * d + v[1] * c;
            by0 = SDL_min(by0, q[m][1]), by1 = SDL_max(by1, q[m][1]);
        }
    }
    for (int y = SDL_max(0, (int)(by0 * Z)); fill != 0 && y < SDL_min(H, (int)(by1 * Z) + 1); y++) {
        const float Y = (y + 0.5f) / Z;
        int k0 = 0;
        for (int i = 0, j = m - 1; i < m; j = i++) {
            if ((q[i][1] > Y) != (q[j][1] > Y) && k0 < 48) {
                const float v = q[i][0] + (q[j][0] - q[i][0]) * (Y - q[i][1]) / (q[j][1] - q[i][1]);
                int o = k0++;
                for (; o > 0 && at[o - 1] > v; o--) {
                    at[o] = at[o - 1];
                }
                at[o] = v;
            }
        }
        for (int i = 0; i + 1 < k0; i += 2) {
            for (int x = SDL_max(0, (int)(at[i] * Z + 0.5f)); x < SDL_min(W, (int)(at[i + 1] * Z + 0.5f)); x++) {
                if (on == 0 || px[y * W + x] == on) {
                    px[y * W + x] = fill;
                }
            }
        }
    }
    for (int i = 0, j = m - 1; half > 0 && i < m; j = i++) {
        line(q[j][0], q[j][1], q[i][0], q[i][1], half, edge);
    }
}

/* a fold: a thin line bent through a middle point, that comes to nothing at both its ends */
static void fold(float x0, float y0, float x1, float y1, float x2, float y2, float w, Uint32 color) {
    for (int i = 0; i < 12; i++) {
        const float u = i / 12.0f, v = (i + 1) / 12.0f, a = 1 - u, b = 1 - v;
        line(a * a * x0 + 2 * a * u * x1 + u * u * x2, a * a * y0 + 2 * a * u * y1 + u * u * y2, b * b * x0 + 2 * b * v * x1 + v * v * x2, b * b * y0 + 2 * b * v * y1 + v * v * y2,
             w * (0.35f + 0.65f * sinf((u + v) * 1.5708f)), color);
    }
}

/* a shaft of light from L0 to L1 of (x, y) along ANG, HALF its width where it is widest: a point at both its ends */
static void shaft(float x, float y, float ang, float l0, float l1, float half, Uint32 color, float alpha) {
    const float c = cosf(ang), s = sinf(ang), ax = x + c * l0, ay = y + s * l0, bx = x + c * l1, by = y + s * l1;
    for (int Y = SDL_max(0, (int)((SDL_min(ay, by) - half) * Z)); Y < SDL_min(H, (int)((SDL_max(ay, by) + half) * Z) + 1); Y++) {
        const float dy = (Y + 0.5f) / Z - ay, mid = fabsf(s) > 0.05f ? ax + dy * c / s : (ax + bx) / 2, wide = fabsf(s) > 0.05f ? half / fabsf(s) + 1 : 1e4f; /* the row's stretch inside it */
        for (int X = SDL_max(0, (int)(SDL_max(SDL_min(ax, bx) - half, mid - wide) * Z)); X < SDL_min(W, (int)(SDL_min(SDL_max(ax, bx) + half, mid + wide) * Z) + 1); X++) {
            const float dx = (X + 0.5f) / Z - ax, u = (dx * c + dy * s) / (l1 - l0 + 0.01f), v = fabsf(dy * c - dx * s);
            const float w = half * 2.6f * sqrtf(sat(u)) * (1 - u); /* widest at a third of it */
            if (u > 0 && u < 1 && v < w) {
                over(X, Y, color, alpha * (1 - 0.7f * u) * (v < w * 0.45f ? 1.5f : 1));
            }
        }
    }
}

/* the time as if it were never cut short: a weak one is over sooner */
static float T0(float at) { return at * STEPS / end; }

/* a broken spark L long from (x, y): it creeps out as far as GROW of 1 and is gone up to EAT; bright at its root and dark at its tip, with side
   sparks (FORKS deep) and knots of light where it bends */
static void zap(float x, float y, float a, float l, float w, float grow, float eat, int seed, int forks, float heat, Ramp r) {
    const int m = SDL_clamp((int)(l / 5.5f), 2, 22), beat = F / 3 * 31;
    float X = x, Y = y;
    for (int i = 0; i < m && i < grow * m; i++) {
        const float u = (i + 0.5f) / m, kink = (hsh(seed, i + 1400) - 0.5f) * 1.5f + (hsh(seed + beat, i + 1450) - 0.5f) * 0.8f, s = l / m * (0.7f + 0.6f * hsh(seed, i + 1500)), b = a + kink,
                    nx = X + cosf(b) * s, ny = Y + sinf(b) * s, thin = w * (1 - 0.65f * u);
        if (u >= eat) {
            const int lv = SDL_clamp((int)((4.9f - 3.4f * u) * heat + hsh(seed + beat, i + 1550)), 1, 6);
            line(X, Y, nx, ny, thin + 0.4f, r[0]);
            line(X, Y, nx, ny, thin, r[lv]);
            if (hsh(seed, i + 1600) < 0.3f && u < 0.85f) {
                line(nx, ny, nx, ny, thin + 0.55f, r[SDL_min(lv + 2, 6)]);
            }
        }
        if (forks > 0 && i > 0 && hsh(seed, i + 1650) < 0.42f) {
            zap(nx, ny, a + (hsh(seed, i + 1700) < 0.5f ? -1 : 1) * (0.45f + 0.5f * hsh(seed, i + 1750)), l * (0.26f + 0.34f * (1 - u)), w * 0.75f, (grow - u) * 2.2f, (eat - u) * 2.2f, seed * 7 + i + 1, forks - 1,
                  heat * (1 - 0.45f * u), r);
        }
        X = nx, Y = ny;
    }
}

/* paralysis (20): a snap in its middle; broken sparks creep out over the body, jerk and rest, and what is left of them flees up and down. The
   stages add ropes across it, then roots out of the ground, and last a whole net that closes on it, stands still an instant and bursts */
static void fx_jolts(void) {
    const float T = t * STEPS / end, z = SDL_max(k, 0.95f), R = (62 + 5 * J) * z, burst = J == 3 && !bad ? 19 : 99;
    const int n = 6 + (J > 0) * 2 + (good ? 2 : 0) - bad, still = J == 3 && T >= 16 && T < 19, rest = J < 3 && F / 3 == 4;
    int i, m;
    if (rest) { /* between two spasms only its knots glow */
        for (i = 0; i < 9 + 3 * J; i++) {
            const float a = i * 2.399f, d = R * 0.75f * hsh(i, 1301);
            zap(cx + cosf(a) * d, cy + sinf(a) * d * 1.1f, a, 13 * k, 0.6f, 1, 0, i + 900, 1, 0.9f, i % 3 ? ramp : alt);
        }
    }
    if (J > 1 && T < burst) { /* roots that climb out of the ground */
        for (i = 0; i < 6; i++) {
            const float q = (T - 4 - i * 0.7f) / 7, x = cx + (i - 2.5f) * 25 * k * 0.8f;
            if (q > 0 && !rest) {
                zap(x, base + 5, -1.57f + (cx - x) * 0.006f, (66 + 24 * hsh(i, 1302)) * k * reach, 0.95f, q, (T - 21) / 8, i + 300, 1, 1.2f, i & 1 ? alt : ramp);
            }
        }
    }
    for (i = 0; i < n && T < SDL_min(burst, 23.0f) && !rest; i++) { /* those born in the middle, each a net of its own */
        const float a = (i & 1 ? 1.5708f : -1.5708f) + ((i / 2 + 0.5f) / ((n + 1) / 2) - 0.5f) * 2.5f + 0.4f * (hsh(i, 1303) - 0.5f), st = i % 3 * 0.8f, q = (T - 1 - st) / 6;
        zap(cx + cosf(a) * 4, cy + sinf(a) * 4, a, R * (0.95f + 0.4f * hsh(i, 1304)) * (0.62f + 0.4f * fabsf(sinf(a))), 0.8f + 0.12f * J, q, (T - 15 - st) / 8, i + 10, J < 2 ? 2 : 1, still ? 2 : 1.15f, i % 3 == 1 ? alt : ramp);
    }
    if (J > 0 && T > 6 && T < SDL_min(burst, 22.0f) && !rest) { /* ropes that hold it, crossed */
        for (i = 0; i < 2; i++) {
            const float a = i ? 2.45f : 0.72f, g = R * 1.15f * smo((T - 6 - i * 1.5f) / 4);
            if (g > 4) {
                rope(cx - cosf(a) * g, cy - sinf(a) * g, cx + cosf(a) * g, cy + sinf(a) * g, 4.4f + 0.4f * J, 3, 0.38f + 0.03f * J, 70 + i * 9 + F / 3, sat((T - 19) / 3), i & 1 ? alt : ramp);
            }
        }
    }
    if (J > 1 && T > 7 && T < SDL_min(burst, 24.0f)) { /* knots where they bite */
        for (i = 0; i < 3 + 2 * (J > 2); i++) {
            const float a = i * 2.399f + 0.8f;
            orb(cx + cosf(a) * R * 0.62f, cy + sinf(a) * R * 0.7f, (11 + 3 * hsh(i, 1305)) * k * 0.8f, T < 7 + i ? 0 : SDL_min((T - 7 - i) / 15, 0.77f), i + 40);
        }
    }
    if (J == 3 && T > 5) { /* the net: rings of knots joined by sparks */
        const float in = 1 - 0.42f * smo((T - 5) / 10), q = SDL_max(0.0f, T - burst), out = 1 + 0.15f * q, wear = q / 12;
        for (i = 0; i < 3 && wear < 1; i++) {
            const int knots = 8 + 2 * i;
            const float ring = (34 + 34 * i) * k * in * out * 0.78f;
            for (m = 0; m < knots; m++) {
                const float a = m * 6.2832f / knots + i * 0.3f, b = (m + 1) * 6.2832f / knots + i * 0.3f, d = ring * (0.92f + 0.16f * hsh(m, 1306 + i)), e = ring * (0.92f + 0.16f * hsh((m + 1) % knots, 1306 + i)),
                            x = cx + cosf(a) * d * 1.1f, y = cy + sinf(a) * d + q * q * 0.12f, x1 = cx + cosf(b) * e * 1.1f, y1 = cy + sinf(b) * e, up = (ring + 34 * k * in * 0.78f) / (ring + 0.01f);
                const Ramp r = (m + i) % 3 ? ramp : alt;
                if (q <= 0) { /* whole: along the ring, and out to the next */
                    for (int o = 0; o < (i < 2 ? 2 : 1); o++) {
                        const float ex = o ? cx + (x - cx) * up : x1, ey = o ? cy + (y - cy) * up : y1, l = dist(ex - x, ey - y), jx = -(ey - y) / l, jy = (ex - x) / l;
                        float X = x, Y = y;
                        for (int s = 1; s <= 5; s++) {
                            const float u = s / 5.0f, j = s == 5 ? 0 : (hsh(m * 40 + i * 9 + s, 1310 + o + (still ? 5 : F / 3)) - 0.5f) * l * 0.32f, nx = x + (ex - x) * u + jx * j, ny = y + (ey - y) * u + jy * j;
                            line(X, Y, nx, ny, still ? 1.7f : 1.3f, r[still ? 2 : 0]);
                            line(X, Y, nx, ny, still ? 0.95f : 0.7f, r[still ? 6 : o ? 2 : 3]);
                            X = nx, Y = ny;
                        }
                    }
                } else { /* torn: each knot flies with what hung on it */
                    zap(x, y, a, 30 * k, 1.3f * (1 - wear) + 0.3f, 1, wear * 1.2f - 0.45f, m + i * 20 + 500, 2, 1.7f - wear, r);
                    zap(x, y, a + 2.2f, 17 * k, 1 - 0.6f * wear, 1, wear, m + i * 20 + 600, 1, 1.4f - wear, r);
                }
                if (wear < 0.6f) {
                    disc(x, y, (still ? 3.4f : 2.1f) * (1 - wear), (still ? 3.4f : 2.1f) * (1 - wear), 5, 6, r);
                }
            }
        }
        if (q > 0 && q < 4) {
            glint(cx, cy, 80 * k * 0.8f, (q + 1) / 5, ramp);
        }
    }
    if (T > 15 && J < 3) { /* what flees, up and down */
        const float q = T - 15;
        for (i = 0; i < 7 + 2 * J; i++) {
            const float st = 4 * hsh(i, 1320), u = (q - st) / 15, way = i % 3 == 2 ? 1 : -1, x = cx + (hsh(i, 1321) * 2 - 1) * R * 0.85f, y = cy + way * (8 + (q - st) * (4 + 3 * hsh(i, 1322)) * z);
            if (u > 0 && u < 1) {
                zap(x, y, way * 1.57f, (50 + 8 * J) * z * (1 - 0.3f * u), 0.9f * (1 - 0.5f * u), u * 6, u * 1.6f - 0.75f, i + 700, 2, 1.35f - 0.7f * u, i & 1 ? alt : ramp);
            }
        }
    }
    fade((30.2f - T) / 5);
    if (T < 4) { /* the snap */
        glint(cx, cy, (44 + 8 * J) * k, (T + 0.8f) / 5, ramp);
    }
    critical(cx, cy, ramp, alt);
}

static void spiral(float x, float y, float s, float rot, float w, Ramp r, float heat) {
    float p[34][2];
    for (int i = 0; i < 34; i++) {
        const float u = i / 33.0f, a = rot + u * 14;
        p[i][0] = x + cosf(a) * s * u, p[i][1] = y + sinf(a) * s * u;
    }
    tube((const float(*)[2])p, 34, w * 0.5f, w * 1.2f, heat, NULL, r);
}

static void question(float x, float y, float s, Ramp r) {
    const float w = s * 0.17f;
    float p[13][2];
    for (int i = 0; i < 13; i++) {
        const float a = -3.3f + i * 0.4f;
        p[i][0] = i < 12 ? x + cosf(a) * s * 0.5f : x, p[i][1] = i < 12 ? y - s * 0.45f + sinf(a) * s * 0.48f : y + s * 0.42f;
    }
    tube((const float(*)[2])p, 13, w, w, 1.05f, blk, r);
    disc(x, y + s * 0.84f, w * 1.25f + 1.1f, w * 1.25f + 1.1f, 0, 0, blk);
    disc(x, y + s * 0.84f, w * 1.25f, w * 1.25f, 3, 6, r);
}

/* confusion (21): its head turns: spirals round a question */
static void fx_daze(void) {
    const int n = (bad ? 3 : 4 + J) + (good ? 2 : 0);
    const float g = smo((end - t) / 5), q = t - 8;
    int i, o;
    spiral(cx, cy, (34 + 4 * J) * k * smo(t / 6) * smo((17 - t) / 6), t * 0.35f, 2.6f, ramp, 0.9f);
    for (o = 0; o < 2; o++) { /* those behind, the question, those in front */
        for (i = 0; i < n; i++) {
            const float a = i * 6.2832f / n + t * 0.2f * side, R = (56 + 9 * J) * k * smo(t / 7), s = (9 + 4 * hsh(i, 541)) * SDL_min(k, 1.35f) * (1 + 0.25f * sinf(a)) * g;
            if ((sinf(a) > 0) == o && s > 1.5f) {
                spiral(cx + cosf(a) * R, cy - 6 + sinf(a) * R * 0.38f, s, -t * 0.5f - i, 1.5f, i & 1 ? alt : ramp, 1.1f);
            }
        }
        if (o == 0 && q > 0) {
            const float s = 30 * k * pop(q) * g;
            if (s > 2) {
                question(cx + sinf(t * 0.5f) * 4, cy - 2, s, good ? alt : ramp);
            }
        }
    }
    for (i = 0; i < (bad ? 3 : 6 + 3 * J); i++) {
        const float u = fmodf(t * 0.05f + hsh(i, 545), 1), a = hsh(i, 546) * 6.28f;
        star(cx + cosf(a) * (30 + 46 * u) * k, cy + sinf(a) * (20 + 34 * u) * k, 5 * sinf(u * 3.14f) * g, 1.3f, i & 1 ? ramp : alt);
    }
    critical(cx, cy, ramp, alt);
}

/* sleep (22): a soft cloud it sinks in, and its breath rising in Zs */
static void fx_sleep(void) {
    const int n = (bad ? 3 : 4 + J) + (good ? 2 : 0);
    int i;
    puffs(bad ? 6 : 11 + 4 * J, cx, cy + 16, 46 + 14 * J, 26 * k, 21 * k, 0, end - 3, ramp, 170);
    puffs(bad ? 3 : 6 + 2 * J, cx, base - 4, 54 + 16 * J, 16 * k, 17 * k, 3, end - 5, alt, 150);
    for (i = 0; i < n; i++) {
        const float st = 3 + i * (end - 17) / SDL_max(1, n - 1), q = t - st, u = q / 14, s = (6 + 10 * u) * k, x = cx + (14 + 40 * u) * side * k + sinf(q * 0.55f + i) * 7, y = cy - 10 - 66 * u * SDL_min(k, 1.3f), w = 1.1f + 1.5f * u, l = 0.15f * sinf(q * 0.5f + i);
        if (u > 0 && u < 1) {
            for (int m = 0; m < 2; m++) { /* its edge, then it */
                const Ramp r = m ? ramp : blk;
                const float W1 = m ? w : w + 1.2f, h = m ? 1.35f : 0.05f, d = s * l;
                stroke(x - s * 0.5f + d, y - s * 0.5f, x + s * 0.5f + d, y - s * 0.5f, W1, W1, h, r);
                stroke(x + s * 0.5f + d, y - s * 0.5f, x - s * 0.5f - d, y + s * 0.5f, W1, W1, h, r);
                stroke(x - s * 0.5f - d, y + s * 0.5f, x + s * 0.5f - d, y + s * 0.5f, W1, W1, h, r);
            }
        }
    }
    motes(bad ? 4 : 8 + 5 * J, 62 + 16 * J, 90, 2.2f, alt, ramp);
    erode(sat((t - end + 5) / 5) * 0.8f);
    critical(cx, cy, ramp, alt);
}

/* knock-out (26): cold fire closes on it and a great skull bites */
static void fx_doom(void) {
    const int n = bad ? 6 : 10 + 3 * J;
    const float bite = end * 0.5f, q = t - bite;
    int i;
    for (i = 0; i < n; i++) { /* the wisps it calls */
        const float u = (t - i * 0.5f) / (bite + 2), a = i * 2.399f + u * 3.4f, R = (88 + 12 * J) * k * (1 - smo(u));
        if (u > 0 && u < 1) {
            for (int m = 0; m < 4; m++) {
                const float b = a - m * 0.13f, d = R * (1 + m * 0.07f);
                piece(px, PUFF + (i + m) % 4, cx + cosf(b) * d, cy + sinf(b) * d * 0.7f, (9 - 1.7f * m) * k, 1.2f, b, 1.5f - 0.3f * m, 0.2f + 0.08f * m, 0, i & 1 ? alt : ramp, 255);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        low_flames(px, cx, base, (0.9f + 0.1f * J) * k, smo(t / 6), t, 0.4f, sat((t - end + 9) / 9), i, ramp);
    }
    if (t > 3) {
        const float s = (30 + 3 * J) * k * (q < 0 ? 0.5f + 0.75f * smo((t - 3) / (bite - 3)) : 1.25f - 0.25f * smo(q / 3)), wear = sat((q - 7) / 7);
        piece(px, PUFF + 2, cx, cy - 6, s * 1.7f, 1.1f, t * 0.05f, 0.9f, 0.25f + 0.6f * wear, 0, blk, 200);
        if (wear < 1) {
            skull(cx, cy - 10, s * (1 - 0.3f * wear), q < 0 ? smo((t - 3) / 6) : 1 - smo(q / 2), good ? alt : ramp);
        }
    }
    flare(cx, cy, (78 + 10 * J) * k, q / 10, alt);
    erode(sat((t - end + 7) / 7) * 0.8f);
    critical(cx, cy, ramp, alt);
}

/* HP (28) and MP (29) drained: drops of it drawn out of its body into one that is carried off */
static void fx_drain(void) {
    const int n = (bad ? 30 : 60 + 26 * J) + (good ? 30 : 0);
    const float go = end - 9, ball = (7 + 2.5f * J) * k * smo(t / go) * (good ? 1.3f : 1), out = sat((t - go) / 8), X = cx + side * 150 * out * out, Y = cy - 34 * k - 46 * out;
    int i;
    for (i = 0; i < n; i++) {
        const float st = hsh(i, 551) * (go - 8), u = (t - st) / 9, a = hsh(i, 552) * 6.2832f, d = (26 + (44 + 14 * J) * hsh(i, 553)) * k, turn = (1 - u) * 1.5f;
        if (u > 0 && u < 1) {
            const float e = u * u, x0 = cx + cosf(a) * d, y0 = cy + 8 + sinf(a) * d * 0.8f, x = x0 + (cx - x0) * e + cosf(a + 1.57f) * 14 * turn * u, y = y0 + (cy - 34 * k - y0) * e, s = (1.4f + 2.6f * hsh(i, 554)) * SDL_min(k, 1.3f) * (u < 0.2f ? u * 5 : 1);
            stroke(x, y, x + (x0 - x) * 0.18f, y + (y0 - y) * 0.18f, s, 0.3f, 1.3f, i % 4 ? ramp : alt);
        }
    }
    if (ball * (1 - out) > 1) {
        const float s = ball * (1 - 0.55f * out);
        piece(px, PUFF + F % 4, X, Y, s * 1.7f, 1, t * 0.3f, 1.2f, 0.2f, 0, ramp, 255);
        disc(X, Y, s, s, 2, 6, ramp);
        for (i = 0; i < 6; i++) {
            const float a = t * 0.5f + i * 1.047f;
            star(X + cosf(a) * s * 1.7f, Y + sinf(a) * s * 0.7f, 3.5f, 1.3f, alt);
        }
        for (i = 1; i < 7 && out > 0; i++) {
            disc(X - side * i * 11 * out, Y + i * 4 * out, s * (0.75f - 0.1f * i), s * (0.75f - 0.1f * i), 1, 5, ramp);
        }
    }
    for (i = 0; i < 2 + J / 2; i++) {
        const float u = fmodf(t / 11 + i * 0.4f, 1); /* rings that close on it */
        if (t < go) {
            ringl(cx, cy + 6, (76 + 8 * J) * k * (1 - u), (46 + 6 * J) * k * (1 - u), 0.8f + 2 * u, 0.5f - 0.4f * u, u * 2, 0.6f + 0.6f * u, ramp);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* a link of a chain, L between the middles of its two ends, OPEN from its middle line to the iron's, W the iron's half width; lit from above */
static void ironlink(float x, float y, float ang, float l, float open, float w, Ramp r) {
    const float c = cosf(ang), s = sinf(ang), far = l / 2 + open + w + 1;
    for (int Y = SDL_max(0, (int)((y - far) * Z)); Y < SDL_min(H, (int)((y + far) * Z) + 1); Y++) {
        for (int X = SDL_max(0, (int)((x - far) * Z)); X < SDL_min(W, (int)((x + far) * Z) + 1); X++) {
            const float dx = (X + 0.5f) / Z - x, dy = (Y + 0.5f) / Z - y, u = dx * c + dy * s, v = dy * c - dx * s, o = SDL_max(0.0f, fabsf(u) - l / 2), d = dist(o, v), q = (d - open) / w;
            if (fabsf(q) < 1) {
                const float up = -(v * c + (u > 0 ? o : -o) * s) / (d + 0.01f) * q; /* 1 on the side of the iron that looks up */
                px[Y * W + X] = r[fabsf(q) > 0.74f ? 0 : up > 0.3f ? 5 : up > -0.1f ? 4 : up > -0.4f ? 3 : 2];
            }
        }
    }
}

/* a chain up to GO of 1 of its way: links face-on, and those edge-on that hold them */
static void chain(float x0, float y0, float x1, float y1, float s, float go, Ramp r) {
    const float l = dist(x1 - x0, y1 - y0), a = atan2f(y1 - y0, x1 - x0), step = s * 2.05f;
    for (int o = 0; o < 2; o++) {
        for (int i = o; (i + 1) * step < l * go; i += 2) {
            const float d = (i + 0.5f) * step + l * (go - 1);
            if (d > 0) {
                ironlink(x0 + cosf(a) * d, y0 + sinf(a) * d, a, s * 1.75f, o ? s * 0.2f : s * 0.72f, s * (o ? 0.3f : 0.34f), r);
            }
        }
    }
}

/* an iron bar of a prison, round, from TOP to FOOT: dark, a narrow light off its middle, rust, and a thin rim of the original's pink; BACK: one
   behind, in the dark; GLOW of 1 its rim burns */
static void bar(float x, float top, float foot, float half, int back, float glow, int seed) {
    static const signed char SHADE[16] = {0, 1, 1, 2, 3, 4, 5, 3, 2, 2, 2, 1, 1, 1, 2, 0}; /* its columns, left to right */
    const float far = half + (glow > 0 ? 4.5f : 0.9f);
    for (int X = SDL_max(0, (int)((x - far) * Z)); X < SDL_min(W, (int)((x + far) * Z) + 1); X++) {
        const float u = ((X + 0.5f) / Z - x) / half, o = (fabsf(u) - 1) * half, end_ = foot + half * 0.4f * sqrtf(sat(1 - u * u));
        for (int y = SDL_max(0, (int)(top * Z)); y < SDL_min(H, (int)(end_ * Z)); y++) {
            if (o > 0.9f) {
                over(X, y, ramp[2], 150 * glow * (1 - (o - 0.9f) / 3.6f));
            } else if (o > 0) {
                px[y * W + X] = ramp[back ? 0 : glow > 0.6f ? 3 : 2];
            } else {
                const int i = SHADE[SDL_clamp((int)((u + 1) * 8), 0, 15)];
                const float n = nz((int)(u * 5) + seed * 23, y / 3 + seed * 41);
                px[y * W + X] = back ? blk[SDL_clamp(i - 1, 0, 2)] : n > 0.68f && i > 0 && i < 5 ? between(blk[i], smoke[1], 0.6f) : blk[i];
            }
        }
    }
}

/* a flat iron strip across them, from (x0, y0) to (x1, y1), HALF its height at each end, rivets on it every PITCH */
static void strip(float x0, float y0, float h0, float x1, float y1, float h1, float pitch, float glow) {
    static const signed char SHADE[8] = {0, 4, 3, 2, 2, 1, 1, 0};
    for (int X = SDL_max(0, (int)(x0 * Z)); X < SDL_min(W, (int)(x1 * Z)); X++) {
        const float u = ((X + 0.5f) / Z - x0) / (x1 - x0), m = y0 + (y1 - y0) * u, h = h0 + (h1 - h0) * u, far = h + (glow > 0 ? 4.5f : 0.9f);
        for (int y = SDL_max(0, (int)((m - far) * Z)); y < SDL_min(H, (int)((m + far) * Z)); y++) {
            const float v = ((y + 0.5f) / Z - m) / h, o = (fabsf(v) - 1) * h;
            if (o > 0.9f) {
                over(X, y, ramp[2], 150 * glow * (1 - (o - 0.9f) / 3.6f));
            } else {
                px[y * W + X] = o > 0 ? ramp[glow > 0.6f ? 3 : 2] : blk[SHADE[SDL_clamp((int)((v + 1) * 4), 0, 7)]];
            }
        }
    }
    for (float x = x0 + pitch / 2; pitch > 0 && x < x1; x += pitch) {
        const float u = (x - x0) / (x1 - x0), y = y0 + (y1 - y0) * u;
        line(x, y + 0.3f, x, y + 0.3f, 2.5f, blk[0]);
        line(x, y, x, y, 1.8f, blk[3]);
        line(x - 0.5f, y - 0.5f, x - 0.5f, y - 0.5f, 0.8f, blk[5]);
    }
}

/* a padlock S its half width, its shackle UP of 1 open; its keyhole burns in the original's pink */
static void padlock(float x, float y, float s, float up, float lit) {
    static const float BODY[12][2] = {{-0.8f, -0.62f}, {0.8f, -0.62f}, {1, -0.45f}, {1.02f, 0.1f}, {0.95f, 0.55f}, {0.72f, 0.86f}, {0.4f, 1}, {-0.4f, 1}, {-0.72f, 0.86f}, {-0.95f, 0.55f}, {-1.02f, 0.1f}, {-1, -0.45f}},
                       HOLE[7][2] = {{-0.13f, 0.12f}, {-0.2f, -0.06f}, {0, -0.24f}, {0.2f, -0.06f}, {0.13f, 0.12f}, {0.2f, 0.5f}, {-0.2f, 0.5f}};
    const float top = y - s * (0.95f + 0.4f * up);
    for (int o = 0; o < 3; o++) { /* the shackle: its edge, it, its light */
        const float w = s * (o == 0 ? 0.27f : o == 1 ? 0.17f : 0.05f);
        const Uint32 c = o == 0 ? blk[0] : o == 1 ? smoke[3] : smoke[6];
        float X = 0, Y = 0;
        for (int i = 0; i <= 12; i++) {
            const float a = 3.1416f + i * 0.2618f, nx = x + cosf(a) * s * 0.56f - (o == 2 ? s * 0.05f : 0), ny = top + sinf(a) * s * 0.56f;
            if (i > 0) {
                line(X, Y, nx, ny, w, c);
            } else {
                line(nx, ny, nx, y - s * (0.4f + 0.42f * up), w, c); /* the leg that comes out */
            }
            if (i == 12 && o < 2) {
                line(nx, ny, nx, y - s * 0.4f, w, c);
            }
            X = nx, Y = ny;
        }
    }
    shape(BODY, 12, x, y, s, s, 0, smoke[2], blk[0], 1.3f);
    curve(BODY, 12, x - s * 0.1f, y - s * 0.12f, s * 0.86f, s * 0.84f, 0, smoke[4], smoke[2], 0, 0);
    line(x - s * 0.72f, y - s * 0.46f, x + s * 0.5f, y - s * 0.46f, s * 0.05f, smoke[6]);
    for (int i = -1; i < 2; i += 2) {
        line(x + i * s * 0.74f, y + s * 0.38f, x + i * s * 0.74f, y + s * 0.38f, s * 0.08f, blk[2]);
    }
    curve(HOLE, 7, x, y + s * 0.12f, s * 1.25f, s * 1.2f, 0, blk[0], 0, between(blk[2], ramp[3], lit), 0.8f);
}

/* no switching (23): the original's lattice as the bars of a prison: iron, they fall one by one and shut it in. The second stage has a strip more
   and a padlock, the third chains as well, the last is a cage whose door slams */
static void fx_chains(void) {
    const float T = t * STEPS / end, s = 0.86f + 0.06f * J, gapx = (J == 3 ? 27 : 29) * s, half = 5.6f * s, slam = 15, lock = J == 3 ? 18 : 14, leave = smo((T - 25) / 5.2f),
                hit = J == 3 ? T - slam : 99, shake = hit > 0 && hit < 4 ? (F & 1 ? 1.6f : -1.6f) * (1 - hit / 4) : 0, up = -26 * leave * leave, foot = base + 7, glow = J == 3 ? (hit > 0 ? 0.75f + 0.25f * sinf(T * 0.9f) : 0.35f) : 0,
                over_ = cy - (J == 3 ? 62 : 47) * s + up, under = SDL_min(base - 13, cy + 48 * s) + up;
    const int n = J == 0 ? 5 : 7;
    int i;
    if (J == 3) { /* the cage's back, in the dark */
        for (i = 0; i < 6; i++) {
            const float q = T - i * 0.5f, y = q < 3 ? q * q / 9 : 1;
            if (q > 0) {
                bar(cx + (i - 2.5f) * gapx + shake, 0, foot - 16 - (1 - y) * 240 + up, half * 0.62f, 1, 0, i + 20);
            }
        }
        if (T > 3) {
            strip(cx - 3 * gapx * smo((T - 3) / 3), over_ + 9, 3, cx + 3 * gapx * smo((T - 3) / 3), over_ + 9, 3, 0, 0);
        }
    }
    for (i = 0; i < n; i++) { /* the bars, from its middle out, or one side to the other in the cage */
        const int far = J == 3 ? (i < 3 ? i * 2 : (6 - i) * 2 + 1) : SDL_abs(i - n / 2) * 2 + (i > n / 2);
        const float q = T - 0.5f - far * (J == 0 ? 1.5f : 1.05f), x = cx + (i - (n - 1) / 2.0f) * gapx + shake, y = q < 3 ? q * q / 9 : 1 - 0.022f * sinf(SDL_min((q - 3) / 2, 1.0f) * 3.1416f);
        if (q <= 0 || (J == 3 && i > 1 && i < 5)) {
            continue; /* the door is in the cage's middle */
        }
        bar(x, 0, foot - (1 - y) * 260 + up, half, 0, glow, i);
        if (T < 26) {
            dust(x, 0.62f * s, q - 3, i + 60);
        }
    }
    if (J == 3) { /* the door, hung on its left, swings to: its free side is nearer the eye while it is open */
        const float q = sat((T - slam + 6) / 6), a = 1.45f * (1 - q * q), l = 3 * gapx, x0 = cx - 1.5f * gapx + shake, near = 1 + 0.3f * sinf(a), wide = l * cosf(a), my = (over_ + under) / 2, tall = (under - over_) / 2 + 9;
        if (T > 5) {
            const float in = smo((T - 5) / 3), drop_ = -230 * (1 - in);
            for (i = 0; i < 3; i++) {
                const float u = (i + 0.5f) / 3, z = 1 + (near - 1) * u;
                bar(x0 + wide * u, SDL_max(0.0f, my - tall * z + drop_), my + tall * z + drop_, half * (0.45f + 0.55f * cosf(a)) * z, 0, glow, i + 40);
            }
            for (i = -1; i < 2; i++) {
                strip(x0 - 3, my + i * tall + drop_, 4.6f * s, x0 + wide + 3, my + i * tall * near + drop_, 4.6f * s * near, wide > 40 ? gapx * wide / l : 0, glow);
            }
        }
        if (hit > 0 && hit < 9) { /* the slam */
            for (i = 0; i < 10; i++) {
                const float b = i * 0.628f + 0.3f, d = (9 + 3.4f * hit) * s, e = d + (15 + 9 * (i & 1)) * (1 - hit / 9);
                stroke(cx + 1.5f * gapx + cosf(b) * d, my + sinf(b) * d, cx + 1.5f * gapx + cosf(b) * e, my + sinf(b) * e, 2.2f * (1 - hit / 9), 0.2f, 1.3f, ramp);
            }
        }
    }
    for (i = 0; i < (J == 0 ? 1 : 2); i++) { /* strips that run across and hold them */
        const float q = smo((T - (J == 3 ? 6 : 8.5f) - i * 1.5f) / 3), w = n * gapx / 2 + 1, y = i || J == 0 ? under : over_, x0 = cx - w + shake, x1 = x0 + 2 * w * q;
        if (q > 0.03f) {
            if (J == 3) { /* outside the door only */
                strip(x0, y, 5 * s, SDL_min(x1, cx - 1.5f * gapx - 4), y, 5 * s, gapx, glow);
                if (x1 > cx + 1.5f * gapx + 4) {
                    strip(cx + 1.5f * gapx + 4 + shake, y, 5 * s, x1, y, 5 * s, gapx, glow);
                }
            } else {
                strip(x0, y, 5 * s, x1, y, 5 * s, gapx, glow);
            }
        }
    }
    if (J > 1) { /* chains, corner to corner */
        const float ly = cy + 10 + up;
        for (i = 0; i < 4; i++) {
            const float q = smo((T - (J == 3 ? 15.5f : 10) - i * 0.7f) / 4), x = cx + (i & 1 ? 1 : -1) * 104 * s + shake, y = ly + (i < 2 ? -62 : 50) * s;
            if (q > 0.05f) {
                chain(x, y, cx + (i & 1 ? 6 : -6) + shake, ly, 5.2f * s, q, smoke);
            }
        }
    }
    if (J > 0) { /* the padlock comes down open, and shuts */
        const float q = T - lock, y = (J == 1 ? under - 4 : cy + 12 + up), z = (15 + 1.6f * J) * s;
        if (q > -4) {
            const float h = sat((q + 4) / 3), shut = smo(q / 1.5f), jolt = q > 0 && q < 3 ? 1.5f * (1 - q / 3) : 0;
            padlock(cx + shake, y - 46 * (1 - h * h) + jolt, z * (1 + 0.12f * jolt), 1 - shut, sat(q));
            for (i = 0; i < 8 && q > 0.5f && q < 7; i++) { /* the click */
                const float b = i * 0.785f + 0.39f, d = z * (1.45f + 0.16f * q);
                stroke(cx + cosf(b) * d, y + sinf(b) * d, cx + cosf(b) * (d + 9 * (1 - q / 7)), y + sinf(b) * (d + 9 * (1 - q / 7)), 1.5f * (1 - q / 7), 0.3f, 1.4f, ramp);
            }
        }
    }
    fade(1 - leave);
    critical(cx, cy, ramp, alt);
}

/* the first digivice, S its scale, turned by ROT: LIT of 1 its screen shines, DEAD of 1 it has gone grey, CROSS of 1 the X on its screen */
static void digivice(float x, float y, float s, float rot, float lit, float dead, float cross) {
    static const float BODY[16][2] = {{-17, -24}, {17, -24}, {21.5f, -22}, {26, -15}, {28, -7}, {28, 7}, {26, 15}, {21.5f, 22}, {17, 24}, {-17, 24}, {-21.5f, 22}, {-26, 15}, {-28, 7}, {-28, -7}, {-26, -15}, {-21.5f, -22}},
                       NUB[6][2] = {{-19.5f, -21}, {-18, -34}, {-16.5f, -36.5f}, {-12.5f, -36.5f}, {-11, -34}, {-9.5f, -21}}, GRIP[6][2] = {{-1.6f, -9}, {1.6f, -7}, {1.6f, 7}, {-1.6f, 9}, {-0.4f, 5}, {-0.4f, -5}},
                       SCREEN[8][2] = {{-9, -8}, {-8, -9}, {8, -9}, {9, -8}, {9, 8}, {8, 9}, {-8, 9}, {-9, 8}}, SHINE[4][2] = {{-7, -7}, {2, -7}, {-3, -1}, {-7, -1}},
                       EX[12][2] = {{-1, -0.62f}, {-0.62f, -1}, {0, -0.32f}, {0.62f, -1}, {1, -0.62f}, {0.32f, 0}, {1, 0.62f}, {0.62f, 1}, {0, 0.32f}, {-0.62f, 1}, {-1, 0.62f}, {-0.32f, 0}};
    const float c = cosf(rot) * s, d = sinf(rot) * s;
    Uint32 r[7];
    int i;
#define AT(u, v) x + (u) * c - (v) * d, y + (u) * d + (v) * c
    for (i = 0; i < 7; i++) {
        r[i] = between(ramp[i], smoke[i], dead);
    }
    for (i = 0; i < 2; i++) { /* the loop of its clip, behind */
        line(AT(15, -26), AT(15, -26), (i ? 4.2f : 5.4f) * s, i ? r[2] : r[0]);
    }
    line(AT(15, -26.4f), AT(15, -26.4f), 2.4f * s, r[0]);
    shape(NUB, 6, x, y, s, s, rot, r[3], r[0], 1.1f * s); /* the aerial */
    line(AT(-15.6f, -33.5f), AT(-16.2f, -26), 0.8f * s, r[5]);
    shape(BODY, 16, x, y, s, s, rot, r[3], r[0], 1.2f * s); /* the case: its shaded side, it, the light along its top */
    curve(BODY, 16, x - 0.6f * s, y - 1.7f * s, s * 0.97f, s * 0.95f, rot, r[5], r[3], 0, 0);
    line(AT(-16, -21.8f), AT(15, -21.8f), 0.8f * s, r[6]);
    line(AT(-23.6f, -15.5f), AT(-25.6f, -7), 0.7f * s, r[6]);
    line(AT(0, 0), AT(0, 0), 19.4f * s, r[1]); /* the raised ring, and the bed of the screen in it */
    line(AT(0, 0), AT(0, 0), 18.3f * s, r[3]);
    line(AT(-0.5f, -0.9f), AT(-0.5f, -0.9f), 17.4f * s, r[6]);
    line(AT(0, 0), AT(0, 0), 16.2f * s, r[4]);
    for (i = 0; i < 16; i++) { /* the marks cut in it, no two alike */
        const float a = i * 0.3927f + 0.196f, u = cosf(a), v = sinf(a), w = 0.045f + 0.05f * hsh(i, 1801);
        line(AT(cosf(a - w) * 15.2f, sinf(a - w) * 15.2f), AT(cosf(a + w) * 15.2f, sinf(a + w) * 15.2f), 0.45f * s, r[1]);
        if (i & 1) {
            line(AT(u * 15, v * 15), AT(u * 13.4f, v * 13.4f), 0.45f * s, r[1]);
        }
    }
    shape(SCREEN, 8, x, y, s * 1.22f, s * 1.22f, rot, r[1], r[0], 0.7f * s);
    shape(SCREEN, 8, x, y, s * 1.05f, s * 1.05f, rot, between(between(0xFF8CA58F, 0xFF44463C, dead), alt[5], lit), 0, 0);
    if (lit < 0.5f && cross <= 0 && dead <= 0) { /* the little one that lives in it, in the LCD's coarse dots */
        static const unsigned char PET[8] = {0x24, 0x7E, 0x5A, 0xFF, 0xFF, 0xBD, 0x7E, 0x66};
        for (i = 0; i < 64; i++) {
            if (PET[i / 8] >> (7 - i % 8) & 1) {
                const float u = (i % 8 - 3.5f) * 1.7f, v = (i / 8 - 3.5f) * 1.7f + 0.6f;
                line(AT(u - 0.3f, v), AT(u + 0.3f, v), 0.75f * s, 0xFF34463A);
            }
        }
    } else if (lit < 0.5f) {
        shape(SHINE, 4, x, y, s, s, rot, between(0xFFACC8B4, 0xFF5E6256, dead), 0, 0);
    }
    if (cross > 0) { /* refused */
        shape(EX, 12, x, y, s * 6.8f * cross, s * 6.8f * cross, rot, 0xFF4838F0, 0xFF180C5C, 0.7f * s);
    }
    for (i = 0; i < 3; i++) { /* its buttons: two on the right, one on the left */
        const float u = i == 2 ? -23.3f : 23.3f, v = i == 2 ? 0 : i ? 6.5f : -6.5f;
        line(AT(u, v + 0.4f), AT(u, v + 0.4f), 3.7f * s, r[0]);
        line(AT(u, v), AT(u, v), 2.9f * s, between(0xFFD87038, smoke[2], dead));
        line(AT(u - 0.8f, v - 0.9f), AT(u - 0.8f, v - 0.9f), 1.1f * s, between(0xFFFFD0A0, smoke[4], dead));
    }
    shape(GRIP, 6, AT(-26.2f, 11), s * 0.6f, s * 0.5f, rot, r[2], 0, 0);
#undef AT
}

/* the light out of its screen: a cone HALF wide at (x, b), WIDE at TALL above it, POWER of 1; clear layers round a white heart with
   streaks that climb in it; RIM: its sides part into the colours of the rainbow */
static void lightcone(float x, float b, float half, float wide, float tall, float power, int rim) {
    static const Uint32 PART[4] = {0xFFFFB888, 0xFFFFA0D0, 0xFFCC9CFF, 0xFF8CE0FF};
    for (int y = SDL_max(0, (int)((b - tall) * Z)); y < SDL_min(H, (int)(b * Z)); y++) {
        const float h = b - (y + 0.5f) / Z, g = h / tall, hw = (half + (wide - half) * powf(g, 0.75f)) * (0.35f + 0.65f * power);
        for (int X = SDL_max(0, (int)((x - hw) * Z)); X < SDL_min(W, (int)((x + hw) * Z) + 1); X++) {
            const float u = ((X + 0.5f) / Z - x) / hw, a = fabsf(u);
            const int lane = (int)((u + 1) * 13);
            const float n = hsh(lane, 1810 + F / 3) * 0.6f + 0.4f * nz(lane * 9, (int)(h * 0.5f - T0(t) * 11)), tip = SDL_min(1.0f, (1 - g) * 2.6f), v = a + (0.5f - n) * 0.34f + 0.45f * (1 - tip); /* its heart comes to a point at the top */
            const Uint32 c = v < 0.3f ? alt[6] : v < 0.52f ? alt[5] : v < 0.76f ? alt[2] : rim ? PART[SDL_clamp((int)((a - 0.7f) * 13.4f), 0, 3)] : alt[1];
            over(X, y, c, (v < 0.3f ? 238 : v < 0.52f ? 190 : v < 0.76f ? 160 : rim ? 165 : 115) * tip * power);
        }
    }
}

/* a scrap of data: a square of three by three with some of its bits set, S its half side */
static void datum(float x, float y, float s, int seed, Uint32 color, float alpha) {
    const float c = s * 2 / 3;
    for (int Y = SDL_max(0, (int)((y - s) * Z)); Y < SDL_min(H, (int)((y + s) * Z)); Y++) {
        for (int X = SDL_max(0, (int)((x - s) * Z)); X < SDL_min(W, (int)((x + s) * Z)); X++) {
            const int i = SDL_clamp((int)(((X + 0.5f) / Z - x + s) / c), 0, 2), j = SDL_clamp((int)(((Y + 0.5f) / Z - y + s) / c), 0, 2);
            if (hsh(seed * 9 + i + j * 3, 1820) < 0.62f) {
                over(X, Y, color, alpha);
            }
        }
    }
}

/* no digivolving (24): a digivice (the first one, of Adventure) lights up and pours out the light of a digivolution, which is cut: it chokes, the
   screen refuses with an X and the thing goes grey. The second stage has rays and a ring of light, in the third the arrow of the level to come
   rises in the column and is broken, in the last a column with a rainbow's sides goes past the screen's top and a shock shatters it */
static void fx_doll(void) {
    static const float HEAD[7][2] = {{0, -1}, {1, 0.05f}, {0.45f, 0.05f}, {0.45f, 0.3f}, {-0.45f, 0.3f}, {-0.45f, 0.05f}, {-1, 0.05f}}, STEP[4][2] = {{-0.45f, 0}, {0.45f, 0}, {0.45f, 0.24f}, {-0.45f, 0.24f}},
                       SCRAP_[5][2] = {{-0.7f, -0.8f}, {0.5f, -1}, {0.9f, 0.1f}, {0.1f, 1}, {-0.8f, 0.4f}};
    static const float TALL[4] = {66, 104, 142, 290}, WIDE[4] = {29, 34, 38, 66};
    const float T = T0(t), cut = 17 + 0.7f * J, s = (0.88f + 0.07f * J) * (good ? 1.1f : bad ? 0.9f : 1) * pop(T + 0.6f), q = T - cut, dead = smo((q - 1) / 4), drop_ = q > 1 ? 3 * smo((q - 1) / 3) : 0, y = SDL_min(cy + 34, base - 6) + drop_ + (q < 0 ? sinf(T * 0.6f) : 0),
                shock = q > 0 && q < 4 ? (F & 1 ? 1.7f : -1.7f) * (1 - q / 4) : 0, x = cx + shock, rise = smo((T - 5) / (4 + J));
    const int choke = q > -4 && q < 0 && (J == 0 ? F % 3 == 1 : F & 1); /* the light fails, and comes back */
    const float back = J == 3 ? 1 : 1 - smo(q / 3.5f), power = SDL_min(1.0f, rise * 2) * (choke ? 0.45f : 1) * (q > 0 ? (J == 3 ? 0 : back) : 1), tall = TALL[J] * rise * (q > 0 ? back : 1);
    int i;
    corona(cx, y, 12 + T / 13 * 84, 34 * (1 - T / 13) + 8, T < 13 ? 150 * (1 - T / 14) : 0, 1 + F / 3, blk);
    if (J > 0 && power > 0.3f && T > 6) { /* rays that turn slowly round the screen */
        for (i = 0; i < 7 + 2 * J; i++) {
            const float a = -1.5708f + (i - 3 - J) * 1.12f / (3 + J) + 0.05f * sinf(T * 0.5f + i);
            shaft(x, y, a, 10, (105 + 26 * J) * (0.7f + 0.5f * hsh(i, 1830)) * power, 6.5f + 4 * hsh(i, 1831), J == 3 && i % 3 == 0 ? 0xFFD8B0FF : J == 3 && i % 3 == 1 ? 0xFF9CE4FF : alt[2], 78 * power);
        }
    }
    digivice(x, y, s, 0.06f * sinf(T * 0.45f) * (1 - dead) + 0.13f * dead, q > 0 ? 1 - smo(q / 2.5f) : smo((T - 3) / 2) * (choke ? 0.35f : 1), dead, q > 1.5f ? pop(q - 1.5f) : 0);
    if (power > 0.05f && tall > 3) {
        lightcone(x, y + 4, 7.5f * s, WIDE[J] * (good ? 1.15f : 1), tall, power, J == 3);
    }
    if (J > 0 && T > 7 && q < 2) { /* rings of light that go up it */
        for (i = 0; i < 1 + (J == 3); i++) {
            const float u = fmodf((T - 7) / 9 + i * 0.5f, 1), h = u * SDL_min(TALL[J], 150.0f) * 0.85f, w = (12 + WIDE[J] * 1.1f * powf(u, 0.6f)) * (1 - sat(q / 2)), z = 1.7f * sinf(u * 3.1416f) + 0.2f;
            ringl(x, y - h, w, w * 0.27f, z, 0, 0, 1.05f, alt);
        }
    }
    if (T > 6) { /* data that rises in it; cut off, it greys and falls */
        for (i = 0; i < 7 + 7 * J; i++) {
            const float st = 6 + hsh(i, 1840) * (cut - 8), v = (4 + 4 * hsh(i, 1841)) * (0.75f + 0.25f * J), h = 8 + v * (SDL_min(T, cut) - st), f = SDL_max(0.0f, q), z = (1.8f + 2.6f * hsh(i, 1842)) * (1 - f / 16),
                        X = x + (hsh(i, 1843) * 2 - 1) * (8 + WIDE[J] * 0.95f * SDL_min(1.0f, h / 60)), Y = y - h + 0.42f * f * f;
            if (T > st && h < 180 && z > 0.6f && Y < base + 6) {
                datum(X, Y, z + 0.7f, i, f > 0 ? smoke[1] : alt[0], 210);
                datum(X, Y, z, i, f > 0 ? smoke[4] : i & 1 ? alt[6] : alt[3], 255);
            }
        }
    }
    if (J == 2) { /* the arrow of the next level: it climbs, is cut through, and its pieces drop */
        const float in = smo((T - 9) / 3), f = SDL_max(0.0f, q), z = 23 * in * (1 - f / 22), ay = y - 48 - 5.2f * SDL_min(T - 9, cut - 9), g = sat(f / 2);
        if (in > 0 && T < 30) {
            for (i = 2; i >= 0; i--) {
                const float away = f * (i ? 1.1f * (i & 1 ? 1 : -1) : -2.2f), fall = 0.55f * f * f;
                const Uint32 fill = between(i ? alt[4 - i] : alt[5], smoke[4 - i], g), edge = between(alt[0], smoke[0], g);
                if (i) {
                    shape(STEP, 4, x + away, ay + z * (0.1f + 0.36f * i) + fall, z, z, 0.1f * away, fill, edge, 1.1f);
                } else {
                    shape(HEAD, 7, x + away, ay + fall, z, z, 0.06f * away, fill, edge, 1.1f);
                }
            }
        }
        if (q > -0.5f && q < 3) { /* the cut */
            stroke(x - 44, ay + 17, x, ay + 4, 0.2f, 2.2f * (1 - q / 3), 1.5f, alt), stroke(x, ay + 4, x + 44, ay - 9, 2.2f * (1 - q / 3), 0.2f, 1.5f, alt);
        }
    }
    if (J == 3 && q > 0) { /* the column breaks: its pieces are light, then ash */
        for (i = 0; i < 46; i++) {
            const float h = 14 + 150 * hsh(i, 1850), g = q * 0.9f, w = WIDE[3] * (0.3f + 0.7f * h / 160), vx = (hsh(i, 1851) * 2 - 1), X = x + vx * (w + 3.4f * g), Y = y - h - 3 * g + (0.75f + 0.5f * hsh(i, 1854)) * g * g, z = (3 + 6.5f * hsh(i, 1852)) * (1 - q / 17);
            if (z > 0.8f && Y < base + 7) {
                const float grey = sat((q - 0.5f - 2 * hsh(i, 1853)) / 3);
                static const Uint32 PART[4] = {0xFFFFDCC4, 0xFFE4C4FF, 0xFFB8F0FF, 0xFFFFFFFF};
                shape(SCRAP_, 5, X, Y, z * (0.35f + 0.65f * fabsf(cosf(q * 0.5f + i))), z, i + q * 0.25f * vx, between(PART[i % 4], smoke[2 + i % 3], grey), between(alt[1], smoke[0], grey), 0.7f);
            }
        }
        if (q < 3.6f) { /* the shock */
            const float w = 118 * smo((q + 1) / 2.5f);
            float X = x - w, Y = y - 58;
            for (i = 1; i <= 14; i++) {
                const float u = i / 14.0f, nx = x - w + 2 * w * u, ny = y - 58 + (i < 14 ? (i & 1 ? -1 : 1) * (5 + 10 * hsh(i, 1860)) : 0), z = 3 * (1 - q / 3.8f) * sinf(u * 3.0f);
                line(X, Y, nx, ny, z + 1.1f, 0xFF3018B0), line(X, Y, nx, ny, SDL_max(z, 0.4f), 0xFFF0F0FF);
                X = nx, Y = ny;
            }
        }
    }
    fade((30.2f - T) / 4);
    critical(cx, cy, ramp, alt);
}

/* a curse (27): black letters that turn round it in rings and sink in */
static void fx_runes(void) {
    const int rings = SDL_min(2 + J, 4) - bad;
    const float in = smo((t - end + 10) / 9);
    int i, m, o;
    piece(px, PUFF + 1, cx, cy, (52 + 6 * J) * k * smo(t / 7) * (1 - 0.6f * in), 1, t * 0.06f, 0.75f, 0.35f + 0.5f * in, 0, blk, 150);
    for (o = 0; o < 2; o++) {
        for (i = 0; i < SDL_max(rings, 1); i++) {
            const int n = 11 + 2 * i;
            const float R = (60 + 13 * i + 6 * J) * k * smo((t - i * 2) / 6) * (1 - 0.9f * in), y = cy - 34 * k + i * 27 * k + (base - cy) * 0.1f, dir = i & 1 ? -1 : 1;
            for (m = 0; m < n; m++) {
                const float a = m * 6.2832f / n + t * 0.13f * dir, s = (7.5f + 2.2f * sinf(a)) * SDL_min(k, 1.35f);
                if ((sinf(a) > 0) == o && R > 6) {
                    glyph(cx + cosf(a) * R + 0.9f, y + sinf(a) * R * 0.3f + 0.9f, s, i * 20 + m, 1.1f, good ? alt : ramp);
                    glyph(cx + cosf(a) * R, y + sinf(a) * R * 0.3f, s, i * 20 + m, 0.05f, blk);
                }
            }
        }
    }
    erode(in * 0.7f);
    flare(cx, cy, 70 * k, (t - end + 9) / 8, good ? alt : ramp);
    critical(cx, cy, ramp, alt);
}

/* the frightening face (32): ghosts that rush out of it */
static void ghost(float x, float y, float s, float tt, float wide, Ramp r) {
    float p[20][2];
    int i;
    for (i = 0; i < 11; i++) { /* the head, then a hem that waves */
        const float a = 3.1416f + i * 0.31416f;
        p[i][0] = cosf(a) * 0.72f, p[i][1] = sinf(a) * 0.9f - 0.1f;
    }
    for (i = 0; i < 9; i++) {
        p[11 + i][0] = 0.72f - i * 0.18f, p[11 + i][1] = 0.95f + (i & 1 ? 0.22f : -0.12f) + 0.1f * sinf(tt * 0.8f + i);
    }
    poly((const float(*)[2])p, 20, x, y, s, 0.12f * sinf(tt * 0.5f), wide, 1.15f, r);
    for (i = -1; i < 2; i += 2) {
        disc(x + i * s * 0.28f * wide, y - s * 0.32f, s * 0.15f * wide, s * 0.24f, 0, 0, blk);
    }
    disc(x, y + s * 0.26f, s * 0.2f * wide, s * (0.22f + 0.1f * sinf(tt)), 0, 0, blk);
}

static void fx_ghost(void) {
    const int n = SDL_min(1 + J + good, 5);
    int i;
    puffs(bad ? 4 : 7 + 3 * J, cx, base - 6, 44 + 12 * J, 42, 15 * k, 0, end - 3, blk, 150);
    flare(cx, cy, (74 + 8 * J) * k, t / 13, alt);
    for (i = n - 1; i >= 0; i--) {
        const float q = t - 1 - i * 2.4f, a = i * 2.6f, d = i ? (52 + 9 * J) * k * smo(q / 14) : 0, s = (i ? 15 : 30) * k * pop(q) * smo((end - t) / 5);
        if (s > 2) {
            ghost(cx + cosf(a) * d, cy - 4 + sinf(a) * d * 0.6f - 0.5f * q, s, t + i * 3, i == 0 && t < 15 ? 0.78f + 0.22f * fabsf(cosf(q * 0.7f)) : 1, i & 1 ? alt : ramp);
        }
    }
    motes(bad ? 4 : 8 + 5 * J, 60 + 18 * J, 100, 2.2f, ramp, alt);
    critical(cx, cy, ramp, alt);
}

/* stealing (31): the original's white glove, flat as a cartoon's and the same at every stage: it reaches in from the right, opens, shuts on what
   shines there and is gone with it to the right, narrower and narrower */
static void fx_hand(void) {
    /* open, a claw, a fist: the fingers and the palm, and the thumb, point for point */
    static const float PALM[3][36][2] = {
        {{29, -12}, {14, -15}, {2, -15}, {-9, -17}, {-22, -23}, {-30, -25}, {-33.5f, -21}, {-30, -16.5f}, {-20, -12}, {-11, -8.5f}, {-9, -7}, {-9, -7},
         {-20, -9}, {-33, -9.5f}, {-37.5f, -5}, {-33, -0.5f}, {-20, 0}, {-10, 1.8f}, {-10, 1.8f}, {-20, 4}, {-31, 7.5f}, {-35, 12.5f}, {-31, 16}, {-20, 13}, {-9, 11.5f}, {-9, 11.5f},
         {-15, 16}, {-23, 21.5f}, {-26, 27}, {-21.5f, 30}, {-13, 27}, {-4, 23}, {8, 24}, {22, 23}, {29, 20}, {30, 4}},
        {{29, -12}, {18, -15}, {6, -15}, {-6, -17}, {-14, -21}, {-22, -21}, {-26, -17}, {-23, -12.5f}, {-17, -11}, {-12, -9}, {-10, -7.5f}, {-10, -7.5f},
         {-17, -9}, {-25, -9.5f}, {-29.5f, -5}, {-25, -0.5f}, {-17, 0}, {-11, 2}, {-11, 2}, {-17, 4}, {-24, 5}, {-28.5f, 9.5f}, {-24, 14}, {-17, 13}, {-10, 12}, {-10, 12},
         {-14, 15}, {-19, 17.5f}, {-22, 22.5f}, {-17.5f, 26.5f}, {-10, 25.5f}, {-3, 23.5f}, {8, 24}, {22, 23}, {29, 20}, {30, 4}},
        {{29, -12}, {18, -17}, {6, -19}, {-3, -20}, {-10, -20.5f}, {-17, -19}, {-20.5f, -14.5f}, {-19.5f, -10.5f}, {-17.5f, -9.4f}, {-16, -9}, {-15, -8.7f}, {-15, -8.7f},
         {-17, -9}, {-21, -7.5f}, {-23, -3.5f}, {-21, 0.5f}, {-17.5f, 1.6f}, {-15.5f, 1.8f}, {-15.5f, 1.8f}, {-17.5f, 2}, {-21, 3.5f}, {-22, 7.5f}, {-20, 11.5f}, {-17, 12.3f}, {-15, 12.4f}, {-15, 12.4f},
         {-16.5f, 12.7f}, {-18.5f, 14.5f}, {-19, 18.5f}, {-16, 22.5f}, {-10, 24}, {-2, 24.5f}, {8, 24.5f}, {22, 23}, {29, 20}, {30, 4}}},
                       THUMB[3][10][2] = {
        {{29, -8}, {26, -18}, {18, -29}, {11.5f, -37}, {5, -39}, {1.5f, -35}, {3, -27}, {6, -18}, {8, -9}, {17, 0}},
        {{29, -8}, {25, -18}, {16, -24}, {5, -25}, {-4, -21}, {-8, -14}, {-4, -10}, {4, -13.5f}, {10, -8}, {18, 1}},
        {{29, -4}, {24, -17}, {12, -21.5f}, {0, -19.5f}, {-8, -12}, {-11.5f, -3}, {-7.5f, 1.5f}, {-2, -1}, {5, -5}, {17, 2}}},
                       SPARK[8][2] = {{0, -1}, {0.2f, -0.2f}, {1, 0}, {0.2f, 0.2f}, {0, 1}, {-0.2f, 0.2f}, {-1, 0}, {-0.2f, -0.2f}},
                       CUFF[10][2] = {{31, -16}, {35, -19.5f}, {41, -18}, {43, -14}, {44, 3}, {42.5f, 20}, {40, 24}, {34.5f, 25}, {31, 21}, {32, 3}};
    const Uint32 EDGE = 0xFF342828, BASE = bad ? 0xFFD0C8C8 : 0xFFF8F4F4, SHADE = bad ? 0xFFA09090 : 0xFFC8B8B8, SOFT = 0xFF847070;
    const float T = T0(t), S = 1.12f * (good ? 1.12f : bad ? 0.88f : 1), in = 1 - smo(T / 4), lunge = smo((T - 13) / 2.5f) * (1 - smo((T - 19.5f) / 2)), q = sat((T - 21) / 9), out = q * q,
                sx = S * (1 - 0.86f * smo(q * 1.1f)), sy = S * (1 + 0.06f * q), x = cx + 4 + 96 * in - 9 * lunge + 92 * out, y = cy + 1.5f * sinf(T * 0.7f) * (T < 14),
                pose = T < 14.5f ? 2 * (1 - smo((T - 1.5f) / 3)) : 2 * smo((T - 14.5f) / 3), held = smo((T - 16.5f) / 1.5f) * (1 - q);
    const int a = pose < 1 ? 0 : 1;
    float palm[36][2], thumb[10][2];
    int i, m;
    for (i = 0; i < 36; i++) {
        for (m = 0; m < 2; m++) {
            palm[i][m] = PALM[a][i][m] + (PALM[a + 1][i][m] - PALM[a][i][m]) * (pose - a);
            if (i < 10) {
                thumb[i][m] = THUMB[a][i][m] + (THUMB[a + 1][i][m] - THUMB[a][i][m]) * (pose - a);
            }
        }
    }
#define X_(u) (x + (u) * sx)
#define Y_(v) (y + (v) * sy)
    if (T > 1.5f && T < 14) { /* the crown it opens with */
        const float u = (T - 1.5f) / 12.5f;
        corona(cx, cy, 12 + u * 90, 34 * (1 - u) + 9, 165 * (1 - u * 0.8f), 1 + F / 3, alt);
    }
    if (T > 5 && T < 18) { /* what it is after */
        const float g = smo((T - 5) / 3) * (1 - smo((T - 14.5f) / 3)), z = (8 + 1.5f * sinf(T * 1.3f)) * g, gx = cx - 47 + 16 * smo((T - 14.5f) / 2.5f), gy = cy + 1;
        shape(SPARK, 8, gx, gy, z * 1.25f, z * 1.6f, 0, alt[6], alt[2], 0.8f);
    }
    for (i = 0; i < 5 && q > 0; i++) { /* the air of the pull */
        const float ly = Y_(-19 + i * 10), lx = X_(-30) - 5 - 9 * hsh(i, 1901), l = (16 + 34 * hsh(i, 1902)) * sinf(sat(q * 1.15f) * 3.1416f);
        if (l > 2) {
            stroke(lx - l, ly, lx, ly, 0.2f, 1.2f * (1 - q), 1, ramp);
        }
    }
    for (m = 0; m < 3; m++) { /* its edge, its one shadow, then it */
        const float dx = m == 2 ? -1.5f * sx : 0, dy = m == 2 ? -3 * sy : 0;
        const Uint32 fill = m == 0 ? EDGE : m == 1 ? SHADE : BASE, on = m == 2 ? SHADE : 0;
        curve(CUFF, 10, x + dx, y + dy, sx, sy, 0, fill, on, EDGE, m ? 0 : 1.2f);
        curve((const float(*)[2])palm, 36, x + dx, y + dy, sx, sy, 0, fill, on, EDGE, m ? 0 : 1.2f);
        if (pose < 1) {
            curve((const float(*)[2])thumb, 10, x + dx, y + dy, sx, sy, 0, fill, on, EDGE, m ? 0 : 1.2f);
        }
    }
    line(X_(31), Y_(-15), X_(32), Y_(3), 0.7f, EDGE), line(X_(32), Y_(3), X_(31), Y_(21), 0.7f, EDGE);
    fold(X_(36.5f), Y_(-13), X_(38.5f), Y_(3), X_(36.5f), Y_(19), 0.55f * sx, SOFT); /* the roll of the cuff */
    if (pose > 1) { /* the fingers shut: a fold between each two, as deep as they are in */
        for (i = 0; i < 3; i++) {
            const float *n = palm[i == 0 ? 10 : i == 1 ? 17 : 24], l = 13 * (pose - 1);
            fold(X_(n[0]), Y_(n[1]), X_(n[0] + l * 0.6f), Y_(n[1] + 1.2f), X_(n[0] + l), Y_(n[1] - 0.8f + i), 0.75f * sx, EDGE);
        }
    }
    if (pose >= 1) { /* the thumb over them */
        curve((const float(*)[2])thumb, 10, x, y, sx, sy, 0, BASE - 1, 0, EDGE, 0.85f);
        curve((const float(*)[2])thumb, 10, x, y, sx, sy, 0, SHADE, BASE - 1, 0, 0);
        curve((const float(*)[2])thumb, 10, x - 1.2f * sx, y - 2.6f * sy, sx, sy, 0, BASE, SHADE, 0, 0);
    } else {
        fold(X_(thumb[7][0]), Y_(thumb[7][1]), X_(thumb[8][0]), Y_(thumb[8][1] + 5), X_(thumb[9][0] + 2), Y_(thumb[9][1] + 1), 0.8f * sx, EDGE);
    }
    for (i = 0; i < 3; i++) { /* the three lines on the back of every cartoon's glove */
        const float v = 3 + i * 6.5f + (pose > 1 ? 2 * (pose - 1) : 0), u = pose > 1 ? 4 * (pose - 1) : 0;
        fold(X_(3 + u - (i == 1) * 2), Y_(v), X_(9 + u), Y_(v - 0.6f), X_(15 + u), Y_(v + (i - 1) * -0.8f), 0.75f * sx, EDGE);
    }
    if (held > 0.05f && T < 24) { /* it shines between its fingers */
        for (i = 0; i < 5; i++) {
            const float b = 2.2f + i * 0.47f, l = (6 + 5 * (i & 1)) * held;
            stroke(X_(-19) + cosf(b) * 6, Y_(2) + sinf(b) * 13, X_(-19) + cosf(b) * (6 + l), Y_(2) + sinf(b) * (13 + l), 1.2f, 0.2f, 1.2f, alt);
        }
    }
#undef X_
#undef Y_
    fade(SDL_min(0.45f + T / 3, (30.5f - T) / 6));
    critical(cx, cy, ramp, alt);
}

/* sparkles (25): stars that burst over it one after another; (50) small ones */
static void fx_twinkle(void) {
    const int n = (bad ? 4 : 6 + 3 * J) + (good ? 3 : 0);
    int i, m;
    for (i = 0; i < n; i++) {
        const float st = i * (end - 11) / (n - 1), q = t - st, u = q / 10, x = cx + (hsh(i, 571) * 2 - 1) * (42 + 22 * J), y = cy + (hsh(i, 572) * 2 - 1) * (38 + 9 * J), s = (look ? 12 : 27) * k * (0.65f + 0.6f * hsh(i, 573));
        glint(x, y, s, u, i & 1 ? alt : ramp);
        if (!look && u > 0.15f) {
            flare(x, y, s * 0.8f, u * 1.1f - 0.1f, i & 1 ? ramp : alt);
        }
        for (m = 0; m < 8 && u > 0.1f && u < 1; m++) {
            const float a = m * 0.785f + i, d = s * (0.4f + 0.9f * smo(u));
            disc(x + cosf(a) * d, y + sinf(a) * d + 4 * u * u, 1.5f * (1 - u) + 0.3f, 1.5f * (1 - u) + 0.3f, 3, 6, m & 1 ? ramp : alt);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* a clean hit of technique (0): data that comes apart in squares; (1) broken spokes. Over in a sixth of a second */
static void fx_pixels(void) {
    const int n = (bad ? 40 : 80 + 34 * J) + (good ? 40 : 0);
    const float u = t / end, R = (64 + 7 * J) * k;
    int i, m;
    for (i = 0; i < n; i++) {
        const float a = i * 2.399f, d = R * sqrtf((i + 0.5f) / n) * (look ? 0.3f + 1.2f * smo(u + 0.1f) : 1.12f - 0.62f * smo(u)), s = (1.4f + 2.6f * hsh(i, 581)) * k * (1 - 0.75f * u), x = floorf((cx + cosf(a) * d) / 3) * 3, y = floorf((cy + sinf(a) * d) / 3) * 3;
        const Uint32 color = (i % 3 ? ramp : alt)[SDL_clamp((int)(6.5f - 5 * d / R + 1.5f * hsh(i, 582) - 2 * u), 0, 6)];
        if (hsh(i, 583) < u * 1.25f - 0.35f) {
            continue;
        }
        for (int Y = SDL_max(0, (int)((y - s) * Z)); Y < SDL_min(H, (int)((y + s) * Z)); Y++) {
            for (int X = SDL_max(0, (int)((x - s) * Z)); X < SDL_min(W, (int)((x + s) * Z)); X++) {
                px[Y * W + X] = color;
            }
        }
    }
    for (i = 0; i < (look ? 5 : 4); i++) {
        const float a = look ? -1.5708f + i * 1.2566f : 0.6f + i * 1.5708f + (i & 1 ? 0.4f : -0.0f);
        for (m = 0; m < 9; m++) {
            const float p = R * (0.35f + (0.5f + 1.3f * u) * m / 8 + 0.5f * u), g = (4.2f - 0.25f * m) * k * (1 - 0.8f * u);
            stroke(cx + cosf(a) * p, cy + sinf(a) * p, cx + cosf(a) * (p + R * 0.05f), cy + sinf(a) * (p + R * 0.05f), g, g, 1.3f - 0.09f * m, m & 1 ? alt : ramp);
        }
    }
    for (i = 0; i < 2; i++) {
        ringl(cx, cy, R * (0.42f + 0.3f * i) * (1 - 0.45f * u), R * (0.42f + 0.3f * i) * (1 - 0.45f * u), 3.4f * k * (1 - u), 0.3f, i + u, 1.4f - 0.5f * u, i ? alt : ramp);
    }
    if (u < 0.6f) {
        piece(px, STAR, cx, cy, 52 * k * (1 - u), 1, 0.3f, 1.7f, 0.1f, 0, ramp, 255);
    }
    if (crit) {
        for (i = 0; i < 12; i++) {
            const float a = i * 0.5236f + 0.2f;
            spike(px, cx, cy, a, R * (0.5f + u), R * (0.9f + 1.1f * u), 5 * (1 - u), 1.4f - 0.7f * u, alt);
        }
    }
}

/* ---- the help a Digimon gives itself ---- */

/* a star of four points, S long, with hollow sides: white in its middle, then R's colours out to the edge */
static void spark(float x0, float y0, float s, float alpha, Ramp r) {
    for (int y = (int)((y0 - s) * Z); s > 0.6f && y < (int)((y0 + s) * Z) + 1; y++) {
        for (int x = (int)((x0 - s) * Z); x < (int)((x0 + s) * Z) + 1; x++) {
            const float dx = fabsf((x + 0.5f) / Z - x0) / s, dy = fabsf((y + 0.5f) / Z - y0) / s, v = sqrtf(dx) + sqrtf(dy) - 0.03f, c = dist(dx, dy) * 3.6f;
            if (v < 1 || c < 1) {
                over(x, y, r[v < 0.5f ? 6 : v < 0.61f ? 5 : v < 0.75f ? 4 : v < 0.9f ? 3 : 2], alpha * (v < 0.93f ? 1 : v < 1 ? 0.7f : 0.45f * (1 - c)));
            }
        }
    }
}

/* a round light, S its halo: a pale heart, a bright skin and a halo that goes out softly */
static void glow(float x0, float y0, float s, float alpha, Ramp r) {
    for (int y = (int)floorf((y0 - s) * Z); y < (y0 + s) * Z; y++) {
        for (int x = (int)floorf((x0 - s) * Z); x < (x0 + s) * Z; x++) {
            const float dx = (x + 0.5f) / Z - x0, dy = (y + 0.5f) / Z - y0, l2 = dx * dx + dy * dy;
            if (l2 < s * s) {
                const float l = sqrtf(l2) / s;
                over(x, y, r[l < 0.15f ? 6 : l < 0.27f ? 5 : l < 0.38f ? 4 : l < 0.55f ? 3 : 2], alpha * (l < 0.38f ? 1 : (1 - l) * (1 - l) * 2));
            }
        }
    }
}

/* one of the bunches of light that hang about: a star with ten dots round it, each with a moment of its own; U of 1 its life */
static void bunch(float x, float y, float s, float u, int seed, Ramp r) {
    if (u <= 0 || u >= 1) {
        return;
    }
    for (int i = 0; i < 10; i++) {
        const float a = i * 2.399f + seed, d = (8 + 17 * hsh(seed, i + 640)) * s, w = sinf(sat(u * 1.5f - 0.5f * hsh(seed, i + 650)) * 3.1416f);
        if (w > 0.1f) {
            glow(x + cosf(a) * d, y + sinf(a) * d * 0.8f + 5 * u, (i == 4 ? 5 : 1.6f + 1.1f * hsh(seed, i + 660)) * s, 255 * w, r - 1); /* a colour darker than the star */
        }
    }
    spark(x, y + 5 * u, 12 * s * (0.35f + 0.65f * sinf(u * 3.1416f)), 255 * smo(sinf(u * 3.1416f) * 2), r);
}

/* a triangle of the seal, its centre at D along A and its point S further out, put through M: a dark edge, FILL, and LIT set into it */
static void wedge(const float *m, float d, float a, float s, Uint32 edge, Uint32 fill, Uint32 lit, float alpha) {
    float q[3][2], e[3][3], x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, turn, deep;
    for (int i = 0; i < 3; i++) {
        const float u = cosf(a) * d + cosf(a + i * 2.0944f) * s, v = sinf(a) * d + sinf(a + i * 2.0944f) * s;
        q[i][0] = cx + m[0] * u + m[1] * v, q[i][1] = cy + m[2] * u + m[3] * v;
        x0 = SDL_min(x0, q[i][0]), x1 = SDL_max(x1, q[i][0]), y0 = SDL_min(y0, q[i][1]), y1 = SDL_max(y1, q[i][1]);
    }
    turn = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[1][1] - q[0][1]) * (q[2][0] - q[0][0]);
    deep = fabsf(turn) / (dist(q[1][0] - q[0][0], q[1][1] - q[0][1]) + dist(q[2][0] - q[1][0], q[2][1] - q[1][1]) + dist(q[0][0] - q[2][0], q[0][1] - q[2][1]) + 0.01f); /* from a side to its heart */
    for (int i = 0; i < 3; i++) { /* how far a pixel is out of each side */
        const int j = (i + 1) % 3;
        const float ex = q[j][0] - q[i][0], ey = q[j][1] - q[i][1], l = (turn > 0 ? 1 : -1) / (dist(ex, ey) + 0.001f);
        e[i][0] = ey * l, e[i][1] = -ex * l, e[i][2] = -(q[i][0] * e[i][0] + q[i][1] * e[i][1]);
    }
    for (int y = (int)(y0 * Z) - 1; y < (int)(y1 * Z) + 2; y++) {
        for (int x = (int)(x0 * Z) - 1; x < (int)(x1 * Z) + 2; x++) {
            const float X = (x + 0.5f) / Z, Y = (y + 0.5f) / Z, o = SDL_max(SDL_max(e[0][0] * X + e[0][1] * Y + e[0][2], e[1][0] * X + e[1][1] * Y + e[1][2]), e[2][0] * X + e[2][1] * Y + e[2][2]);
            if (o < 0.25f) {
                const float line = SDL_min(1.0f, deep * 0.3f);
                over(x, y, o > -line ? edge : o > -deep * 0.52f ? fill : lit, alpha * sat(0.5f - o * Z));
            }
        }
    }
}

/* a band of the seal, V of 1 across it and A of 1 round it, L its radius: courses of uneven stones one can see through. The colour, its alpha in OUT */
static Uint32 stones(float v, float a, float l, float tall, int n, int seed, float *out) {
    const float c = a * n;
    int s = (int)floorf(c), id;
    float from, to, d, half;
    s -= c < s + 0.6f * hsh(s % n, seed);
    from = s + 0.6f * hsh((s + n) % n, seed), to = s + 1 + 0.6f * hsh((s + 1) % n, seed), id = (s + n) % n;
    d = SDL_min(c - from, to - c) * l * 6.2832f / n; /* to the joint beside it */
    half = hsh(id, seed + 1);
    if (half < 0.72f) { /* two courses, or one tall stone; and some of a course are cut again */
        const float at = 0.36f + 0.4f * half;
        const int up = v > at;
        d = SDL_min(d, fabsf(v - at) * tall), id = id * 2 + up + 100;
        if (hsh(id, seed + 2) < 0.6f) {
            const float mid = from + (to - from) * (0.3f + 0.4f * hsh(id, seed + 3));
            d = SDL_min(d, fabsf(c - mid) * l * 6.2832f / n), id = id * 2 + (c > mid) + 300;
        }
    }
    half = hsh(id, seed + 4);
    *out = d < 0.6f ? 0 : d < 1.2f ? 190 : 80 + 120 * half;
    return ramp[d < 1.2f ? (half > 0.35f ? 2 : 1) : half > 0.7f ? 2 : half > 0.3f ? 1 : 0];
}

/* The seal of the healings: a band of stones between two rings, a ring inside, eight triangles, and one in the middle with three beside it.
   S its size, tipped over a diagonal by TIP of 1; BAND, IN: how far each part has turned; LAMP: the burst that lights what it goes by;
   SENT: how far out the three are; HOT: the middle's light; LIT: up to which of the eight are alight, all of them from 8 on.
   TRAIL: what it leaves behind, without the stones */
static void seal(float s, float tip, float band, float in, float lamp, float sent, float hot, float lit, float alpha, int trail) {
    const float ax = 1.25f - 0.95f * tip, c = cosf(ax), d = sinf(ax), w = s * (1 + 0.42f * tip), h = s * (1 - 0.93f * smo(tip)), thin = (0.45f + 0.55f * h / SDL_max(s, 0.01f)) * SDL_min(1.0f, 0.3f + 0.7f * s);
    const float m[4] = {w * c * c + h * d * d, (w - h) * c * d, (w - h) * c * d, w * d * d + h * c * c}, n[4] = {c * c / w + d * d / h, (1 / w - 1 / h) * c * d, (1 / w - 1 / h) * c * d, d * d / w + c * c / h};
    static const float RING[5] = {40, 67, 80, 88, 103};
    const int rings = J > 2 ? 5 : 3;
    const float far = (RING[rings - 1] + 3) * w, most = (RING[rings - 1] + 3) * (RING[rings - 1] + 3);
    int i;
    if (s < 0.04f || alpha < 24) {
        return;
    }
    for (int y = SDL_max(0, (int)((cy - far) * Z)); y < SDL_min(H, (int)((cy + far) * Z)); y++) {
        const float dy = (y + 0.5f) / Z - cy, qa = n[0] * n[0] + n[2] * n[2], qb = (n[0] * n[1] + n[2] * n[3]) * dy / qa, qc = qb * qb - ((n[1] * n[1] + n[3] * n[3]) * dy * dy - most) / qa, wide = qc > 0 ? sqrtf(qc) : -1; /* the stretch of the row that is in it */
        for (int x = SDL_max(0, (int)((cx - qb - wide) * Z)); x < SDL_min(W, (int)((cx - qb + wide) * Z) + 1); x++) {
            const float dx = (x + 0.5f) / Z - cx, u = n[0] * dx + n[1] * dy, v = n[2] * dx + n[3] * dy, l2 = u * u + v * v;
            float l, g, near = 1e9f, a;
            int out;
            if (l2 > most || l2 < 36 * 36) {
                continue;
            }
            l = sqrtf(l2);
            if (l > 43 && l < 64) {
                continue; /* nothing but the triangles there */
            }
            g = tip > 0 ? l / dist(n[0] * u + n[2] * v, n[1] * u + n[3] * v) : s; /* its own pixels in one of the screen's */
            for (i = 0; i < rings; i++) {
                near = SDL_min(near, fabsf(l - RING[i]) * g);
            }
            if (near < 1.7f * thin) {
                over(x, y, ramp[near > 1.05f * thin ? 0 : fabsf(l * w - lamp) < 9 ? 4 : 3], alpha * (near > 1.05f * thin ? 0.75f : 1));
                continue;
            }
            out = l > RING[3];
            if (!trail && ((l > RING[1] && l < RING[2]) || out)) {
                float strong;
                a = turns(v, u) - (out ? -band * 0.8f : band) * 0.159155f;
                a -= floorf(a);
                Uint32 color = out ? stones((l - 88) / 15, a, 95, 15, 30, 690, &strong) : stones((l - 67) / 13, a, 73, 13, 26, 680, &strong);
                over(x, y, color, alpha / 255 * strong);
            }
        }
    }
    for (i = 0; i < 8; i++) {
        const float on = lit - i, by = sat(1.3f - fabsf(51 * w - lamp) / 12), flash = SDL_max(by, on > 0 ? sat(1 - (on - 1) / 2.5f) : 0);
        const int cold = on <= 0;
        wedge(m, 51, (J > 1 ? in : band) + i * 0.7854f, 9.2f * (1 + 0.24f * flash), smoke[0], smoke[cold ? 1 : flash > 0.5f ? 5 : 3], smoke[cold ? 2 : flash > 0.5f ? 6 : 4], alpha);
    }
    wedge(m, 0, in, 25, smoke[0], smoke[hot > 0.6f ? 5 : hot > 0.2f ? 4 : 3], smoke[hot > 0.2f ? 6 : 4], alpha);
    for (i = 0; i < 3; i++) {
        wedge(m, 22 + sent * 57, in + 1.0472f + i * 2.0944f, 10.8f * (1 + 0.4f * sent), smoke[0], smoke[sent > 0.1f ? 4 : 3], smoke[sent > 0.1f ? 6 : 4], alpha);
    }
}

/* healing (33), a state cured (34), both (35): the seal opens in front of it out of a burst, turns, and tips over as it leaves */
static void fx_seal(void) {
    static const float AT[4][3] = {{0, 99, 99}, {0, 13, 99}, {0, 9, 18}, {0, 9, 18}}; /* when each burst opens */
    const float size = (0.9f + 0.03f * J) * (good ? 1.06f : bad ? 0.85f : 1), leave = end - 7, open = sat((t - 4) / 4), spin = t * 0.13f - 2.2f * (1 - smo((t - 4) / 7));
    float lamp = -99, hot = 0;
    int i;
    for (i = 0; i < 3; i++) {
        const float u = (t - AT[J][i] + 0.6f) / 10;
        if (u > 0 && u < 1 && AT[J][i] < leave - 4) {
            const float R = 8 + 92 * u;
            corona(cx, cy, R, 9 + 38 * sqrtf(u), 170 * (1 - u * u), 1 + (F + i * 4) / 3, blk);
            lamp = R, hot = i ? sat(1.5f - 4 * u) : 0;
        }
    }
    for (i = J > 2 && t > leave ? 2 : 0; i >= 0 && open > 0; i--) { /* a Mega's leaves itself behind as it tips */
        const float q = t - i * 1.1f, tip = sat((q - leave) / 6), grown = open * (1 + 0.1f * sinf(sat((t - 6) / 5) * 3.1416f));
        const float sent = J > 1 ? smo(sinf(sat((t - 10) / 13) * 3.1416f) * 1.1f) : 0;
        seal(size * grown, tip, spin, J > 1 ? -spin * 1.25f : spin, lamp, sent, hot, J > 0 ? (t - 9) * 0.85f : 18, 255 * sat((1 - tip) / 0.3f) * (i ? (0.6f - 0.15f * i) * sat((end - 1 - t) / 3) : 1), i);
    }
    for (i = 0; i < (bad ? 3 : 5 + 2 * J); i++) { /* the lights about it: two lots, one after the other */
        for (int lot = 0; lot < 2; lot++) {
            const int seed = i + lot * 20;
            const float a = i * 6.2832f / (bad ? 3 : 5 + 2 * J) + lot * 0.6f + 0.5f * hsh(seed, 670), d = 0.82f + 0.3f * hsh(seed, 671);
            bunch(cx + cosf(a) * (J > 2 ? 142 : 122) * d, cy + sinf(a) * 92 * d, 0.85f + 0.35f * hsh(seed, 672), (t - lot * end * 0.4f - 4 * hsh(seed, 673)) / (end * 0.42f), seed, alt);
        }
    }
    if (J > 2 && hot > 0) { /* and its middle flashes with each burst */
        glow(cx, cy, 34 * size * hot, 190 * hot, smoke);
        spark(cx, cy, 62 * size * hot, 255, smoke);
    }
    critical(cx, cy, ramp, alt);
}

/* a light of the field's at (x, y) of its middle, drawn in the four quarters at once. KIND: 0 round, 1 a cross, 2 a dot */
static void fourfold(float x, float y, float s, int kind, float alpha, Ramp r) {
    for (int i = 0; i < 4; i++) {
        const float X = cx + (i & 1 ? -x : x), Y = cy + (i & 2 ? -y : y);
        if (fabsf(X - cx) > 175 || fabsf(Y - cy) > 135) {
            continue;
        }
        if (kind == 1) {
            spark(X, Y, s, alpha, r);
        } else {
            glow(X, Y, s, alpha, r);
        }
    }
}

/* the field's (47): the whole screen a kaleidoscope of lights, folded over both ways, that turns about a burst that hardly grows */
static void fx_field(void) {
    const float leave = end - 6, in = smo((t + 1) / 4), front = J > 2 ? (t - end + 11.5f) * 22 : -99; /* the last wave */
    const int layers = J > 2 ? 3 : 1;
    int i, l;
    for (i = 0; i < (J > 1 ? 2 : 1); i++) {
        const float u = (t - i * 11) / 16, g = sat((u - 0.8f) / 0.2f);
        if (u >= 0 && u < 1) {
            corona(cx, cy, 34 + 12 * smo(u * 6) + 12 * u + 14 * g, 27 - 6 * g, 190 * smo(u * 6 + 0.3f) * (1 - g), 1 + F / 4, blk);
        }
    }
    for (l = 0; l < layers; l++) {
        const int n = J == 0 ? 60 : J == 1 ? 120 : J == 2 ? 96 : 56;
        const float speed = J > 2 ? (l - 0.6f) * 0.034f : 0.016f;
        for (i = 0; i < n; i++) {
            const int seed = i + l * 100, kind = i % 7 == 3 ? 1 : i % 5 < 2 ? 0 : 2;
            const float a = i * 2.399f + l + t * speed * (1 + 30 / (30 + (float)i)), d = 9 + 172 * sqrtf((i + 0.5f) / n) + 5 * sinf(t * 0.3f + i), x = fabsf(cosf(a) * d), y = fabsf(sinf(a) * d * 0.9f);
            const float beat = J > 0 && kind == 0 ? 1 + 0.45f * sinf(t * 0.75f - d * 0.05f) : 1, wave = J > 2 ? sat(1.2f - fabsf(d - front) / 20) : 0, gone = J > 2 ? sat((front - d - 16) / 60) : sat((t - leave) / 5);
            const float z = (kind == 0 ? 6 + 9 * hsh(seed, 681) * hsh(seed, 684) : kind == 1 ? 5 + 4 * hsh(seed, 682) : 2 + 1.8f * hsh(seed, 683)) * beat * (1 + 0.4f * wave);
            fourfold(x, y, z, kind, 255 * in * (1 - gone), wave > 0.3f ? smoke : i % 3 ? ramp : alt);
        }
    }
    for (l = 0; l < 2 && J > 1; l++) { /* lights in a row that draw a flower, which opens and closes */
        const float open = sinf(t * 0.4f + l * 1.6f), R = (l ? 104 : 66) * smo((t - 2) / 6);
        for (i = 0; i < 13 + 6 * l; i++) {
            const float a = (i + 0.5f) * 1.5708f / (13 + 6 * l), d = R * (1 + 0.32f * open * cosf(a * (l ? 8 : 4))), wave = sat(1.2f - fabsf(d - front) / 20), gone = J > 2 ? sat((front - d - 16) / 60) : sat((t - leave) / 5);
            fourfold(cosf(a) * d, sinf(a) * d * 0.95f, (i & 1 ? 3.2f : 6) * (1 + 0.35f * wave), 0, 255 * smo((t - 2) / 4) * (1 - gone), wave > 0.3f ? smoke : l ? alt : ramp);
        }
    }
    critical(cx, cy, ramp, alt);
}

static void fx_circle(void) {
    if (look == 0) {
        fx_seal();
    } else {
        fx_field();
    }
}

/* The badges (36 to 41) and the wings are painted large in the picture while it is still empty, taken out of it at half that size, smooth, and
   printed back wherever they go: turned, see-through, burning or in pieces. Their units: BADGE pixels of the print to 1. */
#define BADGE 84
#define SIDE 200 /* a badge's print */

/* a closed shape of N corners at (x0, y0), SX and SY its units, turned by ROT; ROUND: a smooth curve through them. ON: 0 fills anywhere, 1 only
   what is drawn, a colour only what has it, so that a shade stays inside what it shades. HALF: a line of EDGE round it, 0 for none */
static void blot(const float (*p)[2], int n, float x0, float y0, float sx, float sy, float rot, int round, Uint32 on, Uint32 fill, float half, Uint32 edge) {
    const float c = cosf(rot), d = sinf(rot);
    const int step = round ? 6 : 1, m = SDL_min(n, 28) * step;
    float q[168][2], by0 = 1e9f, by1 = -1e9f;
    for (int i = 0; i < m; i++) {
        const float *a = p[(i / step + n - 1) % n], *b = p[i / step], *e = p[(i / step + 1) % n], *f = p[(i / step + 2) % n], v = (float)(i % step) / step;
        float o[2];
        for (int j = 0; j < 2; j++) {
            o[j] = 0.5f * (2 * b[j] + (e[j] - a[j]) * v + (2 * a[j] - 5 * b[j] + 4 * e[j] - f[j]) * v * v + (3 * b[j] - a[j] - 3 * e[j] + f[j]) * v * v * v) * (j ? sy : sx);
        }
        q[i][0] = x0 + o[0] * c - o[1] * d, q[i][1] = y0 + o[0] * d + o[1] * c;
        by0 = SDL_min(by0, q[i][1]), by1 = SDL_max(by1, q[i][1]);
    }
    for (int i = 0, j = m - 1; half > 0 && i < m; j = i++) {
        line(q[j][0], q[j][1], q[i][0], q[i][1], half, edge);
    }
    for (int y = SDL_max(0, (int)(by0 * Z)); y < SDL_min(H, (int)(by1 * Z) + 1); y++) {
        const float Y = (y + 0.5f) / Z;
        float at[24];
        int s = 0;
        for (int i = 0, j = m - 1; i < m && s < 24; j = i++) {
            if ((q[i][1] > Y) != (q[j][1] > Y)) {
                const float v = q[i][0] + (q[j][0] - q[i][0]) * (Y - q[i][1]) / (q[j][1] - q[i][1]);
                int o = s++;
                for (; o > 0 && at[o - 1] > v; o--) {
                    at[o] = at[o - 1];
                }
                at[o] = v;
            }
        }
        for (int i = 0; i + 1 < s; i += 2) {
            for (int x = SDL_max(0, (int)(at[i] * Z + 0.5f)); x < SDL_min(W, (int)(at[i + 1] * Z + 0.5f)); x++) {
                Uint32 *to = &px[y * W + x];
                if (on == 0 || (on == 1 ? *to != 0 : *to == on)) {
                    *to = fill;
                }
            }
        }
    }
}

/* a line through N points as a pen leaves it: HALF wide in its middle, thin at both ends */
static void pen(const float (*p)[2], int n, float x0, float y0, float s, float half, Uint32 color) {
    float ox = 0, oy = 0;
    for (int i = 0, m = (n - 1) * 8; i <= m; i++) {
        const int g = SDL_min(i / 8, n - 2);
        const float *a = p[SDL_max(g - 1, 0)], *b = p[g], *e = p[g + 1], *f = p[SDL_min(g + 2, n - 1)], v = i / 8.0f - g,
                    x = x0 + s * 0.5f * (2 * b[0] + (e[0] - a[0]) * v + (2 * a[0] - 5 * b[0] + 4 * e[0] - f[0]) * v * v + (3 * b[0] - a[0] - 3 * e[0] + f[0]) * v * v * v),
                    y = y0 + s * 0.5f * (2 * b[1] + (e[1] - a[1]) * v + (2 * a[1] - 5 * b[1] + 4 * e[1] - f[1]) * v * v + (3 * b[1] - a[1] - 3 * e[1] + f[1]) * v * v * v);
        if (i) {
            line(ox, oy, x, y, SDL_max(half * sqrtf(sinf(3.1416f * (i - 0.5f) / m)), 0.3f), color);
        }
        ox = x, oy = y;
    }
}

/* a round of radius R and, from R0 on, its bevel: the ramp's LO to HI as it faces (LX, LY), where the light is */
static void hoop(float x0, float y0, float r0, float R, float lx, float ly, int lo, int hi, Ramp r) {
    for (int y = SDL_max(0, (int)((y0 - R) * Z)); y < SDL_min(H, (int)((y0 + R) * Z) + 1); y++) {
        const float dy = (y + 0.5f) / Z - y0, far = R * R - dy * dy, half = far > 0 ? sqrtf(far) : 0, hole = r0 * r0 > dy * dy ? sqrtf(r0 * r0 - dy * dy) : 0;
        for (int x = SDL_max(0, (int)((x0 - half) * Z + 0.5f)); x < SDL_min(W, (int)((x0 + half) * Z + 0.5f)); x++) {
            const float dx = (x + 0.5f) / Z - x0;
            if (fabsf(dx) < hole) {
                x = SDL_max(x, (int)((x0 + hole) * Z) - 1); /* over its hole */
            } else {
                px[y * W + x] = r[lo == hi ? lo : SDL_clamp(lo + (int)((hi - lo + 1) * (0.5f + 0.5f * (dx * lx + dy * ly) / (dist(dx, dy) + 0.01f))), lo, hi)];
            }
        }
    }
}

/* takes the top left 2W_ by 2H_ pixels out of the picture, at half their size */
static void take(Uint32 *to, int w, int h) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Uint32 *p = &px[y * 2 * W + x * 2], q[4] = {p[0], p[1], p[W], p[W + 1]}, n = 0, c[3] = {0};
            for (int i = 0; i < 4; i++) {
                if (q[i] != 0) {
                    n++, c[0] += q[i] & 255, c[1] += q[i] >> 8 & 255, c[2] += q[i] >> 16 & 255;
                }
            }
            to[y * w + x] = n ? (n * 255 / 4) << 24 | c[2] / n << 16 | c[1] / n << 8 | c[0] / n : 0;
            p[0] = p[1] = p[W] = p[W + 1] = 0;
        }
    }
}

/* prints PIC of W_ by H_ with its point (u0, v0) at (x0, y0), SX and SY picture pixels to each of its own, turned by ROT, at ALPHA of 255, MUCH of 1
   gone to TINT. WHICH: only the pixels that PART gives that number, NULL for all */
static void print(const Uint32 *pic, int w, int h, float u0, float v0, float x0, float y0, float sx, float sy, float rot, float alpha, Uint32 tint, float much, const Uint8 *part, int which) {
    const float c = cosf(rot), d = sinf(rot), ix = 1 / (fabsf(sx) < 0.02f ? 0.02f : sx), iy = 1 / (fabsf(sy) < 0.02f ? 0.02f : sy);
    float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    Uint32 from = 1, to = 0; /* the last colour tinted */
    if (alpha < 24) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        const float u = ((i & 1 ? w : 0) - u0) * sx, v = ((i & 2 ? h : 0) - v0) * sy, x = x0 * Z + u * c - v * d, y = y0 * Z + u * d + v * c;
        bx0 = SDL_min(bx0, x), bx1 = SDL_max(bx1, x), by0 = SDL_min(by0, y), by1 = SDL_max(by1, y);
    }
    for (int y = SDL_max(0, (int)by0); y < SDL_min(H, (int)by1 + 1); y++) {
        for (int x = SDL_max(0, (int)bx0); x < SDL_min(W, (int)bx1 + 1); x++) {
            const float dx = x + 0.5f - x0 * Z, dy = y + 0.5f - y0 * Z, u = (dx * c + dy * d) * ix + u0 - 0.5f, v = (dy * c - dx * d) * iy + v0 - 0.5f;
            const int U = (int)u, V = (int)v;
            const Uint32 *q = &pic[V * w + U];
            float a = 0, s[3] = {0};
            Uint32 color;
            if (u < 0 || v < 0 || U >= w - 1 || V >= h - 1 || (part != NULL && part[(int)(v + 0.5f) * w + (int)(u + 0.5f)] != which)) {
                continue;
            }
            if (q[0] == q[1] && q[0] == q[w] && q[0] == q[w + 1]) { /* most of it is flat */
                color = q[0], a = (float)(q[0] >> 24);
            } else {
                for (int i = 0; i < 4; i++) {
                    const Uint32 g = q[(i >> 1) * w + (i & 1)];
                    const float f = (i & 1 ? u - U : 1 - u + U) * (i & 2 ? v - V : 1 - v + V) * (float)(g >> 24);
                    a += f, s[0] += f * (g & 255), s[1] += f * (g >> 8 & 255), s[2] += f * (g >> 16 & 255);
                }
                color = a > 1 ? (Uint32)(s[2] / a) << 16 | (Uint32)(s[1] / a) << 8 | (Uint32)(s[0] / a) : 0;
            }
            if (a > 1) {
                if (much > 0 && color != from) {
                    from = color, to = blend(color, tint, much);
                }
                color = much > 0 ? to : color, a *= alpha / 255;
                if (a > 253) {
                    px[y * W + x] = color | 0xFF000000;
                } else {
                    over(x, y, color, a);
                }
            }
        }
    }
}

/* fire round (x0, y0) from R out: tongues that lean out, bend up and lick, each inside its own darker one. TALL the longest */
static void burn(float x0, float y0, float R, float tall, Ramp r) {
    R *= 0.6f + 0.4f * sat(tall / 24); /* as it dies it draws in */
    for (int pass = 0; pass < 4 && tall > 2; pass++) {
        for (int i = 0; i < 18; i++) {
            const float a = (i + 0.5f * hsh(i, 641)) * 0.34907f, c = fmodf(t * (0.1f + 0.05f * hsh(i, 642)) + hsh(i, 643), 1), l = tall * (0.5f + 0.7f * hsh(i, 644)) * (0.35f + 0.65f * sinf(c * 3.1416f)) * (1 - 0.17f * pass) * (sinf(a) > 0.3f ? 0.75f : 1);
            float ox = x0 + cosf(a) * R * 0.76f, oy = y0 + sinf(a) * R * 0.76f;
            for (int m = 1; m <= 12; m++) {
                const float u = m / 12.0f, w = R * 0.27f * (1 - 0.21f * pass) * (1 - 0.35f * u) * sqrtf(1.001f - u), x = x0 + cosf(a) * R * (0.76f + 0.42f * u * (1.5f - u)) + sinf(u * 4.5f - t * 1.0f + i * 1.7f) * R * 0.11f * u,
                            y = y0 + sinf(a) * R * (0.76f + 0.36f * u * (1.5f - u)) - l * u * (0.35f + 0.65f * u);
                line(ox, oy, x, y, w, r[3 + pass]);
                ox = x, oy = y;
            }
        }
    }
}

/* a soft ring at R, WIDE, whole all round: IN its inner side's colour, OUT its outer one's, white where they meet */
static void ripple(float x0, float y0, float R, float wide, Uint32 in, Uint32 out, float alpha) {
    Uint32 color[65];
    if (alpha < 40) {
        return;
    }
    for (int i = 0; i < 65; i++) {
        const float o = i / 32.0f - 1;
        color[i] = blend(blend(in, out, smo(o * 1.4f + 0.5f)), 0xFFFFFFFF, sat(1 - fabsf(o) * 4) * 0.7f);
    }
    for (int y = SDL_max(0, (int)((y0 - R - wide) * Z)); y < SDL_min(H, (int)((y0 + R + wide) * Z) + 1); y++) {
        const float dy = (y + 0.5f) / Z - y0, far = (R + wide) * (R + wide) - dy * dy, half = far > 0 ? sqrtf(far) : 0, near = (R - wide) * (R - wide) - dy * dy, hole = R > wide && near > 0 ? sqrtf(near) : 0;
        for (int x = SDL_max(0, (int)((x0 - half) * Z)); x < SDL_min(W, (int)((x0 + half) * Z) + 1); x++) {
            const float dx = (x + 0.5f) / Z - x0, o = (dist(dx, dy) - R) / wide;
            if (fabsf(dx) < hole - 1) {
                x = (int)((x0 + hole - 1) * Z); /* over its hole */
            } else if (fabsf(o) < 1) {
                const float e = 1 - o * o;
                over(x, y, color[(int)((o + 1) * 32)], alpha * e * (0.4f + 0.6f * e));
            }
        }
    }
}

/* one of the arrows all over the screen, S half its width; TT: where the light that runs through it is */
static void arrow(float x0, float y0, float s, int down, float tt, float alpha) {
    for (int y = SDL_max(0, (int)((y0 - s * 1.75f) * Z)); y < SDL_min(H, (int)((y0 + s * 1.75f) * Z) + 1); y++) {
        for (int x = SDL_max(0, (int)((x0 - s * 1.1f) * Z)); x < SDL_min(W, (int)((x0 + s * 1.1f) * Z) + 1); x++) {
            const float u = ((x + 0.5f) / Z - x0) / s, v = ((y + 0.5f) / Z - y0) / s * (down ? -1 : 1), a = fabsf(u), /* it points to v = -1.6 */
                        head = SDL_max((a - (v + 1.6f) * 0.74f) * 0.8f, v + 0.28f - a * 0.16f), stem = SDL_max(SDL_max(a - 0.44f + 0.05f * v, v - 1.6f), -v - 0.9f), d = SDL_min(head, stem) * s * Z;
            if (d < 0.5f) {
                const float l = fabsf(fmodf(v * 0.3f + tt + 8, 1) - 0.5f);
                over(x, y, d > -2 ? ramp[0] : ramp[l < 0.09f ? 5 : l < 0.17f ? 4 : u < 0 ? 3 : 2], alpha * (d > -2 ? 1 : l < 0.17f ? 0.92f : 0.74f) * SDL_min(1.0f, 0.5f - d));
            }
        }
    }
}

/* strength: a boxing glove that strikes upwards. smoke its leather, alt its metal and cuff; FULL: the studs, the seam and the laces */
static void glove(float x, float y, float s, int full) {
    static const float MITT[12][2] = {{-0.42f, 0.5f}, {-0.72f, 0.28f}, {-0.86f, -0.08f}, {-0.83f, -0.5f}, {-0.6f, -0.83f}, {-0.2f, -0.98f}, {0.24f, -0.96f}, {0.56f, -0.76f}, {0.71f, -0.42f}, {0.7f, -0.02f}, {0.58f, 0.3f}, {0.4f, 0.5f}},
                       LIT[11][2] = {{-0.76f, -0.1f}, {-0.74f, -0.46f}, {-0.54f, -0.75f}, {-0.18f, -0.89f}, {0.2f, -0.87f}, {0.47f, -0.7f}, {0.57f, -0.44f}, {0.44f, -0.2f}, {0.14f, 0}, {-0.24f, 0.04f}, {-0.56f, -0.08f}},
                       FOLD[10][2] = {{-0.68f, -0.16f}, {-0.5f, -0.02f}, {-0.22f, 0.03f}, {0.08f, -0.03f}, {0.32f, -0.2f}, {0.4f, -0.2f}, {0.26f, 0.06f}, {0, 0.2f}, {-0.3f, 0.23f}, {-0.58f, 0.1f}},
                       PALM[8][2] = {{-0.6f, 0.1f}, {-0.3f, 0.23f}, {0, 0.2f}, {0.24f, 0.06f}, {0.26f, 0.24f}, {0.1f, 0.36f}, {-0.22f, 0.38f}, {-0.48f, 0.28f}}, HEEL[6][2] = {{-0.5f, 0.42f}, {-0.2f, 0.5f}, {0.3f, 0.48f}, {0.3f, 0.6f}, {-0.1f, 0.62f}, {-0.46f, 0.6f}},
                       CREASE[5][2] = {{-0.66f, -0.08f}, {-0.5f, 0.14f}, {-0.2f, 0.22f}, {0.08f, 0.14f}, {0.34f, -0.1f}},
                       THUMB[10][2] = {{0.34f, 0.5f}, {0.24f, 0.28f}, {0.3f, 0.02f}, {0.42f, -0.22f}, {0.6f, -0.35f}, {0.8f, -0.31f}, {0.92f, -0.1f}, {0.89f, 0.17f}, {0.74f, 0.4f}, {0.54f, 0.55f}},
                       BALL[8][2] = {{0.4f, 0.24f}, {0.42f, 0.02f}, {0.52f, -0.17f}, {0.66f, -0.25f}, {0.78f, -0.18f}, {0.8f, 0}, {0.68f, 0.2f}, {0.52f, 0.33f}}, NAIL[6][2] = {{0.5f, -0.04f}, {0.58f, -0.15f}, {0.67f, -0.18f}, {0.7f, -0.11f}, {0.62f, -0.05f}, {0.55f, 0.05f}},
                       SHINE[8][2] = {{-0.68f, -0.38f}, {-0.62f, -0.6f}, {-0.42f, -0.77f}, {-0.2f, -0.84f}, {-0.16f, -0.79f}, {-0.38f, -0.68f}, {-0.54f, -0.52f}, {-0.6f, -0.36f}}, SHINE2[5][2] = {{0.1f, -0.85f}, {0.3f, -0.81f}, {0.44f, -0.68f}, {0.38f, -0.65f}, {0.24f, -0.74f}},
                       NECK[4][2] = {{-0.4f, 0.4f}, {0.44f, 0.4f}, {0.46f, 0.7f}, {-0.42f, 0.7f}}, CUFF[8][2] = {{-0.41f, 0.7f}, {0.45f, 0.7f}, {0.5f, 0.9f}, {0.56f, 1.09f}, {0.3f, 1.13f}, {0, 1.14f}, {-0.3f, 1.13f}, {-0.52f, 1.09f}},
                       BAND[10][2] = {{-0.5f, 0.57f}, {-0.2f, 0.6f}, {0.24f, 0.6f}, {0.54f, 0.57f}, {0.59f, 0.66f}, {0.55f, 0.77f}, {0.24f, 0.81f}, {-0.2f, 0.81f}, {-0.51f, 0.77f}, {-0.55f, 0.66f}},
                       GLOSS[6][2] = {{-0.46f, 0.62f}, {-0.2f, 0.645f}, {0.16f, 0.645f}, {0.16f, 0.69f}, {-0.2f, 0.69f}, {-0.46f, 0.68f}}, FAR[4][2] = {{0.18f, 0.3f}, {0.7f, 0.3f}, {0.7f, 1.2f}, {0.24f, 1.2f}}, NEAR[4][2] = {{-0.3f, 0.7f}, {-0.12f, 0.7f}, {-0.16f, 1.2f}, {-0.38f, 1.2f}},
                       SEAM[5][2] = {{-0.8f, -0.42f}, {-0.5f, -0.3f}, {-0.1f, -0.27f}, {0.3f, -0.36f}, {0.66f, -0.56f}}, STUD[3][2] = {{-0.72f, -0.64f}, {0.44f, -0.88f}, {-0.1f, -0.58f}};
    const Uint32 ink = blk[6];
    const float o = s * 0.034f;
    blot(CUFF, 8, x, y, s, s, 0, 0, 0, alt[3], o * 1.4f, ink);
    blot(NEAR, 4, x, y, s, s, 0, 0, alt[3], alt[5], 0, 0);
    blot(NECK, 4, x, y, s, s, 0, 0, 0, alt[2], o * 1.4f, ink);
    blot(FAR, 4, x, y, s, s, 0, 0, alt[3], alt[1], 0, 0);
    blot(FAR, 4, x, y, s, s, 0, 0, alt[2], alt[1], 0, 0);
    if (full) { /* the laces, crossed over the slit of the cuff */
        for (int i = 0; i < 2; i++) {
            for (int m = 0; m < 4; m++) {
                const float a = m & 1 ? -1 : 1, Y = y + (0.88f + 0.13f * i) * s;
                line(x + (0.03f - 0.13f * a) * s, Y - 0.06f * s, x + (0.03f + 0.13f * a) * s, Y + 0.05f * s, m < 2 ? o * 1.15f : o * 0.6f, m < 2 ? alt[0] : alt[6]);
            }
        }
    }
    blot(BAND, 10, x, y, s, s, 0, 1, 0, smoke[3], o * 1.4f, ink);
    blot(FAR, 4, x, y, s, s, 0, 0, smoke[3], smoke[2], 0, 0);
    blot(GLOSS, 6, x, y, s, s, 0, 1, smoke[3], smoke[5], 0, 0);
    for (int i = full ? 0 : 2; i < 3; i++) { /* the studs: two half behind the fist, and one in front once it is there */
        const float X = x + STUD[i][0] * s, Y = y + STUD[i][1] * s, R = 0.15f * s;
        if (i == 2) {
            blot(MITT, 12, x, y, s, s, 0, 1, 0, smoke[3], o * 1.4f, ink);
            blot(LIT, 11, x, y, s, s, 0, 1, smoke[3], smoke[4], 0, 0);
            blot(HEEL, 6, x, y, s, s, 0, 1, smoke[3], smoke[2], 0, 0);
            if (!full) {
                break;
            }
            pen(SEAM, 5, x, y, s, o * 0.7f, smoke[3]);
        }
        hoop(X, Y, 0, R + o * 1.3f, 0, 0, 0, 0, i == 2 ? smoke : blk + 6);
        hoop(X, Y, R * 0.7f, R, -0.6f, -0.8f, 1, 5, alt);
        hoop(X, Y, 0, R * 0.72f, 0, 0, 4, 4, alt);
        hoop(X - R * 0.22f, Y - R * 0.25f, 0, R * 0.26f, 0, 0, 6, 6, alt);
    }
    blot(FOLD, 10, x, y, s, s, 0, 1, 1, smoke[2], 0, 0);
    blot(PALM, 8, x, y, s, s, 0, 1, 1, smoke[1], 0, 0);
    pen(CREASE, 5, x, y, s, o * 1.25f, smoke[0]);
    blot(SHINE, 8, x, y, s, s, 0, 1, 1, smoke[5], 0, 0);
    blot(SHINE, 8, x - 0.12f * s, y - 0.15f * s, s * 0.76f, s * 0.76f, 0, 1, smoke[5], smoke[6], 0, 0);
    blot(SHINE2, 5, x, y, s, s, 0, 1, 1, smoke[5], 0, 0);
    blot(THUMB, 10, x, y, s, s, 0, 1, 0, smoke[2], o * 1.3f, smoke[0]);
    blot(THUMB, 10, x + 0.07f * s, y + 0.02f * s, s * 0.9f, s * 0.9f, 0, 1, smoke[2], smoke[3], 0, 0);
    blot(BALL, 8, x, y, s, s, 0, 1, 1, smoke[4], 0, 0);
    blot(NAIL, 6, x, y, s, s, 0, 1, 1, smoke[5], 0, 0);
}

/* defense: a wide shield, one half in the light and the other in the shade, the same shape on both sides. smoke its gold, alt the relief; FULL: the sun */
static void shield(float x, float y, float s, int full) {
    static const float HALF[14][2] = {{0, -0.99f}, {0.12f, -0.98f}, {0.26f, -0.945f}, {0.44f, -0.875f}, {0.64f, -0.775f}, {0.82f, -0.675f}, {0.9f, -0.61f}, {0.915f, -0.1f}, {0.905f, 0.38f}, {0.83f, 0.51f}, {0.62f, 0.7f}, {0.36f, 0.89f}, {0.15f, 0.985f}, {0, 1.01f}},
                       RAY[3][2] = {{0, -0.71f}, {0.135f, -0.475f}, {0, -0.44f}};
    static const Uint8 TONE[4][2] = {{6, 2}, {5, 3}, {0, 0}, {4, 1}}; /* the rim's edge, the rim, the groove, the field: light, dark */
    static const float SIZE[4] = {1, 0.945f, 0.835f, 0.8f};
    for (int m = -1; m < 2; m += 2) {
        blot(HALF, 14, x, y, m * s, s, 0, 0, 0, blk[6], s * 0.05f, blk[6]);
    }
    for (int i = 0; i < 4; i++) {
        for (int m = -1; m < 2; m += 2) {
            blot(HALF, 14, x, y, m * s * SIZE[i], s * SIZE[i], 0, 0, 0, i == 2 ? alt[m < 0 ? 4 : 1] : smoke[TONE[i][m > 0]], 0, 0);
        }
    }
    for (int i = 0; full && i < 8; i++) { /* the sun's points, a face of each looking up into the light */
        const float a = i * 0.7854f;
        for (int m = -1; m < 2; m += 2) {
            const float at = sinf(a) + 0.1f * m * cosf(a), up = m * sinf(a); /* which half it is on, and how much it looks up */
            blot(RAY, 3, x, y, m * s, s, a, 0, 0, alt[(at < 0 ? 3 : 1) + (up < -0.3f || (at < 0 && up < 0.3f && fabsf(sinf(a)) < 0.1f))], s * 0.012f, smoke[0]);
        }
    }
    hoop(x, y, 0, s * 0.425f, 0, 0, 0, 0, smoke);
    hoop(x, y, s * 0.30f, s * 0.4f, -1, 0, 1, 1, alt);
    for (int i = 0; i < 5; i++) { /* the boss: ring in ring, split at the middle too */
        static const float R[5] = {0.4f, 0.3f, 0.2f, 0.13f, 0.065f};
        static const Uint8 C[5][2] = {{4, 1}, {4, 2}, {5, 1}, {5, 3}, {6, 5}};
        hoop(x, y, 0, s * R[i], -1, 0, C[i][1], C[i][1], i & 1 || i == 4 ? smoke : alt);
        for (int Y = (int)((y - s * R[i]) * Z); Y < (int)((y + s * R[i]) * Z) + 1; Y++) {
            const float dy = (Y + 0.5f) / Z - y, w = s * s * R[i] * R[i] - dy * dy;
            for (int X = w > 0 ? (int)((x - sqrtf(w)) * Z + 0.5f) : (int)(x * Z); X < (int)(x * Z); X++) {
                px[Y * W + X] = (i & 1 || i == 4 ? smoke : alt)[C[i][0]];
            }
        }
    }
}

/* speed: a clock at HOURS. smoke its gold, alt the face and the ink; FULL: the figures */
static void watch(float x, float y, float s, float hours, float blur, int full) {
    static const float ONE[3][2] = {{-0.3f, -0.6f}, {0.12f, -1}, {0.12f, 1}}, TWO[7][2] = {{-0.55f, -0.5f}, {-0.3f, -0.95f}, {0.3f, -0.95f}, {0.55f, -0.5f}, {0.35f, 0}, {-0.55f, 0.98f}, {0.62f, 0.98f}},
                       THREE[11][2] = {{-0.5f, -0.75f}, {-0.1f, -1}, {0.32f, -0.92f}, {0.47f, -0.52f}, {0.28f, -0.14f}, {-0.1f, -0.05f}, {0.34f, 0.08f}, {0.55f, 0.48f}, {0.36f, 0.9f}, {-0.1f, 1}, {-0.55f, 0.75f}},
                       SIX[12][2] = {{0.42f, -0.85f}, {0.05f, -1}, {-0.35f, -0.7f}, {-0.52f, 0}, {-0.5f, 0.5f}, {-0.2f, 0.97f}, {0.2f, 0.97f}, {0.5f, 0.6f}, {0.45f, 0.18f}, {0.15f, -0.08f}, {-0.2f, 0}, {-0.46f, 0.35f}},
                       LONG[11][2] = {{0, -0.78f}, {0.045f, -0.67f}, {0.115f, -0.55f}, {0.05f, -0.565f}, {0.03f, -0.52f}, {0.03f, -0.4f}, {0.07f, -0.33f}, {0.03f, -0.26f}, {0.035f, 0.1f}, {0.03f, 0.2f}, {0, 0.24f}},
                       SHORT[10][2] = {{0, -0.55f}, {0.05f, -0.46f}, {0.13f, -0.38f}, {0.135f, -0.3f}, {0.08f, -0.26f}, {0.03f, -0.28f}, {0.035f, -0.1f}, {0.04f, 0.06f}, {0.03f, 0.12f}, {0, 0.15f}};
    const float w = s * 0.021f;
    hoop(x, y, 0, s * 1.0f, 0, 0, 6, 6, blk);
    hoop(x, y, s * 0.9f, s * 0.95f, -0.6f, -0.8f, 1, 4, smoke);
    hoop(x, y, s * 0.83f, s * 0.915f, -0.6f, -0.8f, 2, 6, smoke);
    hoop(x, y, s * 0.78f, s * 0.835f, -0.6f, -0.8f, 0, 1, smoke);
    hoop(x, y, s * 0.7f, s * 0.79f, 0.6f, 0.8f, 2, 4, alt); /* the rim's shadow on the face */
    hoop(x + s * 0.012f, y + s * 0.02f, 0, s * 0.75f, 0, 0, 5, 5, alt);
    if (blur > 0.02f) { /* where the long hand has just been */
        const float at = hours * 6.2832f, c = sinf(at - blur / 2), d = -cosf(at - blur / 2), near = cosf(SDL_min(blur / 2, 3.1f));
        for (int Y = (int)((y - s * 0.72f) * Z); Y < (int)((y + s * 0.72f) * Z); Y++) {
            for (int X = (int)((x - s * 0.72f) * Z); X < (int)((x + s * 0.72f) * Z); X++) {
                const float dx = (X + 0.5f) / Z - x, dy = (Y + 0.5f) / Z - y, l = dist(dx, dy);
                float a;
                if (l > s * 0.72f || l < s * 0.12f || dx * c + dy * d < near * l) {
                    continue;
                }
                a = fmodf(at - atan2f(dx, -dy) + 6.2832f, 6.2832f) / blur;
                if (a < 1) {
                    px[Y * W + X] = blend(smoke[4], alt[5], a < 0.35f ? 0.3f : a < 0.68f ? 0.55f : 0.78f);
                }
            }
        }
    }
    for (int i = 0; i < 12; i++) {
        const float a = i * 0.5236f, c = sinf(a), d = -cosf(a);
        if (i % 3 || !full) {
            line(x + c * s * (i % 3 ? 0.65f : 0.56f), y + d * s * (i % 3 ? 0.65f : 0.56f), x + c * s * 0.7f, y + d * s * 0.7f, i % 3 ? w * 0.7f : w * 1.3f, alt[0]);
        }
    }
    if (full) {
        static const struct { const float (*p)[2]; int n; float x, y, turn; } FIG[5] = {{ONE, 3, -0.085f, -0.6f, 1}, {TWO, 7, 0.055f, -0.6f, 1}, {THREE, 11, 0.62f, 0, 1}, {SIX, 12, 0, 0.6f, 1}, {SIX, 12, -0.62f, 0, -1}};
        for (int m = 0; m < 5; m++) {
            for (int i = 1; i < FIG[m].n; i++) {
                const float g = FIG[m].turn * s * 0.105f, X = x + FIG[m].x * s, Y = y + FIG[m].y * s;
                line(X + FIG[m].p[i - 1][0] * g, Y + FIG[m].p[i - 1][1] * g, X + FIG[m].p[i][0] * g, Y + FIG[m].p[i][1] * g, w, alt[0]);
            }
        }
    }
    for (int m = 0; m < 6; m++) { /* the short hand and the long one: the shadow, the dark edge, a side in the light and one in the shade */
        const int hand = m / 3, i = m % 3;
        const float a = hand ? hours * 6.2832f : hours * 0.5236f, o = i ? 0 : s * 0.035f, c = i == 2 ? 1 : 0;
        for (int f = -1; f < 2; f += 2) {
            blot(hand ? LONG : SHORT, hand ? 11 : 10, x + o * 0.7f, y + o, f * s, s, a, 0, i ? 0 : 1, i == 0 ? alt[2] : i == 1 ? alt[0] : smoke[(f * cosf(a) + sinf(a) * f * 0.8f) * c < 0 ? 5 : 3], i == 1 ? s * 0.02f : 0, alt[0]);
        }
    }
    hoop(x, y, 0, s * 0.11f, 0, 0, 0, 0, alt);
    hoop(x, y, 0, s * 0.09f, -0.6f, -0.8f, 2, 5, smoke);
    hoop(x - s * 0.02f, y - s * 0.025f, 0, s * 0.03f, 0, 0, 6, 6, smoke);
}

/* the ring it comes out of, Q pictures old and FROM its first size: blue, then green in lilac, then yellow, and gone */
static void aura(float q, float from) {
    static const Uint8 IN[4] = {0, 2, 3, 5}, OUT[4] = {0, 3, 5, 5};
    const float u = q / 12, v = SDL_clamp(u * 2.8f, 0.0f, 2.999f), f = smo((v - (int)v - 0.55f) / 0.45f); /* each colour stays a while */
    if (u >= 0 && u < 1) {
        ripple(cx, cy, (from + (90 - from) * u) * k, (7 + 9 * smo(u * 1.6f)) * k, blend(blk[IN[(int)v]], blk[IN[(int)v + 1]], f), blend(blk[OUT[(int)v]], blk[OUT[(int)v + 1]], f), 255 * smo((1 - u) * 9));
    }
}

/* attack (36, 37), defense (38, 39) and speed (40, 41), up and down: what it is comes turning out of a ring of light, and arrows all over the screen say
   which way. Up: a light runs over it (Ultimate), it burns and throws its own light outwards (Mega). Down: it cracks, more with the stage, and the
   Mega's breaks. ramp the arrows, smoke and alt the badge, blk the ring's colours and the ink */
static void fx_boost(void) {
    Uint32 pic[SIDE * SIDE];
    Uint8 part[SIDE * SIDE];
    const int down = look & 1, what = look / 2, n = 10 + J / 2 * 2, broken = down && J > 1 && t >= 19;
    const float in = sat((t - 1) / 7), out = smo((end - 2 - t) / 5), size = 38 * (0.72f + 0.28f * k), hit = down ? t - 11 : t - 12;
    const float s = size * Z / BADGE * (what == 2 ? 1 + 0.9f * (1 - smo(in)) : 0.75f + 0.25f * smo(in)) * (1 + (hit > 0 && hit < 4 && !down ? 0.12f * sinf(hit * 0.785f) : 0)), spin = in < 1 ? cosf((1 - in) * (1 - in) * 9) : 1;
    float x = cx, y = cy + (down ? 1 : -1) * 6 * smo((t - 10) / 12), mx = 0.18f, my = -0.22f, seed[11][2];
    int i;
    /* the badge */
    if (what == 0) {
        glove(SIDE / 2, SIDE / 2 - 6, BADGE, J > 0);
        if (hit > 0 && !down) {
            y -= 9 * k * sinf(sat(hit / 7) * 3.1416f); /* it strikes */
        }
    } else if (what == 1) {
        shield(SIDE / 2, SIDE / 2, BADGE, J > 0);
    } else { /* fast forward; or slower and slower, still, and back */
        const float u = SDL_max(t - 6, 0.0f), T = down ? 10.1f + (u < 9 ? 0.16f * u - 0.0089f * u * u : 0.72f - 0.004f * (u - 9) * (u - 9)) : 10.1f + (0.05f + 0.02f * J) * u + 0.0022f * u * u;
        watch(SIDE / 2, SIDE / 2, BADGE + 4, T, down ? 0 : 6.2832f * (0.03f * J + 0.0044f * u) * smo(u / 5) * 1.6f, J > 0);
    }
    take(pic, SIDE, SIDE);
    for (i = 0; down && what == 0 && i < SIDE * SIDE / 2; i++) { /* the lowered glove hangs */
        const Uint32 p = pic[i];
        pic[i] = pic[SIDE * SIDE - 1 - i], pic[SIDE * SIDE - 1 - i] = p;
    }
    memset(part, 255, sizeof part);
    if (down && hit > 0) { /* the cracks: a star of them round where it gives, that reaches further at each blow */
        const float far = (J == 0 ? 0.62f : J == 1 ? 0.95f : 2) * (hit < 3 ? 0.45f : hit < 6 ? 0.75f : 1), wide = 0.017f + 0.005f * J;
        for (i = 0; i < 11; i++) {
            const float r = i < 4 ? 0.3f : 0.86f, b = (i < 4 ? i * 1.5708f : (i - 4) * 0.8976f + 0.4f) + (hsh(i, 631) - 0.5f) * 0.6f;
            seed[i][0] = mx * (i < 4) + cosf(b) * r * (0.85f + 0.3f * hsh(i, 632)), seed[i][1] = my * (i < 4) + sinf(b) * r * (0.85f + 0.3f * hsh(i, 633));
        }
        for (int Y = 0; Y < SIDE; Y++) {
            for (int X = 0; X < SIDE; X++) {
                Uint32 *p = &pic[Y * SIDE + X];
                float u = (X + 0.5f - SIDE / 2) / BADGE, v = (Y + 0.5f - SIDE / 2) / BADGE, d0 = 9, d1 = 9, l = dist(u - mx, v - my), e;
                int at = 0, by = 0;
                if (*p == 0) {
                    continue;
                }
                u += (nz(X, Y) - 0.5f) * 0.1f, v += (nz(X + 40, Y + 70) - 0.5f) * 0.1f;
                for (i = 0; i < 11; i++) {
                    const float d = dist(u - seed[i][0], v - seed[i][1]);
                    if (d < d0) {
                        d1 = d0, by = at, d0 = d, at = i;
                    } else if (d < d1) {
                        d1 = d, by = i;
                    }
                }
                part[Y * SIDE + X] = (Uint8)at;
                e = (d1 - d0) / (wide * SDL_max(0.0f, 1.25f - l / far)); /* thinner the further it is, down to nothing */
                if (l < far * 1.25f && e < 2.1f && (J > 1 || (at + by * 3) % 5)) {
                    *p = e < 1.25f ? (*p & 0xFF000000) | (blk[6] & 0xFFFFFF) : (*p & 0xFF000000) | (blend(*p, 0xFFFFFFFF, 0.45f) & 0xFFFFFF);
                }
            }
        }
        if (hit < 8 && fmodf(hit, 3) < 1.5f) {
            x += hit < 3 ? 2 : hit < 6 ? -2 : 1.5f; /* each blow shakes it */
        }
    }
    if (!down && J > 1 && hit > 0 && hit < 7) { /* a light runs over it: up the glove, outwards from the middle of the others */
        const float w = what ? hit * 0.24f - 0.1f : 1.3f - hit * 0.4f;
        for (i = 0; i < SIDE * SIDE; i++) {
            const float u = (i % SIDE + 0.5f - SIDE / 2) / BADGE, v = (i / SIDE + 0.5f - SIDE / 2) / BADGE, d = fabsf((what ? dist(u, v) : v + 0.35f * u * u) - w);
            if ((pic[i] >> 8 & 255) + (pic[i] & 255) > 120 && d < 0.17f) { /* but not over its outline */
                pic[i] = (pic[i] & 0xFF000000) | (blend(pic[i], 0xFFFFFFFF, d < 0.09f ? 0.85f : 0.45f) & 0xFFFFFF);
            }
        }
    }
    for (i = 0; i < n; i++) { /* the arrows, in columns that leave the badge free: the far ones smaller and slower */
        const int near = i / 2 % 3 != 1;
        const float X = cx + (i & 1 ? 1 : -1) * (44 + (i / 2 + 0.5f) / (n / 2) * 150), z = near ? 13 + J : 9.5f, c = fmodf(t * (near ? 0.034f : 0.022f) + (i / 2) * 0.618f + (i & 1) * 0.29f + 0.1f * hsh(i, 611), 1), Y = cy + (down ? c - 0.5f : 0.5f - c) * 340;
        for (int m = 0; m < 2; m++) {
            arrow(X, Y + (m ? (Y < cy ? 170 : -170) : 0), z, down, t * 0.11f + i * 0.37f, (near ? 255 : 190) * smo((t + 1) / 3) * smo((end - 1 - t) / 3));
        }
    }
    if (J > 1) {
        aura(t - 6, 34);
    }
    if (!down && J == 3) { /* its light leaves it, larger and larger, and what stays burns */
        for (i = 0; i < 2; i++) {
            const float q = (t - 13 - 6 * i) / 8, z = s * (1.05f + 1.05f * (1 - (1 - q) * (1 - q)));
            if (q > 0 && q < 1) {
                print(pic, SIDE, SIDE, SIDE / 2, SIDE / 2, x, y, z, z, 0, 215 * smo((1 - q) * 1.4f), smoke[5], 0.75f, NULL, 0);
            }
        }
        burn(x, y - (what ? 0 : 5), size, 40 * k * smo((t - 11) / 3) * smo((end - 5 - t) / 6), smoke);
    }
    if (broken) { /* two pieces of the Ultimate's come off, all of the Mega's: from where it gave, and down */
        for (i = 0; i < 11; i++) {
            const float q = t - 18, u0 = SIDE / 2 + seed[i][0] * BADGE, v0 = SIDE / 2 + seed[i][1] * BADGE, b = atan2f(seed[i][1] - my, seed[i][0] - mx), v = (J == 3 ? 3 : 1.4f) + 2.4f * hsh(i, 634);
            if (J == 3 || i == 6 || i == 9) {
                print(pic, SIDE, SIDE, u0, v0, x + (u0 - SIDE / 2) * s / Z + cosf(b) * v * q, y + (v0 - SIDE / 2) * s / Z + sinf(b) * v * q * 0.8f + 0.62f * q * q, s, s, (hsh(i, 635) - 0.5f) * 0.4f * q, 255 * smo((end - 1 - t) / 5), 0, 0, part, i);
            }
        }
    }
    for (i = 0; broken && i < SIDE * SIDE; i++) {
        pic[i] = part[i] == 6 || part[i] == 9 ? 0 : pic[i];
    }
    if (t > 1 && !(broken && J == 3)) { /* the glove turns over itself, the shield round, the clock comes from nearer */
        print(pic, SIDE, SIDE, SIDE / 2, SIDE / 2, x, y, s * (what == 1 ? spin : 1), s * (what == 0 ? spin : 1), 0, 255 * (0.35f + 0.65f * smo(in)) * out, blk[4], in < 1 ? 0.3f * (1 - in) : 0, NULL, 0);
    }
    aura(t, 13);
    if (!down && J > 0) { /* and a sparkle where the light is */
        glint(x - size * 0.52f, y - size * 0.62f, (8 + 3 * J) * k, (t - 15) / 8, alt);
    }
}

/* ---- the flourishes of physical techniques, and what leaves the user ---- */

/* what V of six keys is at S of 1, smoothly */
static float keyed(const float *v, float s) {
    const int i = SDL_clamp((int)(s * 5), 0, 4);
    const float f = s * 5 - i, a = v[SDL_max(i - 1, 0)], b = v[i], c = v[i + 1], d = v[SDL_min(i + 2, 5)];
    return 0.5f * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f * f * f);
}

/* a feather from (x, y) along A, L long and HALF wide, bending by BOW on its way: a pointed vane in a line of EDGE, INK wide, its lee side in the
   shade, and a thin quill. INK 0: only its shape */
static void vane(float x, float y, float a, float l, float half, float bow, float ink, Uint32 edge, Uint32 lit, Uint32 lee, Uint32 quill) {
    float p[20][2], q[11][2], h[11], X = x, Y = y;
    for (int i = 0; i < 11; i++) {
        const float u = i / 10.0f, b = a + bow * u;
        q[i][0] = X, q[i][1] = Y, h[i] = half * SDL_min(1.0f, 0.5f + 1.2f * u) * (u < 0.62f ? 1 : sqrtf(1 - (u - 0.62f) * (u - 0.62f) / 0.1444f * 0.9999f));
        X += cosf(b) * l / 10, Y += sinf(b) * l / 10;
    }
    for (int m = 0; m < (ink > 0 ? 3 : 1); m++) { /* its edge, the whole of it, its lee side */
        const float o = m ? 0 : ink;
        for (int i = 0; i < 10; i++) {
            const float b = a + bow * i / 10, nx = -sinf(b), ny = cosf(b), up = m == 2 ? 0.05f * h[i] : h[i] + o;
            p[i][0] = q[i][0] - nx * up, p[i][1] = q[i][1] - ny * up;
            p[19 - i][0] = q[i][0] + nx * (h[i] + o), p[19 - i][1] = q[i][1] + ny * (h[i] + o);
        }
        p[9][0] = q[10][0] + cosf(a + bow) * o * 1.6f, p[9][1] = q[10][1] + sinf(a + bow) * o * 1.6f;
        blot(p, 20, 0, 0, 1, 1, 0, 0, 0, m == 0 ? edge : m == 1 ? lit : lee, 0, 0);
    }
    for (int i = 1; ink > 0 && i < 9; i++) {
        line(q[i - 1][0], q[i - 1][1], q[i][0], q[i][1], ink * (0.6f - 0.035f * i), quill);
    }
}

#define WING_W 230 /* a wing's print, its shoulder's place in it and its pixels to a screen pixel at the size of the game's */
#define WING_H 250
#define WING_X 14
#define WING_Y 100
#define WING_S 2.2f

/* where the long feathers start and end, from the tip to the body, and when each comes off, of 1 */
static const float RX[6] = {56, 51, 43, 32, 17, 4}, RY[6] = {5, 8, 12, 16, 19, 22}, TX[6] = {95, 91, 77, 55, 27, 3}, TY[6] = {-2, 19, 37, 49, 54, 58};
static float shed(int i, float s) { return 0.55f * s + 0.45f * hsh(i, 645); }

/* the right wing, OPEN of 1 and turned by BEAT at its tip: the long feathers, the ones over them, the coverts
   and the bone they hang from. GONE of 1: the long ones have come off, from the tip in */
static void wing(float open, float beat, int rich, float gone) {
    static const float RIDGE[6] = {2.5f, 4, 6.5f, 9.5f, 12, 15}; /* the bone over each */
    static const float BONE[16][2] = {{0.5f, 28}, {-0.5f, 20}, {2, 14.5f}, {8, 12}, {20, 11}, {34, 8.5f}, {48, 4.5f}, {56, 2.6f}, {64, 1}, {62, 4}, {63, 6}, {54, 12}, {43, 18.5f}, {30, 23.5f}, {16, 27}, {5, 29.5f}},
                       LINE[8][2] = {{0.5f, 22}, {2.5f, 17}, {8, 13.8f}, {20, 12.6f}, {34, 10}, {48, 6}, {58, 3.4f}, {68, 1}};
    const float fold = 1 - open;
    float b[16][2], w[8] = {1, 2.4f, 2.9f, 2.6f, 2.2f, 1.8f, 1.2f, 0.4f};
    const int n = rich ? 17 : 11;
#define PUT(X, Y, OX, OY) \
    do { /* folded, the arm draws in and hangs; beating, the tip goes furthest */ \
        const float bx_ = (X) * (1 - 0.68f * fold), by_ = (Y)-22 + (X)*0.42f * fold, ba_ = beat * (0.3f + 0.7f * (X) / 95); \
        OX = (WING_X + (bx_ * cosf(ba_) - by_ * sinf(ba_)) * WING_S), OY = (WING_Y + (bx_ * sinf(ba_) + by_ * cosf(ba_)) * WING_S); \
    } while (0)
    for (int row = 0; row < (rich ? 5 : 3); row++) { /* the long ones; the second layer; the scales, the last ones on the down over their roots */
        const int m = row == 0 ? n : row == 1 ? n - 3 : n - 1;
        const float cut = row == 0 ? 1 : row == 1 ? 0.62f : row == 2 && rich ? 0.36f : row == 4 ? 0.17f : 0.22f;
        if (row == 1 && !rich) {
            continue;
        }
        if (row == (rich ? 3 : 2)) {
            for (int i = 0; i < 16; i++) {
                PUT(BONE[i][0] - (i > 8 ? 2 : 0), i > 8 || i == 0 ? BONE[i][1] - 3.5f : BONE[i][1], b[i][0], b[i][1]);
            }
            blot(b, 16, 0, 0, 1, 1, 0, 1, 0, ramp[5], 0, 0);
        }
        for (int pass = row && row != 4 ? 0 : 1; pass < 2; pass++) { /* each layer throws its shadow on the one below */
            for (int i = 0; i < m; i++) {
                const float s0 = (i + (row & 1 ? 0.5f : 0)) / (m - (row & 1 ? 0 : 1)), s = row > 2 ? 0.13f + 0.87f * s0 : row == 2 ? 0.05f + 0.95f * s0 : s0, rx = keyed(RX, s), ry = row == 4 ? 0.35f * keyed(RY, s) + 0.65f * keyed(RIDGE, s) : row == 3 ? keyed(RY, s) - 1 : keyed(RY, s), ex = keyed(TX, s) - rx, ey = keyed(TY, s) - ry, l = dist(ex, ey) * cut * (1 - 0.12f * fold);
                const float a = atan2f(ey, ex), hang = a + (1.72f - 0.32f * (1 - s) - a) * fold + beat * (0.4f + 0.6f * rx / 95), half = (row == 0 ? 2.9f - 0.9f * s : row == 1 ? 3.1f - 0.7f * s : 3.6f - 0.8f * s) * (rich ? 1 : 1.4f);
                float x, y;
                if (row == 0 && gone > shed(i, s)) {
                    continue;
                }
                PUT(rx, ry, x, y);
                if (pass == 0) {
                    vane(x, y + 2.6f * WING_S, hang, l * WING_S, half * WING_S, 0.16f * s, 0, ramp[0], 0, 0, 0);
                } else {
                    vane(x, y, hang, l * WING_S, half * WING_S, 0.16f * s, 0.9f, row == 4 ? ramp[3] : row > 1 ? ramp[1] : smoke[2], ramp[row == 0 ? 4 : row > 2 ? 6 : 5], ramp[row == 0 ? 2 : row == 1 ? 3 : row == 4 ? 5 : 4], ramp[row == 0 ? 1 : row == 4 ? 4 : 2]);
                }
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        PUT(LINE[i][0], LINE[i][1], b[i][0], b[i][1]);
        w[i] *= WING_S;
    }
    brush(b, w, 8, ramp[2], ramp[6], ramp[6]);
#undef PUT
}

/* wind that leaves (x0, y0) to both sides, from the angle A0 to A1 under the level: a crescent at R, WIDE in its middle, its front edge sharp */
static void swoosh(float x0, float y0, float R, float wide, float a0, float a1, float alpha, Uint32 front, Uint32 back) {
    for (int y = SDL_max(0, (int)(y0 * Z)); y < SDL_min(H, (int)((y0 + R) * Z) + 1); y++) {
        const float dy = (y + 0.5f) / Z - y0, far = R * R - dy * dy, half = far > 0 ? sqrtf(far) : 0, near = (R - wide) * (R - wide) - dy * dy, hole = R > wide && near > 0 ? sqrtf(near) : 0;
        for (int x = SDL_max(0, (int)((x0 - half) * Z)); x < SDL_min(W, (int)((x0 + half) * Z) + 1); x++) {
            const float dx = fabsf((x + 0.5f) / Z - x0), in = R - dist(dx, dy);
            if (dx < hole - 1) {
                x = (int)((x0 + hole - 1) * Z); /* over its hole */
            } else if (in > 0 && in < wide) {
                const float q = (atan2f(dy, dx) - a0) / (a1 - a0), h = q > 0 && q < 1 ? wide * sinf(q * 3.1416f) : 0;
                if (in < h) {
                    over(x, y, in < h * 0.4f ? front : back, alpha * (in < h * 0.4f ? 1 : 0.5f * (1 - (in / h - 0.4f) / 0.6f) + 0.2f));
                }
            }
        }
    }
}

/* (42) wings that open behind it, beat once, and go in loose feathers. The Ultimate's beat raises a wind; the Mega's has another pair behind and a halo */
static void fx_wings(void) {
    Uint32 pic[WING_W * WING_H];
    const float open = smo((t - 0.5f) / 7), q = t - 8, beat = q <= 0 ? -0.06f * open : q < 4 ? -0.06f - 0.34f * smo(q / 4) : q < 7 ? -0.4f + 0.68f * smo((q - 4) / 3) : 0.28f * expf(-(q - 7) * 0.4f) * cosf((q - 7) * 0.7f),
                gone = (t - end + 16) / 9, s = k * Z / WING_S * 0.98f, gap = 13 * k, y = cy - 6 - 4 * sinf(sat((q - 4) / 8) * 3.1416f) * k, left = 1 - smo((gone - 0.55f) / 0.5f);
    const int n = J ? 17 : 11;
    int i, d;
    wing(open, beat, J > 0, gone);
    take(pic, WING_W, WING_H);
    if (t < 12) {
        corona(cx, cy, (15 + 80 * smo(t / 13)) * SDL_min(k, 1.1f), 22, 165 * sat((14 - t) / 6), 1 + F / 3, alt);
    }
    for (i = 0; J > 1 && i < 3; i++) { /* the wind of the beat, down and out */
        const float u = (q - 4.5f - 2.2f * i) / 9;
        if (u > 0 && u < 1) {
            swoosh(cx, cy - 24, (62 + 110 * (1 - (1 - u) * (1 - u))) * k, (13 - 7 * u) * k, 0.12f + 0.1f * i, 1.5f - 0.1f * i, 190 * smo((1 - u) * 2), ramp[5], ramp[2]);
        }
    }
    if (J == 3) { /* the halo, and the pair behind */
        const float g = smo((t - 9) / 5) * smo((end - 4 - t) / 6);
        ripple(cx, cy - 10, 66 * k * (0.6f + 0.4f * g), 8 * k, alt[4], alt[3], 215 * g);
        for (d = -1; d < 2; d += 2) {
            print(pic, WING_W, WING_H, WING_X, WING_Y, cx + d * gap, y - 9 * k, d * s * 0.96f, s * 0.96f, -d * 0.5f * smo((t - 4) / 6), 235 * smo((t - 4) / 4) * left, ramp[1], 0.3f, NULL, 0);
        }
    }
    for (d = -1; d < 2; d += 2) {
        print(pic, WING_W, WING_H, WING_X, WING_Y, cx + d * gap, y, d * s, s, 0, 255 * (0.3f + 0.7f * smo(t / 5)) * left, 0, 0, NULL, 0);
    }
    for (i = 0; i < 4 * J; i++) { /* the beat shakes a few small ones off */
        const float f = q - 4 - 3 * hsh(i, 621), sw = sinf(f * 0.45f + i), z = (10 + 5 * hsh(i, 623)) * k * SDL_min(1.0f, (13 - f) / 4);
        if (f > 0 && f < 13) {
            d = i & 1 ? 1 : -1;
            vane(cx + d * (24 + 78 * hsh(i, 622) + f * (J > 1 ? 3.4f : 1.4f)) * k + sw * 4, cy + (26 + 14 * hsh(i, 624)) * k * 0.8f + f * 2.4f, (d > 0 ? 0.5f : 2.6f) + 0.7f * sw, z, z * 0.17f, 0.5f, 0.5f, smoke[2], ramp[5], ramp[3], ramp[1]);
        }
    }
    for (i = 0; gone > 0 && t < end - 2 && i < 2 * n; i++) { /* and at last each long one comes off and falls, swaying */
        const float at = (float)(i / 2) / (n - 1), f = (gone - shed(i / 2, at)) * 9, rx = keyed(RX, at), ry = keyed(RY, at), ex = keyed(TX, at) - rx, ey = keyed(TY, at) - ry;
        if (f > 0) {
            const float z = dist(ex, ey) * (0.9f - 0.3f * sat((f - 1) / 4)) * k * SDL_min(1.0f, (end - 2 - t) / 4), sway = sinf(f * 0.5f + i) - sinf((float)i),
                        a = atan2f(ey, ex) + sway * 0.4f + (hsh(i, 648) - 0.5f) * 0.3f * f;
            d = i & 1 ? 1 : -1;
            vane(cx + d * (gap + (rx + sway * 6 + f * 4 * (hsh(i, 646) - 0.2f)) * k), y + (ry - 22) * k + f * (1.2f + 5 * hsh(i, 647)) + 0.18f * f * f, d > 0 ? a : 3.1416f - a, z, SDL_min(2.6f * k, z * 0.17f), d * 0.3f, 0.5f, smoke[2], ramp[5], ramp[3], ramp[1]);
        }
    }
}

/* (43) it is aimed at: rings and marks that turn, close and lock */
static void fx_lock(void) {
    const float shut = smo(t / 11), R = (118 - 78 * shut) * k, q = t - 12, on = q > 0 ? (fmodf(q, 5) < 2.5f ? 1.5f : 0.9f) : 0.9f, out = smo((t - end + 6) / 6), turn = (1 - shut) * 3.4f;
    int i;
    for (i = 0; i < 4; i++) { /* the corners */
        const float a = turn + 0.785f + i * 1.5708f, c = cosf(a), s = sinf(a), x = cx + c * R * 1.25f, y = cy + s * R * 1.25f, l = 15 * k;
        stroke(x, y, x - (c - s) * l * 0.7f, y - (s + c) * l * 0.7f, 2 * (1 - out), 1.6f * (1 - out), on, ramp);
        stroke(x, y, x - (c + s) * l * 0.7f, y - (s - c) * l * 0.7f, 2 * (1 - out), 1.6f * (1 - out), on, ramp);
    }
    for (i = 0; i < 2 + J / 2; i++) {
        const float r = R * (0.95f - 0.3f * i) * (1 + 0.35f * out);
        ringl(cx, cy, r, r, (2.3f - 0.5f * i) * k, 0.18f + 0.8f * out, turn * (i & 1 ? -1.6f : 1) + t * 0.03f, on, i & 1 ? alt : ramp);
    }
    for (i = 0; i < 4; i++) {
        const float a = i * 1.5708f - turn, p = R * 0.7f, e = R * (1.1f - 0.75f * out);
        stroke(cx + cosf(a) * p, cy + sinf(a) * p, cx + cosf(a) * e, cy + sinf(a) * e, 0.6f, 2.2f * (1 - out) + 0.3f, on, alt);
    }
    if (q > 0) {
        disc(cx, cy, (11 + 1.5f * J) * k * pop(q) * (1 - out), (11 + 1.5f * J) * k * pop(q) * (1 - out), fmodf(q, 5) < 2.5f ? 3 : 1, 6, ramp);
        flare(cx, cy, (70 + 6 * J) * k, q / 10, ramp);
    }
}

/* (44) a flurry: cuts too fast to see, in the smoke it raises */
static void fx_flurry(void) {
    const int n = 9 + 6 * J;
    int i;
    puffs(9 + 4 * J, cx, cy + 14, 50 + 14 * J, 30 * k, 19 * k, 0, end - 3, smoke, 150);
    for (i = 0; i < n; i++) {
        const float st = 1 + i * (end - 11) / (n - 1), q = t - st, a = (hsh(i, 631) - 0.5f) * 1.1f + (i & 1 ? 3.1416f : 0), x = cx + (hsh(i, 632) * 2 - 1) * 34 * k, y = cy + (hsh(i, 633) * 2 - 1) * 46 * k, l = (52 + 30 * hsh(i, 634)) * k, u = q / 6;
        if (u > 0 && u < 1) {
            const float A = -l + 2 * l * smo(u * 1.8f - 0.75f), B = -l + 2 * l * smo(u * 2.4f), c = cosf(a), s = sinf(a), mx = x + c * (A + B) / 2, my = y + s * (A + B) / 2;
            stroke(mx, my, x + c * A, y + s * A, 3.1f * k * (1 - u * 0.6f), 0.3f, 1.4f, i % 3 ? ramp : alt);
            stroke(mx, my, x + c * B, y + s * B, 3.1f * k * (1 - u * 0.6f), 0.3f, 1.6f, i % 3 ? ramp : alt);
            if (u < 0.5f) {
                star(x + c * B, y + s * B, 8 * k * (1 - u), 1.5f, alt);
            }
        }
    }
}

/* (45) a sword of light, raised and let fall */
static void fx_sword(void) {
    static const float BLADE[7][2] = {{0, -3.4f}, {0.25f, -2.9f}, {0.24f, -0.1f}, {0.3f, 0}, {-0.3f, 0}, {-0.24f, -0.1f}, {-0.25f, -2.9f}},
                       GUARD[12][2] = {{-0.95f, -0.32f}, {-0.6f, -0.02f}, {0.6f, -0.02f}, {0.95f, -0.32f}, {0.85f, 0.14f}, {0.2f, 0.3f}, {0.15f, 0.95f}, {0.24f, 1.15f}, {-0.24f, 1.15f}, {-0.15f, 0.95f}, {-0.2f, 0.3f}, {-0.85f, 0.14f}};
    const float cut = end * 0.6f, q = t - cut, rot = (t < cut ? -0.75f + 1.35f * smo(t / 9) : 0.6f - 2.5f * smo(q / 3)) * side, s = (24 + 2.5f * J) * k * smo(t / 4), x = cx + 8 * side, y = cy + 22, wear = sat((q - 5) / 7);
    int i;
    flare(cx, cy, (80 + 8 * J) * k, t / 12, alt);
    for (i = 0; i < 9 && q > 0 && q < 8; i++) { /* the air it opens */
        const float a = rot - 1.5708f + i * 0.2f * side * smo(q / 3), b = a + 0.22f * side, R = s * 3.3f, w = (9 - i) * 0.55f * k * (1 - q / 8);
        stroke(x + cosf(a) * R, y + sinf(a) * R, x + cosf(b) * R, y + sinf(b) * R, w + 0.4f, w, 1.4f - 0.1f * i, i & 1 ? alt : ramp);
    }
    if (s > 2) {
        poly(BLADE, 7, x, y, s, rot, 1, 1.2f, ramp);
        stroke(x + sinf(rot) * s * 0.2f, y - cosf(rot) * s * 0.2f, x + sinf(rot) * s * 3, y - cosf(rot) * s * 3, s * 0.05f, 0.3f, 1.6f, ramp);
        poly(GUARD, 12, x, y, s, rot, 1, 1.1f, alt);
        if (t > 7 && t < cut) { /* it shines from the hilt to the point */
            const float u = (t - 7) / (cut - 7), p = s * 3.3f * u;
            glint(x + sinf(rot) * p, y - cosf(rot) * p, 26 * k, 0.15f + 0.6f * u, alt);
        }
    }
    flare(cx, cy, (92 + 8 * J) * k, (q - 2) / 9, ramp);
    motes(8 + 5 * J, 60 + 14 * J, 110, 2.4f, ramp, alt);
    erode(wear * 0.85f);
}

/* a blade's cut along the ellipse at (x0, y0), A and B its half sides, that goes to ROT: out by its left side, round the point and a little back. It is there from
   TAIL to HEAD of 1 of that way, THICK of the ellipse at its widest: white at the edge, torn behind. BODY 0: only its edge */
static void cut(float x0, float y0, float A, float B, float rot, float tail, float head, float thick, int body, Ramp r) {
    const float c = cosf(rot), d = sinf(rot), ex = sqrtf(A * A * c * c + B * B * d * d) * 1.06f, ey = sqrtf(A * A * d * d + B * B * c * c) * 1.06f, way = 3.1416f + 1.1f;
    if (head - tail < 0.02f || thick <= 0) {
        return;
    }
    for (int y = SDL_max(0, (int)((y0 - ey) * Z)); y < SDL_min(H, (int)((y0 + ey) * Z) + 1); y++) {
        for (int x = SDL_max(0, (int)((x0 - ex) * Z)); x < SDL_min(W, (int)((x0 + ex) * Z) + 1); x++) {
            const float dx = (x + 0.5f) / Z - x0, dy = (y + 0.5f) / Z - y0, u = (dx * c + dy * d) / A, v = (dx * d - dy * c) / B, in = 1 - dist(u, v);
            if (in > -0.05f && in < thick) {
                const float a = atan2f(v, u), q = (3.1416f - (a < -2.0f ? a + 6.2832f : a)) / way, s = (q - tail) / (head - tail);
                const float h = s > 0 && s < 1 ? thick * powf(s, 0.8f) * SDL_min(1.0f, (1 - s) * 5) : 0, w = in / SDL_max(h, 0.001f);
                if (h > 0.04f && w < 1) {
                    const float tear = nz((int)(q * 34), (int)(in * 190 + 40 * look));
                    if (w < 0) {
                        over(x, y, r[1], 235);
                    } else if (w < 0.3f || !body) {
                        over(x, y, r[w < 0.16f ? 6 : 5], 255);
                    } else if (tear > 0.18f + 0.5f * (w - 0.3f) * (1.4f - s)) {
                        over(x, y, r[w < 0.52f ? 4 : w < 0.78f ? 3 : 2], w < 0.78f ? 245 : 200);
                    }
                }
            }
        }
    }
}

/* (2021 to 2023) Dinohumon's sword, by look: a cut that rises, one that falls and the last, two at once. Each goes where the game's does, whose
   pictures they are: how far its middle is from the point, half its length and its way */
static void fx_slash(void) {
    static const float WAY[4][5] = {{-90, 70, 66, 17, -0.80f}, {-6, 54, 88, 21, 2.33f}, {50, 34, 124, 34, 2.34f}, {44, 46, 106, 24, 2.60f}};
    const float slow = look == 2 ? 1.25f : 1, big = 0.82f + 0.18f * k;
    int n, i;
    for (n = look == 2 ? 1 : 0; n >= 0; n--) {
        const float *w = WAY[look + n], q = (t / end * STEPS - 3.5f * n) / slow, A = w[2] * big, B = w[3] * big * (good ? 1.15f : 1), x = cx + w[0], y = cy + w[1], c = cosf(w[4]), d = sinf(w[4]);
        const float head = 1 - powf(1 - sat((q + 3) / 13), 2), tail = 0.92f * smo((q - 11) / 17), thick = (0.95f - 0.75f * smo((q - 13) / 14)) * (bad ? 0.7f : 1);
        if (q < 0) {
            continue;
        }
        if (J > 0 && !bad) { /* the air behind it */
            cut(x - d * 5 * big, y + c * 5 * big, A * 1.1f, B * 1.35f, w[4], tail * 0.7f, head * 0.93f, thick * 0.35f, 0, blk);
        }
        cut(x, y, A, B, w[4], tail, head, thick, 1, n ? alt : ramp);
        for (i = 0; i < 5 + 2 * J; i++) { /* what the edge throws, onwards */
            const float f = q - 5 - 5 * hsh(i, 701 + n), g = A * (1.5f * hsh(i, 702 + n) - 0.4f) + f * (4 + 5 * hsh(i, 703)), l = (hsh(i, 704 + n) * 2 - 0.9f) * B * (1.1f + 0.05f * f);
            if (f > 0 && f < 11) {
                stroke(x + c * g + d * l, y + d * g - c * l, x + c * (g + 16 - f) + d * l, y + d * (g + 16 - f) - c * l, 0.3f, (1.7f - 0.12f * f) * big, 1.5f - 0.07f * f, i % 3 ? ramp : alt);
            }
        }
        glint(x + c * A * 0.96f, y + d * A * 0.96f, (look == 2 ? 40 : 25) * big * (crit ? 1.5f : 1), (q - 6) / 11, alt);
    }
    if (look == 2 || crit) { /* the line it leaves open, and the flash on it */
        const float *w = WAY[look], q = (t / end * STEPS - 11) / 15, l = w[2] * big * (1.2f + 0.15f * J) * smo(q * 5), x = cx + w[0], y = cy + w[1];
        if (q > 0 && q < 1) {
            spike(px, x, y, w[4], l * smo(q * 1.3f - 0.3f), l, 4.5f * (1 - q) * big, 1.6f, alt);
            spike(px, x, y, w[4] + 3.1416f, l * smo(q * 1.3f - 0.3f), l, 4.5f * (1 - q) * big, 1.6f, alt);
            glint(x, y, 46 * big * (crit ? 1.3f : 1), q * 1.2f, alt);
        }
    }
    erode(sat((t - end + 7) / 8) * 0.8f);
}

/* (2013, of earth) Grizzmon's paw comes up: three claws tear through it from the ground, in a row, and drag stones and dust up behind them */
static void fx_claws(void) {
    const float u = t / end * STEPS, s = k * SDL_min(reach, 1.3f);
    int i, m, pass;
    billow(cx - 14, base + 3, 46 * k, 11 * k, u, 14, 9, 40);
    for (i = 0; i < 3; i++) {
        const float q = u - 1.8f * i, x = cx + (i - 1) * 27 * s, tall = (i == 1 ? 138 : 116) * s, wide = (i == 1 ? 7.5f : 6) * s * (bad ? 0.7f : 1);
        const float head = 1 - powf(1 - sat((q + 1.5f) / 7), 2), tail = smo((q - 5) / 13), thin = 1 - 0.6f * smo((q - 7) / 11);
        for (pass = 0; pass < 3 && q > 0 && tail < 0.98f; pass++) { /* the gouge, its glow and its edge: sharp at both ends, bent as an arm goes */
            float ox = 0, oy = 0;
            for (m = 0; m <= 14; m++) {
                const float a = m / 14.0f, p = tail + (head - tail) * a, X = x + (16 - 46 * p * p) * s, Y = base - 4 - tall * p, w = wide * thin * powf(sinf(3.1416f * (0.03f + 0.94f * a)), 0.8f);
                if (m > 0) {
                    line(ox, oy, X + (pass == 2 ? w * 0.3f : 0), Y, pass == 0 ? w + 1.6f : pass == 1 ? w : w * 0.4f, pass == 0 ? blk[1] : pass == 1 ? ramp[3 + (m > 8)] : alt[5 + (m > 6)]);
                }
                ox = X + (pass == 2 ? w * 0.3f : 0), oy = Y;
            }
        }
        for (m = 0; m < 5 + 2 * J; m++) { /* what each drags up, that falls back */
            const int n = i * 9 + m;
            const float z = q - 1 - 5 * hsh(n, 711), y = base - (7 + 7 * hsh(n, 712)) * s * z + 0.45f * z * z;
            if (z > 0 && y < base + 4) {
                chunk(x + ((hsh(n, 713) * 2 - 1) * 3 - 1) * z, y, (2.5f + 4 * hsh(n, 714)) * k * (1 - 0.03f * z), z * 0.5f, n, ramp[1], ramp[3], ramp[4]);
            }
        }
        thrown(x + 14 * s, base, 9 * k, 1.1f * k, q, 4 + J, 60 + 10 * i, ramp);
    }
    critical(cx, cy, ramp, alt);
    erode(sat((t - end + 7) / 8) * 0.8f);
}

/* (46) something is about to happen: a star and two rings. (1012) magic leaves the user: it gathers in what is round it, and goes */
static void fx_cast(void) {
    const float go = look ? end * 0.45f : 0, s = (look ? 30 : 44) * k;
    int i;
    if (look && t < go + 1) {
        const float u = t / go;
        for (i = 0; i < 16 + 7 * J; i++) {
            const float c = fmodf(u * 1.6f + hsh(i, 641), 1), a = i * 2.399f + c * 1.6f, d = s * (2.1f - 1.95f * c);
            stroke(cx + cosf(a) * d, cy + sinf(a) * d, cx + cosf(a - 0.14f) * (d + s * 0.4f * (1 - c)), cy + sinf(a - 0.14f) * (d + s * 0.4f * (1 - c)), 0.6f + 1.1f * c, 0.25f, 0.8f + 0.7f * c, i % 3 ? ramp : alt);
        }
        sigil(cx, cy, s * 1.35f * smo(u * 2), s * 1.35f * smo(u * 2), t * 0.2f, 10, 0.2f, ramp, alt);
        piece(px, PUFF + F % 4, cx, cy, s * (0.25f + 0.55f * u), 1, t * 0.4f, 1.8f, 0.15f, 0, ramp, 255);
        disc(cx, cy, s * 0.34f * u, s * 0.34f * u, 4, 6, ramp);
    }
    if (t >= go) {
        const float q = t - go, u = q / (look ? 11 : 9);
        if (u < 1) {
            piece(px, STAR, cx, cy, s * (1.35f - u) * (look ? 1.2f : 1), 1, 0.2f, 1.7f, 0.08f + 0.5f * u, 0, ramp, 255);
            for (i = 0; i < 4; i++) {
                spike(px, cx, cy, i * 1.5708f + (look ? 0.3f : 0), s * 0.9f * u * u, s * (0.8f + 1.1f * smo(u * 3)) * (i & 1 ? 1.2f : 1), 4 * k * (1 - u), 1.5f, alt);
            }
        }
        flare(cx, cy, s * (look ? 1.9f : 2.0f), (q - 1) / 13, ramp);
        flare(cx, cy, s * (look ? 1.4f : 2.2f), (q - (look ? 5 : 14)) / (look ? 11 : 15), alt);
        for (i = 0; i < 8 + 5 * J; i++) {
            const float a = i * 2.399f, v = (3 + 3 * hsh(i, 642)) * k, z = q - 1;
            if (z > 0 && z < 11) {
                star(cx + cosf(a) * v * z, cy + sinf(a) * v * z, 4.5f * (1 - z / 11), 1.4f, i & 1 ? ramp : alt);
            }
        }
    }
}

/* what comes out of the muzzle: fire (1013), ice (1014), smoke (1017) */
static void fx_muzzle(void) {
    const float s = 19 * k;
    int i;
    for (i = 0; i < 5 + J; i++) {
        const float q = t - i * 1.7f, u = q / 15, a = i * 2.2f, x = cx + cosf(a) * s * 0.55f * smo(u * 2), y = cy + sinf(a) * s * 0.4f * smo(u * 2) - (look == 2 ? 12 : 7) * u;
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, x, y, s * (0.55f + 0.45f * smo(u * 2)), 1, a + u, look == 2 ? 1.05f : 1.7f - 0.9f * u, 0.14f + 0.6f * u, 1.3f * SDL_max(0.0f, u - 0.3f), look == 2 ? smoke : ramp, 255);
        }
    }
    if (t < 9) {
        const float u = t / 9;
        for (i = 0; i < 7 + J; i++) {
            const float a = i * 6.2832f / (7 + J) + 0.4f;
            spike(px, cx, cy, a, s * 1.1f * u * u, s * (0.8f + 1.1f * smo(u * 3)) * (0.75f + 0.5f * hsh(i, 651)), 3.4f * k * (1 - u), 1.5f - 0.5f * u, i & 1 ? alt : ramp);
        }
        piece(px, STAR, cx, cy, s * 1.6f * (1 - u), 1, 0.4f, 1.7f, 0.1f, 0, ramp, 255);
    }
    flare(cx, cy, s * 2, (t - 1) / 11, look == 1 ? alt : ramp);
    for (i = 0; i < 9 + 5 * J; i++) {
        const float q = t - hsh(i, 652) * 7, a = hsh(i, 653) * 6.28f, v = (1.6f + 2.4f * hsh(i, 654)) * k, x = cx + cosf(a) * v * q, y = cy + sinf(a) * v * q + (look == 0 ? -0.05f : 0.07f) * q * q;
        if (q > 0 && q < 15) {
            if (look == 1 && i % 3 == 0) {
                flake(x, y, 5 * k * (1 - q / 15), q * 0.2f, 1.3f, alt);
            } else {
                disc(x, y, 1.9f * (1 - q / 15) + 0.3f, 1.9f * (1 - q / 15) + 0.3f, 3, 6, i & 1 ? ramp : alt);
            }
        }
    }
}

