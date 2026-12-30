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
        ringl(x, y, R, R * 0.92f, 1.8f * (1 - u) + 0.4f, 0.55f * u, u * 2, 1.3f - 0.6f * u, r);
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

/* a slab broken out of the ground at (x, b): HALF wide, TALL, leaning by TILT, UP of 1 out */
static void slab(float x, float b, float half, float tall, float tilt, float up, int seed, Ramp r) {
    float p[11][2];
    const float c = cosf(tilt), d = sinf(tilt), top = tall * up;
    for (int i = 0; i < 11; i++) { /* up its left side, along the broken top, down the right one */
        const float u = i < 4 ? -1 + 0.22f * hsh(seed, i + 334) : i < 7 ? -0.62f + 0.62f * (i - 4) : 1 - 0.22f * hsh(seed, i + 334), v = i < 4 ? i / 3.6f : i < 7 ? 0.84f + 0.34f * hsh(seed, i + 334) : (10 - i) / 3.6f,
                    X = u * half * (1 - 0.3f * SDL_min(v, 1.0f)), Y = v * top;
        p[i][0] = (X * c + Y * d) / tall, p[i][1] = (X * d - Y * c) / tall;
    }
    if (up > 0.03f) {
        poly((const float(*)[2])p, 11, x, b, tall, 0, 1, 0.62f, r);
        for (int i = 0; i < 3; i++) { /* its layers, and the light on an edge */
            const float v = top * (0.22f + 0.24f * i + 0.1f * hsh(seed, i + 345)), w = half * (0.8f - 0.12f * i), x0 = x + v * d - w * c * 0.9f, y0 = b - v * c - w * d * 0.9f, m = 0.35f + 0.5f * hsh(seed, i + 348);
            stroke(x0, y0, x0 + w * 1.7f * m * c, y0 + w * 1.7f * m * d + half * 0.16f, 0.7f, 0.4f, 0.05f, r);
        }
        stroke(x - half * 0.55f * c, b - half * 0.55f * d, x + top * 0.78f * d - half * 0.45f * c, b - top * 0.78f * c - half * 0.45f * d, half * 0.09f, half * 0.05f, 0.95f, r);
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

/* the ground breaks open and slabs of it stand up, one behind another */
static void fx_quake(void) {
    static const float AT[7][2] = {{0, 4}, {-40, -3}, {42, -2}, {-80, 5}, {82, 3}, {-118, -4}, {120, -3}};
    const int n = bad ? SDL_max(1, many - 2) : many;
    const float brk = end - 8;
    int i, m, o;
    for (i = 0; i < 5 + 2 * J; i++) { /* the cracks run out first */
        const float a = i * 2.399f, l = (46 + 26 * J) * k * smo(t / 5) * (0.6f + 0.5f * hsh(i, 380)), g = smo((end - t) / 4);
        float x = cx, y = base + 3;
        for (m = 1; m < 5 && g > 0; m++) {
            const float X = cx + cosf(a + (hsh(i, m + 381) - 0.5f) * 0.5f) * l * m / 4, Y = base + 3 + sinf(a) * l * 0.2f * m / 4;
            stroke(x, y, X, Y, (2.2f - 0.4f * m) * g, (1.9f - 0.4f * m) * g, good ? 0.75f : 0.05f, good ? alt : blk);
            x = X, y = Y;
        }
    }
    for (o = 0; o < 2; o++) {
        for (i = 0; i < n; i++) {
            const float st = 2 + i * (brk * 0.5f) / SDL_max(n - 1, 1), q = t - st, s = k * (i ? 0.7f + 0.3f * hsh(i, 391) : 1.15f), x = cx + AT[i][0] * side * (0.8f + 0.08f * J);
            float up = sat(q / 5);
            if ((AT[i][1] < 0) != (o == 0) || q <= 0) {
                continue;
            }
            up = 1 - (1 - up) * (1 - up);
            for (m = 0; m < 3; m++) {
                const float gone = sat((t - brk - i * 0.4f) / 5); /* they sink back */
                slab(x + (m == 2 ? 0 : (m * 2 - 1) * 14 * s), base + AT[i][1] + (m == 2 ? 4 : 1), (m == 2 ? 15 : 11) * s, (m == 2 ? 60 : 38) * s * reach, (m == 2 ? 0.05f : (m * 2 - 1) * 0.38f) + 0.12f * hsh(i, m + 392), up * (1 - gone * gone), i * 5 + m,
                     ramp);
            }
            dust(x, s, q, i);
            dust(x, s * 0.8f, t - brk - i * 0.4f, i + 11);
        }
    }
    puffs(bad ? 3 : 4 + 2 * J, cx, base, 46 + 20 * J, 14, 11 * k, 4, 24, smoke, 130);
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

/* thorned vines that grow out of the ground, wind round it and tighten */
static void fx_vines(void) {
    const int n = SDL_clamp((bad ? 2 : 3) + many / 2, 2, 8);
    const float grip = smo((t - end * 0.45f) / 4), wear = sat((t - end + 7) / 7);
    int i, m, o;
    for (i = 0; i < n; i++) {
        const float st = i * 1.6f, up = smo((t - st) / 12), x0 = cx + ((i + 0.5f) / n * 2 - 1) * (62 + 20 * J) * k * 0.8f, tall = (92 + 22 * hsh(i, 431)) * k * SDL_max(reach, 1.0f), ph = i * 1.9f, w = (3.4f + 0.5f * J) * (bad ? 0.75f : 1);
        float X = x0, Y = base + 5, p[19][2];
        if (up <= 0) {
            continue;
        }
        for (o = 0; o < 2; o++, X = x0, Y = base + 5) { /* the stem, then what grows from it */
        int points = 0;
        for (m = 1; m <= 18 && m <= up * 18 + 1; m++) {
            const float h = SDL_min((float)m / 18, up), sway = sinf(h * 7 + ph) * 26 * k * (1 - 0.45f * grip), pull = smo(h * 1.5f) * (0.72f + 0.2f * grip), x = x0 + (cx - x0) * pull + sway * smo(h * 2), y = base + 5 - tall * h, thin = w * (1 - 0.72f * h);
            const int gone = hsh(i * 20 + m, 432) < wear * 1.1f;
            if (o == 0) {
                p[points][0] = X, p[points++][1] = Y;
                if (gone || m == 18 || m + 1 > up * 18 + 1) {
                    if (!gone) {
                        p[points][0] = x, p[points++][1] = y;
                    }
                    if (points > 1) {
                        const float w0 = w * (1 - 0.72f * (h - (points - 1) / 18.0f));
                        tube((const float(*)[2])p, points, w0, thin, 1, blk, ramp);
                    }
                    points = 0;
                }
            } else if (!gone && m % 2 == 0) { /* thorns, and a leaf now and then */
                const float a = atan2f(y - Y, x - X) + (m & 2 ? 1.5f : -1.5f);
                spike(px, x, y, a, thin * 0.6f, thin + 6.5f * k * (good ? 1.3f : 1), 2.1f, 1.35f, alt);
                if (m % 6 == 0) {
                    leaf(x - cosf(a) * 9 * k, y - sinf(a) * 9 * k, 9 * k, a + 3.14f, 1, ramp);
                }
            }
            X = x, Y = y;
        }
        }
        dust(x0, 0.6f * k, t - st, i + 20);
    }
    if (grip > 0 && wear < 1) { /* where they bite */
        for (i = 0; i < (bad ? 4 : 8 + 4 * J); i++) {
            const float q = t - end * 0.45f - 4 * hsh(i, 441), a = i * 2.399f, v = 3 + 3.5f * hsh(i, 442);
            if (q > 0 && q < 8) {
                spike(px, cx, cy, a, v * q * k, (v * q + 12 * (1 - q / 8)) * k, 2.4f, 1.4f - 0.09f * q, i & 1 ? alt : ramp);
            }
        }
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

/* a spark's broken line, other every two pictures */
static void zig(float x0, float y0, float x1, float y1, float w, int seed, Ramp r) {
    const float l = dist(x1 - x0, y1 - y0), nx = -(y1 - y0) / (l + 0.1f), ny = (x1 - x0) / (l + 0.1f);
    float ax = x0, ay = y0;
    for (int i = 1; i <= 7; i++) {
        const float u = i / 7.0f, o = i == 7 ? 0 : (hsh(seed * 9 + i, 511 + F / 2) - 0.5f) * l * 0.32f, x = x0 + (x1 - x0) * u + nx * o, y = y0 + (y1 - y0) * u + ny * o;
        stroke(ax, ay, x, y, w + 1.1f, w + 1.1f, 0.35f, r);
        stroke(ax, ay, x, y, w, w * 0.85f, 1.7f, r);
        if (hsh(seed * 9 + i, 512 + F / 2) > 0.62f) {
            const float a = atan2f(ny, nx) + hsh(seed + i, F / 2) * 3, m = l * 0.2f;
            stroke(x, y, x + cosf(a) * m, y + sinf(a) * m, w * 0.6f, 0.3f, 1.1f, r);
        }
        ax = x, ay = y;
    }
}

/* paralysis (20): sparks that catch hold of it and run over it from the ground up */
static void fx_jolts(void) {
    const int n = (bad ? 3 : 5 + 2 * J) + (good ? 3 : 0);
    const float g = smo(t / 3) * smo((end - t) / 5), R = (40 + 6 * J) * k;
    int i;
    for (i = 0; i < 2; i++) { /* two rings of them that close round it */
        const float y = base - 16 - (base - cy) * (i + 0.2f) * 0.9f, r = R * (1.25f - 0.4f * smo(t / 14));
        for (int m = 0; m < 7; m++) {
            const float a = m * 0.8976f + t * 0.12f * (i ? -1 : 1), b = a + 0.9f;
            if (hsh(m + i * 9, 520 + F / 3) < g * 0.85f) {
                zig(cx + cosf(a) * r, y + sinf(a) * r * 0.3f, cx + cosf(b) * r, y + sinf(b) * r * 0.3f, 0.7f, m + i * 20, i ? alt : ramp);
            }
        }
    }
    for (i = 0; i < n; i++) {
        const float a = hsh(i, 521 + F / 4) * 6.28f, d = R * (0.2f + 0.3f * hsh(i, 522 + F / 4)), b = a + 1.8f + 2 * hsh(i, 523 + F / 4), e = R * (0.8f + 0.5f * hsh(i, 524));
        if (hsh(i, 525 + F / 2) < g) {
            zig(cx + cosf(a) * d, cy + sinf(a) * d, cx + cosf(b) * e, cy + sinf(b) * e * 0.9f, (0.9f + 0.25f * J) * g, i + 50, i % 3 ? ramp : alt);
        }
    }
    for (i = 0; i < (bad ? 5 : 12 + 6 * J); i++) {
        const float s = hsh(i, 531) * (end - 6), q = t - s, a = hsh(i, 532) * 6.28f, v = (3 + 4 * hsh(i, 533)) * k;
        if (q > 0 && q < 6) {
            stroke(cx + cosf(a) * v * (q + 3), cy + sinf(a) * v * (q + 3), cx + cosf(a) * v * (q + 1.6f), cy + sinf(a) * v * (q + 1.6f), 0.9f, 0.3f, 1.5f - 0.15f * q, i & 1 ? ramp : alt);
        }
    }
    if (t < 5) {
        piece(px, STAR, cx, cy, (46 - 6 * t) * k, 1, t, 1.6f, 0.1f, 0, ramp, 255);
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

static void chain(float x0, float y0, float x1, float y1, float s, Ramp r) {
    const float l = dist(x1 - x0, y1 - y0), c = (x1 - x0) / (l + 0.01f), d = (y1 - y0) / (l + 0.01f);
    int i = 0;
    for (float a = 0; a < l; a += s * 1.55f, i++) {
        const float x = x0 + c * a, y = y0 + d * a, e = SDL_min(s * 1.9f, l - a + s * 0.3f), w = i & 1 ? 0 : s * 0.52f;
        for (int m = -1; m < 2; m += 2) {
            stroke(x - d * w * m, y + c * w * m, x + c * e - d * w * m, y + d * e + c * w * m, s * 0.36f, s * 0.36f, 0, blk);
        }
        for (int m = -1; m < 2; m += 2) {
            stroke(x - d * w * m, y + c * w * m, x + c * e - d * w * m, y + d * e + c * w * m, s * 0.2f, s * 0.2f, i & 1 ? 0.75f : 1.2f, r);
        }
    }
}

/* no switching (23): chains that shoot across it, and a padlock that shuts on them */
static void fx_chains(void) {
    static const float A[6] = {0.62f, 2.52f, 3.76f, 5.66f, 0, 3.1416f};
    const int n = SDL_min(4 + J, 6);
    const float wear = sat((t - end + 7) / 7), q = t - 11;
    int i;
    for (i = 0; i < 5 && !bad; i++) { /* the original's bars, behind */
        const float g = smo((t - i) / 6) * (1 - wear), x = cx + (i - 2) * 32 * k;
        if (g > 0) {
            stroke(x, cy - 74 * k * g, x, cy + 58 * k * g, 0.9f, 0.9f, 0.45f, ramp);
        }
    }
    for (i = 0; i < n; i++) {
        const float u = smo((t - i * 1.4f) / 6), R = (150 + 12 * J) * k, x0 = cx + cosf(A[i]) * R, y0 = cy + sinf(A[i]) * R * 0.75f, pull = q > 0 ? sinf(q * 1.6f) * 5 * expf(-q * 0.35f) : 0;
        if (u > 0.02f) {
            chain(x0, y0, x0 + (cx - x0) * u, y0 + (cy - y0) * u + pull, (4.4f + 0.4f * J) * SDL_min(k, 1.4f), i & 1 ? alt : ramp);
        }
    }
    if (q > -4) {
        const float s = 15 * k * pop(q + 4) * (good ? 1.25f : 1), up = SDL_max(0.0f, 1 - SDL_max(q, 0.0f) / 2) * s * 0.4f;
        static const float BODY[8][2] = {{-0.9f, -0.35f}, {0.9f, -0.35f}, {1, -0.2f}, {1, 0.85f}, {0.85f, 1}, {-0.85f, 1}, {-1, 0.85f}, {-1, -0.2f}};
        ringl(cx, cy - s * 0.45f - up, s * 0.55f, s * 0.7f, s * 0.2f, 0, 0, 0.8f, smoke);
        poly(BODY, 8, cx, cy, s, 0, 1, 1.1f, good ? alt : ramp);
        disc(cx, cy + s * 0.2f, s * 0.2f, s * 0.2f, 0, 0, blk);
        stroke(cx, cy + s * 0.25f, cx, cy + s * 0.62f, s * 0.09f, s * 0.13f, 0, blk);
        flare(cx, cy, 58 * k, q / 9, alt);
    }
    erode(wear * 0.85f);
    critical(cx, cy, ramp, alt);
}

/* no digivolving (24): a doll of it, that needles go through */
static void fx_doll(void) {
    static const float BODY[16][2] = {{-0.3f, -0.2f}, {-0.95f, -0.42f}, {-1.05f, -0.1f}, {-0.42f, 0.16f}, {-0.42f, 0.5f}, {-0.62f, 1.02f}, {-0.2f, 1.1f}, {0, 0.66f},
                                      {0.2f, 1.1f}, {0.62f, 1.02f}, {0.42f, 0.5f}, {0.42f, 0.16f}, {1.05f, -0.1f}, {0.95f, -0.42f}, {0.3f, -0.2f}, {0, -0.26f}};
    const int n = (bad ? 3 : 4 + 2 * J) + (good ? 2 : 0);
    const float s = (25 + 2 * J) * k * pop(t - 1), wear = sat((t - end + 7) / 7), hurt = fmodf(t, 3) < 1.5f && t > 9 && t < 9 + n * 1.8f, x = cx + (hurt ? 2 : 0), rot = sinf(t * 0.4f) * 0.14f;
    int i;
    flare(cx, cy, (76 + 8 * J) * k, t / 13, alt);
    sigil(cx, base + 2, (54 + 8 * J) * k * smo(t / 6), (15 + 2 * J) * k * smo(t / 6), t * 0.12f, 12, 0.15f, alt, alt);
    if (s > 2) {
        poly(BODY, 16, x, cy + s * 0.12f, s, rot, 1, 1, ramp);
        disc(x + sinf(rot) * s * 0.6f, cy - s * 0.56f, s * 0.57f, s * 0.5f, 1, 5, ramp);
        for (i = -1; i < 2; i += 2) { /* eyes of stitches */
            const float ex = x + i * s * 0.22f + sinf(rot) * s * 0.6f, ey = cy - s * 0.6f, z = s * 0.1f;
            stroke(ex - z, ey - z, ex + z, ey + z, s * 0.04f, s * 0.04f, 0, blk);
            stroke(ex + z, ey - z, ex - z, ey + z, s * 0.04f, s * 0.04f, 0, blk);
        }
        stroke(x - s * 0.2f + sinf(rot) * s * 0.6f, cy - s * 0.32f, x + s * 0.2f + sinf(rot) * s * 0.6f, cy - s * 0.34f, s * 0.035f, s * 0.035f, 0, blk);
        stroke(x, cy - s * 0.05f, x, cy + s * 0.55f, s * 0.03f, s * 0.03f, 0, blk);
    }
    for (i = 0; i < n; i++) {
        const float q = t - 8 - i * 1.8f, a = i * 2.399f + 0.6f, d = SDL_max(s * 0.25f, 150 - q * 40), c = cosf(a), e = sinf(a) * 0.9f, l = 26 * k, X = x + c * d * 0.5f, Y = cy + e * d * 0.6f;
        if (q > 0) {
            stroke(X, Y, X + c * l, Y + e * l, 0.4f, 1.3f, 1.4f, smoke);
            disc(X + c * l, Y + e * l, 2.6f * k, 2.6f * k, 2, 6, alt);
        }
    }
    erode(wear * 0.85f);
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

/* stealing (31): a hand that opens over it, shuts, and takes what shone */
static void fx_hand(void) {
    const float shut = smo((t - 14) / 3), out = sat((t - 20) / 9), s = (23 + 2 * J) * k * pop(t) * (1 - 0.55f * out), x = cx + side * 60 * out * out, y = cy - 2 + 5 * sinf(t * 0.7f) * (1 - shut) - 34 * out;
    int i, m;
    flare(cx, cy, (74 + 8 * J) * k, t / 12, alt);
    flare(cx, cy, 48 * k, (t - 15) / 8, alt);
    for (i = 0; i < (bad ? 6 : 12 + 6 * J) + (good ? 8 : 0); i++) { /* what it takes */
        const float a = i * 2.399f, d = (30 + 40 * hsh(i, 561)) * k * (1 - shut);
        star(x + cosf(a) * d, y + sinf(a) * d * 0.8f, (2.5f + 3.5f * hsh(i, 562)) * smo(t / 5) * (1 - out) * (0.6f + 0.4f * sinf(t + i)), 1.4f, alt);
    }
    if (s > 2) {
        static const float CUFF[4][2] = {{-0.42f, 0.55f}, {0.42f, 0.55f}, {0.52f, 1.05f}, {-0.52f, 1.05f}};
        for (m = 0; m < 2; m++) { /* its edge, then it */
            const Ramp r = m ? ramp : blk;
            const float e = m ? 0 : 1.1f, h = m ? 1.15f : 0.05f;
            for (i = 0; i < 5; i++) {
                const float a = i == 4 ? -2.75f : -2.15f + i * 0.4f, b = i == 4 ? 0.42f : 0.5f, l = s * (i == 4 ? 0.95f : i == 0 || i == 3 ? 1.08f : 1.24f) * (1 - 0.5f * shut), w = s * 0.145f,
                            kx = x + cosf(a) * s * b, ky = y + sinf(a) * s * b, bend = shut * 1.5f * (i == 4 ? 1.6f : 0.35f);
                stroke(kx, ky, x + cosf(a + bend) * l, y + sinf(a + bend) * l, w + e, w * 0.85f + e, h, r);
            }
            piece(px, PUFF + 1, x, y, 0.4f, 1, 0, 1, 0, 0, r, 255);
            stroke(x, y - s * 0.12f, x, y + s * 0.2f, s * 0.46f + e, s * 0.42f + e, h * 0.95f, r);
        }
        poly(CUFF, 4, x, y, s, 0, 1, 1, alt);
        for (i = 0; i < 4 && shut > 0.5f; i++) {
            const float a = -2.15f + i * 0.4f;
            stroke(x + cosf(a) * s * 0.62f, y + sinf(a) * s * 0.62f, x + cosf(a) * s * 0.3f, y + sinf(a) * s * 0.3f, 0.7f, 0.7f, 0.05f, blk);
        }
    }
    erode(sat((t - end + 5) / 5) * 0.8f);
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

/* healing (33), a state cured (34), both (35): a magic circle in front of it, light rising; (47) the field's: one on the ground */
static void fx_circle(void) {
    const float out = sat((t - end + 7) / 7), turn = t * 0.09f;
    int i;
    motes(18 + 12 * J, 86 + 22 * J, 150, 2.8f + 0.2f * J, ramp, alt);
    if (look == 0) {
        const float R = (50 + 5 * J) * k * pop(t - 2), flat = 1 - 0.85f * smo(out * 1.3f);
        flare(cx, cy, 96 * k, t / 13, alt);
        flare(cx, cy, 80 * k, (t - 13) / 12, ramp);
        if (R > 4 && out < 1) {
            sigil(cx, cy, R * (1 + 0.4f * out), R * flat, turn, 14 + 2 * J, 0.05f + 0.6f * out * out, ramp, alt);
        }
        for (i = 0; i < 3 + J && !out; i++) { /* small ones that go round it */
            const float a = -turn * 2 + i * 6.2832f / (3 + J), r = R * 1.18f;
            star(cx + cosf(a) * r, cy + sinf(a) * r, 7 * k * smo((t - 6) / 4), 1.5f, alt);
        }
    } else {
        for (i = 0; i < 3 + J; i++) { /* rings that climb from the ground */
            const float u = (t - i * (end - 18) / (2 + J)) / 17, R = (66 + 9 * J) * k * (0.75f + 0.25f * smo(u * 2));
            if (u > 0 && u < 1) {
                ringl(cx, base - u * (base - cy + 62), R, R * 0.3f, 2.4f * (1 - u) + 0.5f, 0.75f * u * u, turn + i, 1.35f - 0.5f * u, i & 1 ? alt : ramp);
            }
        }
        sigil(cx, base + 2, (78 + 9 * J) * k * smo(t / 6), (23 + 3 * J) * k * smo(t / 6), turn, 16, 0.05f + 0.7f * out, ramp, alt);
    }
    for (i = 0; i < 6 + 4 * J; i++) { /* threads of light straight up */
        const float st = hsh(i, 601) * (end - 10), q = (t - st) / 9, x = cx + (hsh(i, 602) * 2 - 1) * (66 + 16 * J), y = base - q * 120, l = (16 + 22 * hsh(i, 603)) * (1 - q);
        if (q > 0 && q < 1) {
            stroke(x, y, x, y - l, 0.4f, 1.1f, 1.2f, i & 1 ? ramp : alt);
        }
    }
}

/* attack (36, 37), defense (38, 39) and speed (40, 41), up and down: what it is, in the middle, and arrows all round that say which way */
static void fx_boost(void) {
    static const float ARROW[7][2] = {{0, -1}, {0.85f, -0.05f}, {0.36f, -0.05f}, {0.36f, 1}, {-0.36f, 1}, {-0.36f, -0.05f}, {-0.85f, -0.05f}},
                       SHIELD[9][2] = {{0, -1}, {0.45f, -0.8f}, {0.92f, -0.78f}, {0.9f, 0.1f}, {0.6f, 0.65f}, {0, 1.05f}, {-0.6f, 0.65f}, {-0.9f, 0.1f}, {-0.92f, -0.78f}},
                       BLADE[7][2] = {{0, -1.5f}, {0.22f, -1.2f}, {0.2f, 0.42f}, {0, 0.5f}, {-0.2f, 0.42f}, {-0.22f, -1.2f}, {0, -1.5f}},
                       GUARD[8][2] = {{-0.72f, 0.3f}, {-0.6f, 0.52f}, {-0.14f, 0.56f}, {-0.13f, 1.02f}, {0.13f, 1.02f}, {0.14f, 0.56f}, {0.6f, 0.52f}, {0.72f, 0.3f}};
    const int down = look & 1, n = 12 + 6 * J;
    const float out = smo((end - t) / 6), q = t - 4, s = (27 + 2.5f * J) * k * pop(q) * smo((end - 1 - t) / 4), y = cy + (down ? 1 : -1) * 7 * smo((t - 9) / 14), turn = q < 9 ? cosf(q * 0.7f) : 1;
    const float wide = q < 9 ? SDL_max(fabsf(turn), 0.12f) : 1;
    int i;
    for (i = 0; i < n; i++) {
        const float c = fmodf(t * 0.045f + hsh(i, 611), 1), v = down ? c : 1 - c, x = cx + ((i + 0.5f) / n * 2 - 1) * (126 + 12 * J) + (hsh(i, 612) - 0.5f) * 14, Y = cy - 118 + v * 236, z = (6 + 4.5f * hsh(i, 613)) * SDL_min(k, 1.3f) * smo(t / 4) * out * sinf(c * 3.1416f);
        if (z > 1.5f) {
            stroke(x, Y + (down ? -z : z), x, Y + (down ? -z * 3 : z * 3), z * 0.2f, 0.3f, 0.6f, ramp);
            poly(ARROW, 7, x, Y, z, down ? 3.1416f : 0, 1, 1.1f, ramp);
        }
    }
    flare(cx, cy, 58 * k, t / 9, ramp);
    flare(cx, cy, 84 * k, (t - 4) / 11, alt);
    ringl(cx, y, 47 * k * smo((t - 5) / 5), 47 * k * smo((t - 5) / 5), 2.2f, 1 - out, t * 0.1f, 1.2f, alt);
    if (s > 2) {
        if (look < 2) {
            poly(BLADE, 7, cx, y + s * 0.2f, s, down ? 3.1416f : 0, wide, 1.2f, smoke);
            stroke(cx, y + s * 0.2f + (down ? 1.1f : -1.1f) * s, cx, y + s * 0.2f + (down ? -0.3f : 0.3f) * s, 0.4f, 0.4f, 1.5f, smoke);
            poly(GUARD, 8, cx, y + s * 0.2f, s, down ? 3.1416f : 0, wide, 1.1f, alt);
        } else if (look < 4) {
            poly(SHIELD, 9, cx, y, s, 0, wide, 1, blk);
            poly(SHIELD, 9, cx, y, s * 0.8f, 0, wide, 1.15f, alt);
            star(cx, y - s * 0.05f, s * 0.42f * wide, 1.6f, alt);
            if (down) { /* it cracks */
                for (i = 0; i < 4; i++) {
                    const float g = smo((t - 14) / 5) * s, x0 = cx + (i & 1 ? 0.12f : -0.1f) * g, Y = y + (i * 0.42f - 0.85f) * g;
                    stroke(x0, Y, cx + (i & 1 ? -0.1f : 0.12f) * g, Y + 0.42f * g, 0.9f, 0.9f, 0.05f, blk);
                }
            }
        } else {
            const float a = t * (down ? 0.12f : 0.95f) - 1.57f; /* its hands run, or drag */
            disc(cx, y, s * wide, s, 1, 4, alt);
            disc(cx, y, s * 0.8f * wide, s * 0.8f, 4, 6, smoke);
            for (i = 0; i < 12; i++) {
                const float b = i * 0.5236f;
                stroke(cx + cosf(b) * s * 0.66f * wide, y + sinf(b) * s * 0.66f, cx + cosf(b) * s * 0.74f * wide, y + sinf(b) * s * 0.74f, 0.7f, 0.7f, 0.05f, blk);
            }
            stroke(cx, y, cx + cosf(a) * s * 0.62f * wide, y + sinf(a) * s * 0.62f, 1.1f, 0.6f, 0.05f, blk);
            stroke(cx, y, cx + cosf(a / 12) * s * 0.4f * wide, y + sinf(a / 12) * s * 0.4f, 1.5f, 1, 0.05f, blk);
        }
    }
    erode(sat((t - end + 4) / 4) * 0.7f);
}

/* ---- the flourishes of physical techniques, and what leaves the user ---- */

/* (42) wings that open behind it */
static void fx_wings(void) {
    const int feathers = 9 + J;
    const float open = smo(t / 7), beat = sinf(SDL_max(t - 7, 0.0f) * 0.5f) * 0.16f, wear = sat((t - end + 7) / 7);
    int m, i, d;
    flare(cx, cy, (84 + 8 * J) * k, t / 13, alt);
    for (d = -1; d < 2; d += 2) {
        for (m = 0; m < 2; m++) { /* the long feathers, then the short ones over them */
            for (i = feathers - 1; i >= 0; i--) {
                const float u = (float)i / (feathers - 1), a = -0.95f + beat + u * (1.75f - 0.3f * m), l = (84 - 38 * u) * (m ? 0.55f : 1) * k * (0.35f + 0.65f * open), x0 = cx + d * (13 + 22 * (1 - u) * open) * k, y0 = cy - 2 - 17 * (1 - u) * open * k, x = x0 + d * cosf(a) * l,
                            y = y0 + sinf(a) * l * (0.35f + 0.65f * open);
                stroke(x0, y0, x, y, 4.1f * k, 3.7f * k, 0.2f, smoke);
                stroke(x0, y0, x, y, 3.5f * k, 3.1f * k, 0.95f + 0.3f * m, m && i & 1 ? alt : ramp);
            }
        }
    }
    for (i = 0; i < 6 + 4 * J; i++) { /* some come loose */
        const float q = t - 7 - hsh(i, 621) * 12, x = cx + (hsh(i, 622) * 2 - 1) * 96 * k + sinf(q * 0.4f + i) * 9, y = cy - 40 + hsh(i, 623) * 30 + q * 3.4f, a = sinf(q * 0.4f + i) * 0.9f;
        if (q > 0 && q < 13) {
            stroke(x - cosf(a) * 5, y - sinf(a) * 5, x + cosf(a) * 5, y + sinf(a) * 5, 0.5f, 1.9f, 1.2f, i & 1 ? ramp : alt);
        }
    }
    erode(wear * 0.85f);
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

