/* The elements' effects, each by a function of its own (fxrecipe.c includes this): water's bursts, ice's crystals and frost, wind's whirls and
   blades, thunder's strikes and orbs, the machine's blasts and scrap, the dark's bursts, needles and beams. Lengths are in screen pixels, a
   picture's number is its time, and every chance comes out of hsh, which the run's seed changes. */
typedef const Uint32 *Ramp;

/* the picture being made (paint_element) */
static Uint32 *px;

static float cx, cy, base, k, t, end;   /* its middle, the ground's height, the size, the time and when it is over */
static float side, reach;               /* 1, or -1 mirrored; how much taller what stands on the ground is, for a target that flies */
static int J, F, many, good, bad, crit; /* the stage from 0, the picture's number, the stage's count */
static int look;                        /* which of the kind's (fxstates.h) */
static Ramp ramp, alt, smoke, blk;      /* its colours, the second ones, the smoke's and the burnt ones */
static Uint32 s_chance;

static Uint32 mix(Uint32 s) {
    s *= 2654435761u;
    s ^= s >> 15;
    s *= 2246822519u;
    return s ^ s >> 13;
}

static float hsh(int a, int b) { return (float)(mix((Uint32)a * 7919u + (Uint32)b * 104729u + s_chance) >> 8) / 16777216.0f; }

static float nz(int x, int y) { return (float)s_piece[NOISE][(y & (N - 1)) * N + (x & (N - 1))] * (1 / 255.0f); }

static float dist(float x, float y) { return sqrtf(x * x + y * y); }

static float sat(float v) { return SDL_clamp(v, 0.0f, 1.0f); }

static float smo(float v) {
    v = sat(v);
    return v * v * (3 - 2 * v);
}

/* a line with round ends, WA and WB its half widths; brightest in its middle */
static void stroke(float ax, float ay, float bx, float by, float wa, float wb, float heat, Ramp r) {
    const float w = SDL_max(wa, wb) * Z + 1;
    ax *= Z, ay *= Z, bx *= Z, by *= Z, wa *= Z, wb *= Z;
    const float ex = bx - ax, ey = by - ay, l2 = 1 / (ex * ex + ey * ey + 1e-4f);
    const int y0 = SDL_max(0, (int)(SDL_min(ay, by) - w)), y1 = SDL_min(H, (int)(SDL_max(ay, by) + w) + 1);
    int x, y;
    for (y = y0; y < y1; y++) {
        float lo = SDL_min(ax, bx) - w, hi = SDL_max(ax, bx) + w;
        if (fabsf(ey) > 1) {
            const float u0 = ((float)y - w - ay) / ey, u1 = ((float)y + w - ay) / ey, p = ax + ex * sat(SDL_min(u0, u1)), q = ax + ex * sat(SDL_max(u0, u1));
            lo = SDL_min(p, q) - w, hi = SDL_max(p, q) + w;
        }
        for (x = SDL_max(0, (int)lo); x < SDL_min(W, (int)hi + 1); x++) {
            const float dx = (float)x + 0.5f - ax, dy = (float)y + 0.5f - ay, u = sat((dx * ex + dy * ey) * l2), mx = dx - ex * u, my = dy - ey * u,
                        h = SDL_max(wa + (wb - wa) * u, 0.55f), d2 = mx * mx + my * my;
            if (d2 <= h * h) {
                px[y * W + x] = r[SDL_clamp((int)((1 - 0.8f * sqrtf(d2) / (h + 0.3f)) * heat * 7), 0, 6)];
            }
        }
    }
}

/* the same of one colour, W its half width: the threads are thousands of these */
static void line(float ax, float ay, float bx, float by, float w, Uint32 color) {
    float ex, ey, l2;
    int x, y, y0, y1, x0, x1;
    ax *= Z, ay *= Z, bx *= Z, by *= Z, w *= Z;
    ex = bx - ax, ey = by - ay;
    if (w < 0.8f) {
        const int n = (int)SDL_max(fabsf(ex), fabsf(ey)) + 1;
        for (y0 = 0; y0 < n; y0++) {
            x = (int)(ax + ex * (float)y0 / (float)n), y = (int)(ay + ey * (float)y0 / (float)n);
            if (x >= 0 && y >= 0 && x < W && y < H) {
                px[y * W + x] = color;
            }
        }
        return;
    }
    l2 = 1 / (ex * ex + ey * ey + 1e-4f), y0 = SDL_max(0, (int)(SDL_min(ay, by) - w)), y1 = SDL_min(H, (int)(SDL_max(ay, by) + w) + 1),
    x0 = SDL_max(0, (int)(SDL_min(ax, bx) - w)), x1 = SDL_min(W, (int)(SDL_max(ax, bx) + w) + 1);
    const float reach = w + 1, slope = fabsf(ey) > 1 ? 1 / ey : 0;
    w *= w;
    for (y = y0; y < y1; y++) {
        int from = x0, to = x1;
        if (slope != 0) { /* the stretch of it this row is close to */
            const float at = (y + 0.5f - ay) * slope, d = fabsf(reach * slope), a = ax + ex * sat(at - d), b = ax + ex * sat(at + d);
            from = SDL_max(x0, (int)(SDL_min(a, b) - reach)), to = SDL_min(x1, (int)(SDL_max(a, b) + reach) + 1);
        }
        for (x = from; x < to; x++) {
            const float dx = (float)x + 0.5f - ax, dy = (float)y + 0.5f - ay, u = sat((dx * ex + dy * ey) * l2), mx = dx - ex * u, my = dy - ey * u;
            if (mx * mx + my * my <= w) {
                px[y * W + x] = color;
            }
        }
    }
}

/* an ellipse's line, W its half width; GAP: how much of it is missing */
static void ringl(float x0, float y0, float rx, float ry, float w, float gap, float turn, float heat, Ramp r) {
    const float m = w * Z;
    const float X = x0 * Z, Y = y0 * Z, A = rx * Z, B = ry * Z, far = m / SDL_min(A, B), in = far < 1 ? (1 - far) * (1 - far) : 0, out = (1 + far) * (1 + far);
    if (rx < 1 || ry < 0.5f) {
        return;
    }
    for (int y = SDL_max(0, (int)(Y - B - m)); y < SDL_min(H, (int)(Y + B + m) + 1); y++) {
        for (int x = SDL_max(0, (int)(X - A - m)); x < SDL_min(W, (int)(X + A + m) + 1); x++) {
            float dx = (x + 0.5f - X) / A, dy = (y + 0.5f - Y) / B, l = dx * dx + dy * dy;
            if (l < in || l > out || l < 0.04f) {
                continue;
            }
            l = sqrtf(l);
            float g = sqrtf(dx * dx / (A * A) + dy * dy / (B * B)) / l, d = fabsf(l - 1) / g;
            if (d > m) {
                continue;
            }
            if (gap > 0) {
                float a = atan2f(dy, dx) + turn;
                if (nz((int)(a * 20.37f) + 64, 31 + (int)(turn * 9)) < gap) {
                    continue;
                }
            }
            px[y * W + x] = r[SDL_clamp((int)((1 - 0.7f * d / (m + 0.3f)) * heat * 7), 0, 6)];
        }
    }
}

/* a crystal growing out of (x, b): HALF wide, TALL, leaning by TILT, UP of 1 grown, WEAR broken */
static void crystal(float x0, float b, float half, float tall, float tilt, float up, float wear, int seed, Ramp r) {
    const float c = cosf(tilt), s = sinf(tilt), top = tall * up, m = half + 2;
    const int so = (int)(hsh(seed, 1) * 99);
    if (up <= 0.02f || wear >= 1) {
        return;
    }
    const float tx = x0 + s * top, ty = b - c * top, e1 = -0.35f + 0.3f * hsh(seed, 2), e2 = e1 + 0.45f + 0.25f * hsh(seed, 3), cut = 0.62f + 0.16f * hsh(seed, 4),
                side = (hsh(seed, 5) - 0.5f) * 0.9f;
    for (int y = SDL_max(0, (int)((ty - m) * Z)); y < SDL_min(H, (int)((b + half * 0.35f) * Z) + 1); y++) {
        const float dy = b - (y + 0.5f) / Z, lean = c > 0.3f ? (dy * s) / c : 0, wide = c > 0.3f ? half / c + 1 : 1e4f; /* the row's stretch inside it */
        const float lo = SDL_max(SDL_min(x0, tx) - m, x0 + lean - wide), hi = SDL_min(SDL_max(x0, tx) + m, x0 + lean + wide);
        for (int x = SDL_max(0, (int)(lo * Z)); x < SDL_min(W, (int)(hi * Z) + 1); x++) {
            float dx = (x + 0.5f) / Z - x0, v = dx * s + dy * c, u = dx * c - dy * s, q = (v + tall - top) / tall, hw, a, n;
            int i;
            if (q > 1 || v < -half * 0.35f * sqrtf(sat(1 - (u / half) * (u / half)))) {
                continue;
            }
            hw = half * (q < cut ? 0.8f + 0.2f * q / cut : 1);
            if (q > cut) {
                float w = (q - cut) / (1 - cut);
                a = (u - side * half * w) / (hw * (1 - w) + 0.01f);
            } else {
                a = u / hw;
            }
            if (fabsf(a) > 1) {
                continue;
            }
            n = nz((int)(a * 13) + so, (int)(q * tall * 1.1f) + so);
            if (wear > 0 && nz((int)(u * 2.2f) + so * 3, (int)(v * 2.2f) + so) < wear * 1.15f) {
                continue;
            }
            i = a < e1 ? 3 : a < e2 ? 5 : 1;
            i += n > 0.66f ? 1 : n < 0.3f ? -1 : 0;
            if (q > cut) {
                i += a < e2 ? 1 : 0;
            }
            if (fabsf(a - e1) < 0.09f || fabsf(a - e2) < 0.06f) {
                i = 6;
            }
            if (v < half * 0.5f) {
                i = SDL_max(i - 1, 1);
            }
            if (hw * (1 - fabsf(a)) * Z * (q > cut ? 1 - (q - cut) / (1 - cut) : 1) < 1.3f) {
                i = a < 0 ? 2 : 0;
            }
            px[y * W + x] = r[SDL_clamp(i, 0, 6)];
        }
    }
}

/* a whirl standing on (x, b): HALF its half width, TALL its height, FUN how much narrower its foot is; streaks that go round it */
static void whirl(float x0, float b, float half, float tall, float tt, float ph, float fun, float wear, Ramp r) {
    static float turn[258];
    const int o = (int)(ph * 97);
    if (turn[256] == 0) {
        for (int i = 0; i < 258; i++) {
            turn[i] = asinf(SDL_min(1.0f, (float)i / 256));
        }
    }
    for (int y = SDL_max(0, (int)((b - tall) * Z)); y < SDL_min(H, (int)(b * Z) + 1); y++) {
        float h = b - (y + 0.5f) / Z, q = h / tall, rag = nz((int)(tt * 7) + o, (int)(h * 4.4f - tt * 5)),
              hw = half * (fun + (1 - fun) * powf(q, 0.8f)) * (0.82f + 0.42f * rag) * (1 - 0.35f * wear),
              mid = x0 + (sinf(h * 0.045f - tt * 0.5f + ph * 6) * 0.28f + sinf(h * 0.11f - tt * 0.7f) * 0.1f) * half * (0.3f + q);
        float gone = wear * 1.2f + SDL_max(0.0f, q - 0.82f) * 3.2f;
        for (int x = SDL_max(0, (int)((mid - hw) * Z)) & ~1; x < SDL_min(W, (int)((mid + hw) * Z) + 1); x += 2) { /* two at a time: its streaks lie flat */
            float u = ((x + 1.0f) / Z - mid) / hw, a, n1, n2, v;
            if (fabsf(u) >= 1) {
                continue;
            }
            const float cs = sqrtf(1 - u * u);
            a = turn[(int)(fabsf(u) * 256)];
            a = u < 0 ? -a : a;
            float hh = h + u * u * -hw * 0.12f + hw * 0.14f * cs; /* seen from a little above: the streaks sag */
            n1 = 0.62f * nz((int)(a * 9 + tt * 11) + o, (int)(hh * 4.6f + tt * 2)) + 0.38f * nz((int)(a * 16 + tt * 17), (int)(hh * 8) + o);
            v = n1 * 2.5f - 1.34f - gone * 0.8f + 0.3f * u * u;
            if (v > 0.06f) {
                px[y * W + x] = px[y * W + x + 1] = r[SDL_clamp((int)(v * 10) + 2, 2, 6)];
            } else {
                n2 = nz((int)(-a * 9 + tt * -11) + o + 50, (int)((hh - hw * 0.28f * cs) * 4.6f + tt * 2));
                v = n2 * 2.2f - 1.36f - gone;
                if (v > 0) {
                    px[y * W + x] = px[y * W + x + 1] = r[v > 0.3f ? 1 : 0];
                }
            }
        }
    }
}

/* a blade of air: a bow RAD to each side of its way ANG and THIN in its middle, and the torn air it drags, TAIL long */
static void blade(float x0, float y0, float rad, float thin, float ang, float tail, float wear, Ramp r) {
    const float c = cosf(ang), s = sinf(ang), bow = rad * 0.3f, X0 = -bow - thin - tail;
    const int o = (int)(x0 * 0.2f + rad * 7);
    if (rad < 2) {
        return;
    }
    float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        float u = i & 1 ? X0 : 1, v = i & 2 ? rad : -rad, x = x0 + u * c - v * s, y = y0 + u * s + v * c;
        bx0 = SDL_min(bx0, x), bx1 = SDL_max(bx1, x), by0 = SDL_min(by0, y), by1 = SDL_max(by1, y);
    }
    for (int y = SDL_max(0, (int)(by0 * Z)); y < SDL_min(H, (int)(by1 * Z) + 1); y++) {
        float lo = bx0 - x0, hi = bx1 - x0, yy = (y + 0.5f) / Z - y0, p, q; /* where the row is between its ends and its sides */
        if (fabsf(c) > 0.02f) {
            p = (X0 - yy * s) / c, q = (1 - yy * s) / c, lo = SDL_max(lo, SDL_min(p, q)), hi = SDL_min(hi, SDL_max(p, q));
        }
        if (fabsf(s) > 0.02f) {
            p = (yy * c - rad) / s, q = (yy * c + rad) / s, lo = SDL_max(lo, SDL_min(p, q)), hi = SDL_min(hi, SDL_max(p, q));
        }
        for (int x = SDL_max(0, (int)((x0 + lo) * Z)); x < SDL_min(W, (int)((x0 + hi) * Z) + 1); x++) {
            float dx = (x + 0.5f) / Z - x0, dy = yy, u = dx * c + dy * s, v = (-dx * s + dy * c) / rad, f, d, e, n;
            if (fabsf(v) >= 1) {
                continue;
            }
            e = 1 - v * v;
            f = -bow * v * v;
            d = f - u;
            if (d < 0) {
                continue;
            }
            if (d < thin * e) {
                float q = d / (thin * e + 0.01f);
                if (wear > 0 && nz((int)(v * rad * 2) + o, (int)(u * 2) + o) < wear) {
                    continue;
                }
                px[y * W + x] = r[q < 0.16f ? 4 : q < 0.62f ? 6 : q < 0.82f ? 4 : 2];
                continue;
            }
            n = nz((int)(v * rad * 2.6f) + o, (int)(u * 0.14f) + o);
            d = (d - thin * e) / (tail * e * (0.25f + 0.95f * n) + 0.01f);
            if (d < 1 && n > 0.7f + 0.14f * d + wear * 0.3f) {
                px[y * W + x] = r[SDL_clamp((int)(3.2f * (1 - d)), 0, 3)];
            }
        }
    }
}

/* a column of light from the top of the picture to (x, b), OPEN of 1 wide, with two threads round it */
static void beam(float x0, float b, float half, float tt, float ph, float open, float wear, Ramp r) {
    const float hf = half * open;
    const int o = (int)(ph * 90);
    if (hf < 0.6f) {
        return;
    }
    for (int y = 0; y < SDL_min(H, (int)((b + hf * 0.35f) * Z) + 1); y++) {
        float h = b - (y + 0.5f) / Z, hw = hf * (0.9f + 0.25f * nz(o, (int)(h * 2.5f + tt * 16)) + 0.35f * expf(-SDL_max(h, 0.0f) / hf * 2)), at[2], fr[2];
        int i;
        for (i = 0; i < 2; i++) {
            float a = h * (0.085f + 0.01f * i) * 14 / half + tt * 0.75f + i * 3.14f + ph * 6;
            at[i] = x0 + sinf(a) * hf * 1.15f;
            fr[i] = cosf(a);
        }
        for (i = 0; i < 2; i++) {
            if (fr[i] < 0 && h > 0) {
                for (int x = (int)((at[i] - hf * 0.09f) * Z); x <= (int)((at[i] + hf * 0.09f) * Z); x++) {
                    if (x >= 0 && x < W && wear < 0.5f) {
                        px[y * W + x] = r[2];
                    }
                }
            }
        }
        for (int x = SDL_max(0, (int)((x0 - hw) * Z)); x < SDL_min(W, (int)((x0 + hw) * Z) + 1); x++) {
            float u = ((x + 0.5f) / Z - x0) / hw, n = nz((int)(u * 18) + o, (int)(h * 0.9f + tt * 9)),
                  v = 1.28f * (1 - fabsf(u) * fabsf(u)) + (n - 0.5f) * 0.95f - 0.08f - wear * 1.4f;
            if (h < 0 && u * u + (h / (hf * 0.35f)) * (h / (hf * 0.35f)) > 1) {
                continue;
            }
            if (v > 0.05f) {
                px[y * W + x] = fabsf(u) < 0.5f + 0.3f * (n - 0.5f) && n < 0.52f ? (n < 0.4f ? blk[1] : blk[4])
                                                                                 : r[SDL_clamp((int)(v * 3.5f + (n - 0.5f) * 3.4f), 0, 5)]; /* black at its heart */
            }
        }
        for (i = 0; i < 2; i++) {
            if (fr[i] >= 0 && h > 0 && nz((int)(tt * 5) + i * 40, (int)(h * 1.5f)) > wear * 1.2f) {
                float w = hf * (0.06f + 0.1f * fr[i]);
                for (int x = (int)((at[i] - w) * Z); x <= (int)((at[i] + w) * Z); x++) {
                    if (x >= 0 && x < W) {
                        px[y * W + x] = r[fr[i] > 0.35f ? 6 : 4];
                    }
                }
            }
        }
    }
}

static void jet(float x0, float b, float half, float tall, float tt, float ph, float wear, Ramp r) { /* a geyser */
    int o = (int)(ph * 97);
    if (tall < 3) {
        return;
    }
    for (int y = SDL_max(0, (int)((b - tall) * Z)); y < SDL_min(H, (int)(b * Z) + 1); y++) {
        float h = b - (y + 0.5f) / Z, q = h / tall,
              hw = half * (0.62f + 0.5f * expf(-h / half * 1.3f) + 0.95f * powf(q, 3)) * (0.85f + 0.3f * nz(o, (int)(h * 2 + tt * -9)));
        for (int x = SDL_max(0, (int)((x0 - hw) * Z)); x < SDL_min(W, (int)((x0 + hw) * Z) + 1); x++) {
            float u = ((x + 0.5f) / Z - x0) / hw,
                  n = 0.65f * nz((int)(u * half * 1.8f) + o, (int)(h * 0.55f - tt * 9)) + 0.35f * nz((int)(u * half * 4) + o, (int)(h * 1.4f - tt * 17)),
                  v = 1.0f * (1 - u * u * u * u) + (n - 0.5f) * 1.9f - 0.22f - SDL_max(0.0f, q - 0.6f) * 2.1f - wear * 1.2f;
            if (v > 0.12f) {
                px[y * W + x] = r[SDL_clamp((int)(v * 5.6f + (fabsf(u) > 0.75f ? 1.2f : 0)), 0, 6)];
            }
        }
    }
}

static void drop(float x, float y, float vx, float vy, float s, Ramp r) {
    float l = dist(vx, vy) + 0.01f;
    stroke(x, y, x - vx / l * s * 2.2f, y - vy / l * s * 2.2f, s, 0.25f, 1.2f, r);
}

/* a snow crystal of six arms */
static void flake(float x, float y, float s, float rot, float heat, Ramp r) {
    for (int i = 0; i < 6; i++) {
        float a = rot + i * 1.0472f, c = cosf(a), d = sinf(a);
        stroke(x, y, x + c * s, y + d * s, s * 0.07f, s * 0.05f, heat, r);
        for (int m = -1; m < 2; m += 2) {
            for (int j = 0; j < 2; j++) {
                float p = s * (0.45f + 0.3f * j), l = s * (0.32f - 0.12f * j), e = a + m * 0.9f;
                stroke(x + c * p, y + d * p, x + c * p + cosf(e) * l, y + d * p + sinf(e) * l, s * 0.05f, s * 0.04f, heat, r);
            }
        }
    }
}

static void gear(float x0, float y0, float s, float rot, float sq, int kind, Ramp r) { /* scrap: 0 a gear, 1 a nut, 2 a bolt, 3 a plate */
    float c = cosf(rot), d = sinf(rot);
    float R = s * 1.25f;
    for (int y = SDL_max(0, (int)((y0 - R) * Z)); y < SDL_min(H, (int)((y0 + R) * Z) + 1); y++) {
        for (int x = SDL_max(0, (int)((x0 - R) * Z)); x < SDL_min(W, (int)((x0 + R) * Z) + 1); x++) {
            float dx = (x + 0.5f) / Z - x0, dy = (y + 0.5f) / Z - y0, u = (dx * c + dy * d) / s, v = (-dx * d + dy * c) / (s * sq), l = u * u + v * v, a,
                  lit = (-dx - dy * 1.3f) / s * 0.32f;
            int in = 0;
            float e = 0;
            if (l > 1.01f || (kind == 0 && l < 0.09f) || (kind == 1 && l < 0.144f)) {
                continue;
            }
            l = sqrtf(l), a = kind < 2 ? atan2f(v, u) : 0;
            if (kind == 0) {
                float o = cosf(a * 8) > 0 ? 1.0f : 0.76f;
                in = l < o && l > 0.3f;
                e = l > o - 0.13f ? 0.2f : l < 0.42f ? -0.3f : l < 0.6f ? -0.12f : 0.05f;
            } else if (kind == 1) {
                float h = l * cosf(fmodf(a + 6.2832f, 1.0472f) - 0.5236f);
                in = h < 0.8f && l > 0.38f;
                e = h > 0.66f ? 0.22f : -0.02f;
            } else if (kind == 2) {
                in = u < -0.5f ? (u > -0.95f && fabsf(v) < 0.5f) : (u < 0.95f && fabsf(v) < 0.22f);
                e = u < -0.5f ? 0.15f : (((int)((u + 1) * 9)) & 1 ? -0.2f : 0.12f);
            } else {
                in = fabsf(u) < 0.85f && fabsf(v) < 0.6f - 0.2f * u && nz((int)(u * 20) + (int)(s * 31), (int)(v * 20)) > 0.2f * fabsf(u);
                e = dist(fabsf(u) - 0.6f, fabsf(v) - 0.35f) < 0.12f ? -0.3f : 0;
            }
            if (in) {
                px[y * W + x] = r[SDL_clamp((int)((0.5f + lit + e) * 7), 0, 6)];
            }
        }
    }
}

static void critical(float x, float y, Ramp a, Ramp b) {
    int i;
    if (!crit) {
        return;
    }
    for (i = 0; i < 8 + (int)(5 * k); i++) {
        float g = i * 2.399f + 0.4f, v = (3.4f + 2.8f * hsh(i, 51)) * (0.6f + 0.4f * k), q = (float)F - 7;
        if (q > 1 && q < 19) {
            piece(px, SHARD, x + cosf(g) * v * q, y + sinf(g) * v * q * 0.8f + 0.1f * q * q, (3.8f + 3.2f * hsh(i, 52)) * k * (1 - q / 26), 1.8f, g + q * 0.5f,
                  1.4f - 0.04f * q, 0.05f, 0, i & 1 ? a : b, 255);
        }
    }
}

static void puffs(int n, float x0, float y0, float sx, float up, float s0, float t0, float last, Ramp r, int alpha) {
    for (int i = 0; i < n; i++) {
        float st = t0 + hsh(i, 61) * last * 0.35f, u = (t - st) / (last * 0.65f);
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, x0 + (hsh(i, 62) * 2 - 1) * sx * (0.5f + 0.6f * u), y0 - up * u * (0.5f + hsh(i, 63)),
                  s0 * (0.65f + 0.6f * u) * (0.7f + 0.6f * hsh(i, 64)), 1, i * 1.9f + u, 0.85f - 0.25f * u, 0.2f + 0.65f * u, 0.4f * u, r, alpha);
        }
    }
}

static const float NEAR_AT[4][2] = {{-38, -30}, {39, -15}, {-18, 30}, {30, 34}},
                   WIDE_AT[8][2] = {{-24, 3}, {-104, -60}, {72, 52}, {-94, 50}, {88, -62}, {6, -74}, {118, 8}, {-4, 60}};

/* Water bursting at (x0, y0), S its reach, at U of 1: foam that opens, and streams thrown out of it in arcs, white inside, that thin and break into drops */
static void splash(float x0, float y0, float s, float u, int seed, Ramp r) {
    const float q = u * 16, g = 1 - (1 - u) * (1 - u) * (1 - u), fall = s * 0.0105f, w = s * 0.088f * (1 - 0.6f * u) + 0.4f;
    const int n = bad ? 9 : 18;
    int i, m, pass;
    if (u <= 0 || u >= 1) {
        return;
    }
    for (pass = 0; pass < 3; pass++) {
        for (i = 0; i < n; i++) {
            const float a = (i + 0.8f * hsh(seed, i + 30)) * 6.2832f / n, v = s * (0.07f + 0.1f * hsh(seed, i + 50)), vx = cosf(a) * v,
                        vy = sinf(a) * v * 0.85f - s * 0.045f;
            const float tail = SDL_min(q, 5.5f - 2 * u), W1 = w * (0.6f + 0.8f * hsh(seed, i + 70));
            float ox = 0, oy = 0;
            for (m = 0; m <= 6; m++) { /* from its tail to its head */
                const float z = q - tail + tail * m / 6, d = 7 * (1 - expf(-z / 7)), X = x0 + vx * (d + 1), Y = y0 + vy * (d + 1) + fall * z * z * 0.5f,
                            wide = W1 * (0.25f + 0.75f * m / 6);
                if (m > 0 && !(u > 0.6f && hsh(seed + i, m + 90) < (u - 0.6f) * 2.2f)) {
                    line(ox, oy, X, Y, pass == 0 ? wide + 0.8f : pass == 1 ? wide : wide * 0.42f, r[pass == 0 ? 0 : pass == 1 ? 2 + (m > 3) : 5 + (m > 4)]);
                }
                ox = X, oy = Y;
            }
        }
        if (pass == 1 && u < 0.85f) { /* the foam, over their roots and under their light */
            for (m = 0; m < 6; m++) {
                const float a = m * 1.257f + seed, d = m == 5 ? 0 : s * 0.44f * g;
                piece(px, PUFF + (m + seed) % 4, x0 + cosf(a) * d, y0 + sinf(a) * d * 0.85f + fall * q * q * 0.3f, s * (m == 5 ? 0.6f : 0.5f) * (0.35f + 0.75f * g), 1,
                      a + u, bad ? 1.1f : 1.75f - 1.25f * u, 0.14f + 0.6f * u, 1.5f * SDL_max(0.0f, u - 0.22f), r, 255);
            }
        }
    }
    for (i = 0; i < (bad ? 6 : 16); i++) { /* spray */
        const float a = i * 2.399f + seed, v = s * (0.1f + 0.1f * hsh(seed + i, 83)), z = q - 1, d = 8 * (1 - expf(-z / 8));
        if (z > 0) {
            drop(x0 + cosf(a) * v * d, y0 + sinf(a) * v * d * 0.85f - s * 0.05f * d + fall * z * z * 0.5f, cosf(a) * v, sinf(a) * v * 0.85f - s * 0.05f + fall * z,
                 (0.8f + 1.1f * hsh(seed + i, 84)) * (1 - u * 0.7f), r);
        }
    }
}

/* water (8): it bursts on the target, over the original's rain; a geyser with the advantage */
static void fx_splash(void) {
    const int n = bad ? SDL_max(1, many - 1) : many, drops = bad ? 8 : 14 + 9 * J;
    const float life = bad ? 13 : 17, in = smo(t / 4) * smo((end - t) / 6);
    int i;
    for (i = 0; i < 3 + J * 2; i++) { /* pools */
        const float x = cx + (hsh(i, 5) * 2 - 1) * (50 + 30 * J), s = hsh(i, 6) * 16 - 4, q = sat((t - 5) / 8) * smo((end - t) / 5);
        ringl(x, base + s, (8 + 9 * hsh(i, 7) + fmodf(t * 1.3f + i * 3, 11)) * q * k, (2 + fmodf(t * 0.35f + i, 3)) * q * k, 0.7f, 0.35f, i, 0.8f, ramp);
    }
    for (i = 0; i < drops; i++) {
        const float per = 6 + 2 * hsh(i, 11), ph = hsh(i, 12) * per, c = fmodf(t + ph, per) / per, run = floorf((t + ph) / per), len = 22 + 20 * hsh(i, 15);
        const float gx = cx + (hsh(i + (int)run * 131, 13) * 2 - 1) * (70 + 35 * J), gy = base - 8 + 26 * hsh(i + (int)run * 77, 14),
                    y = -10 + (gy + 10 + len) * c * 1.18f, x = gx + (gy - y) * 0.12f;
        if (hsh(i, 16) > in) {
            continue;
        }
        if (y < gy) {
            stroke(x, y, x + len * 0.12f, y - len, bad ? 0.5f : 0.9f, 0.25f, bad ? 0.6f : 0.9f, ramp);
        } else {
            ringl(gx, gy, 9 * (y - gy) / len + 1.2f, 2.6f * (y - gy) / len + 0.6f, 0.5f, 0.2f, i, 0.9f, ramp);
        }
    }
    if (good) {
        const float g = smo((t - 5) / 5) * smo((end - t) / 7), tall = (84 + 28 * J) * g * reach;
        jet(cx, base + 3, (13 + 4 * J) * (0.6f + 0.4f * g), tall, t, 0.3f, SDL_max(0.0f, (t - end + 9) / 9) * 0.6f, ramp);
        for (i = 0; i < 10 + 6 * J; i++) {
            const float s = 8 + hsh(i, 71) * 14, q = t - s, vx = (hsh(i, 72) * 2 - 1) * 3.4f, vy = -1.8f - 2.2f * hsh(i, 73);
            if (q > 0 && q < 13) {
                drop(cx + vx * q, base - tall * 0.86f + vy * q + 0.24f * q * q, vx, vy + 0.48f * q, 1.1f + 0.8f * hsh(i, 74), ramp);
            }
        }
    }
    for (i = n - 1; i >= 0; i--) {
        const float *p = J < 2 ? NEAR_AT[i] : WIDE_AT[i], sc = (J < 2 ? 0.95f : J < 3 ? 0.7f : 0.92f) * (bad ? 0.8f : 1);
        splash(cx + (p[0] + hsh(i, 981) * 12 - 6) * sc * side, cy + p[1] * sc * 0.92f, (52 - 2.5f * J) * k * (i ? 0.9f : 1.08f),
               (t - i * (end - life) / SDL_max(1, n - 1)) / life, i + 1, ramp);
    }
    critical(cx, cy, ramp, alt);
}

/* ice (10): crystals that shoot up one after another, stand, and shatter */
static void cluster(float x, float b, float s, float u0, float wear, int seed, Ramp r) {
    static const float P[5][3] = {{-0.95f, 0.5f, -0.34f}, {0.95f, 0.46f, 0.36f}, {-0.5f, 0.72f, -0.16f}, {0.48f, 0.66f, 0.18f}, {0, 1, 0.02f}};
    for (int i = 0; i < 5; i++) {
        float up = sat((u0 - (4 - i) * 0.12f) * 2.2f);
        up = up < 1 ? 1 - (1 - up) * (1 - up) : 1;
        crystal(x + P[i][0] * s * 8,
                b + (i < 2   ? 2.5f
                     : i < 4 ? 1.2f
                             : 0) *
                        s,
                (4.6f + 2.6f * P[i][1]) * s, 72 * P[i][1] * s * reach * (0.86f + 0.28f * hsh(seed, i)), P[i][2] + (hsh(seed, i + 9) - 0.5f) * 0.1f, up, wear,
                seed * 9 + i, r);
    }
}

static void shatter(float x, float b, float s, float q, int seed, int n, Ramp r) {
    if (q <= 0 || q >= 13) {
        return;
    }
    for (int i = 0; i < n; i++) {
        float a = -2.8f + 2.5f * hsh(seed + i, 21), v = (1.8f + 3 * hsh(seed + i, 22)) * (0.6f + 0.4f * s), h = hsh(seed + i, 23) * 58 * s * reach;
        piece(px, SHARD, x + (hsh(seed + i, 24) * 2 - 1) * 9 * s + cosf(a) * v * q, SDL_min(b + 5, b - h + sinf(a) * v * q * 0.7f + 0.33f * q * q),
              (2.4f + 3.4f * hsh(seed + i, 25)) * s * (1 - q / 17), 1.9f, a + q * 0.5f * (i & 1 ? 1 : -1), 1.25f - 0.03f * q, 0.05f, 0, r, 255);
    }
}

static void fx_spires(void) {
    static const float AT[7][2] = {{0, 4}, {-52, -2}, {50, -3}, {-98, 3}, {96, 5}, {-28, -9}, {140, -4}};
    int n = bad ? SDL_max(1, many - 2) : many, i, o;
    float brk = end - 9;
    for (o = 0; o < 2; o++) {
        for (i = 0; i < n; i++) {
            if ((AT[i][1] < 0) != (o == 0)) {
                continue;
            }
            float st = i * (bad ? 3 : brk * 0.55f) / SDL_max(n - 1, 1), s = k * (i ? 0.62f + 0.28f * hsh(i, 31) : 1) * 0.92f,
                  x = cx + (AT[i][0] + hsh(i, 981) * 10 - 5) * side * (0.72f + 0.12f * J), b = base + AT[i][1] + 3, u = (t - st) / 7, w = sat((t - brk - i * 0.35f) / 4);
            if (u <= 0) {
                continue;
            }
            if (u < 2.2f) {
                for (int m = 0; m < 3; m++) {
                    piece(px, PUFF + m, x + (m - 1) * 11 * s * (0.6f + u * 0.5f), b - 2 - 3 * u, (6 + 3 * u) * s, 0.7f, m + u, 0.7f, 0.25f + 0.3f * u, 0.3f * u, smoke,
                          112);
                }
            }
            cluster(x, b, s, u, w * 1.05f, i + 3, ramp);
            if (u < 1.4f) {
                for (int m = 0; m < 6; m++) {
                    float a = -2.7f + m * 0.46f, v = 2.6f + 2 * hsh(i * 7 + m, 33), q = u * 7;
                    drop(x + cosf(a) * v * q * s, b + sinf(a) * v * q * s + 0.25f * q * q, cosf(a) * v, sinf(a) * v + 0.5f * q, 1.3f * s, ramp);
                }
            }
            shatter(x, b, s, t - brk - i * 0.35f, i * 40 + 7, 6 + (int)(5 * s), ramp);
        }
    }
    if (good) {
        float s = k * 0.8f, u = (t - 8) / 6, w = sat((t - brk) / 4);
        for (i = 0; i < 7; i++) {
            float a = i * 6.283f / 7 + 0.3f, x = cx + cosf(a) * 44 * k, b = base + 9 + sinf(a) * 11 * k;
            crystal(x, b, 5.5f * s, (34 + 12 * hsh(i, 41)) * s, cosf(a) * -0.62f, sat(u - i * 0.08f), w, i + 70, alt);
            shatter(x, b, s * 0.7f, t - brk, i * 31 + 400, 4, alt);
        }
    }
    for (i = 0; i < (bad ? 2 : 5 + 4 * J); i++) {
        float s = 3 + hsh(i, 42) * (end - 10), q = (t - s) / 5;
        if (q > 0 && q < 1) {
            float z = (4 + 5 * hsh(i, 43)) * k * (1 - fabsf(q * 2 - 1)), x = cx + (hsh(i, 44) * 2 - 1) * (40 + 26 * J), y = base - hsh(i, 45) * 70 * k;
            stroke(x - z, y, x + z, y, 0.35f, 0.35f, 1.5f, ramp);
            stroke(x, y - z * 1.5f, x, y + z * 1.5f, 0.35f, 0.35f, 1.5f, ramp);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* ice (11): a glint that opens into frost: snow crystals, dust that hangs */
static void glint(float x, float y, float s, float u, Ramp r) {
    float g = u < 0.25f ? u * 4 : 1 - (u - 0.25f) / 0.75f;
    if (u <= 0 || u >= 1) {
        return;
    }
    float turn = u > 0.45f ? 1 : 0.42f;
    for (int i = 0; i < 4; i++) {
        spike(px, x, y, i * 1.5708f, 0, s * (i & 1 ? 1.25f - 0.4f * u : 0.5f + 0.75f * u) * (0.35f + 0.65f * g), s * 0.075f * (0.5f + g), 1.5f, r);
    }
    for (int i = 0; i < 4; i++) {
        spike(px, x, y, i * 1.5708f + 0.785f, 0, s * 0.3f * g * turn * 2, s * 0.05f, 1.0f, r);
    }
    piece(px, PUFF + 1, x, y, s * 0.2f * g, 1, u * 3, 2.2f, 0.15f, 0, r, 255);
}

static void fx_frost(void) {
    int n = bad ? SDL_max(1, many - 1) : many, i, m;
    float life = bad ? 9 : 12;
    for (i = 0; i < n; i++) {
        const float *p = J < 2 ? NEAR_AT[i] : WIDE_AT[i];
        float sc = J < 2   ? 0.8f
                   : J < 3 ? 0.62f
                           : 0.8f,
              x = cx + (p[0] + hsh(i, 981) * 12 - 6) * sc * side * (bad ? 0.8f : 1), y = cy + p[1] * sc * (bad ? 0.8f : 1), st = i * (end - life - 5) / SDL_max(1, n - 1),
              u = (t - st) / life, s = k * (i ? 0.86f : 1);
        if (u <= 0) {
            continue;
        }
        for (m = 0; m < 4; m++) {
            float v = (t - st - 3 - m) / 13;
            if (v > 0 && v < 1) {
                piece(px, PUFF + m, x + cosf(m * 1.7f + i) * (7 + 11 * v) * s, y + sinf(m * 1.7f + i) * (5 + 8 * v) * s, (11 + 9 * v) * s, 1, m * 2 + v, 0.85f,
                      0.2f + 0.65f * v, 0.4f * v, smoke, 112);
            }
        }
        if (u > 0.28f && u < 1.35f && !bad) {
            float v = (u - 0.28f) / 1.07f, z = (17 + 15 * smo(v * 2)) * s;
            if (v < 0.75f) {
                flake(x, y, z, 0.26f + i + v * 0.5f, 1.35f - 0.6f * v, good ? alt : ramp);
            } else {
                for (m = 0; m < 12; m++) {
                    float a = m * 0.5236f + i, q = (v - 0.75f) * 26;
                    piece(px, SHARD, x + cosf(a) * (z * 0.75f + q * 2), y + sinf(a) * (z * 0.75f + q * 2) + q * q * 0.05f, 2.6f * s * (1 - (v - 0.75f) * 3), 1.5f, a,
                          1.2f, 0.05f, 0, ramp, 255);
                }
            }
        }
        glint(x, y, 52 * s, u, ramp);
        for (m = 0; m < (bad ? 4 : 10); m++) {
            float a = hsh(i * 20 + m, 35) * 6.28f, v = 1.2f + 2.4f * hsh(i * 20 + m, 36), q = t - st - 2, l = 12 + 8 * hsh(i * 20 + m, 37);
            if (q > 0 && q < l) {
                float d = v * l * 0.4f * (1 - powf(1 - q / l, 2));
                dot(px, (int)((x + cosf(a) * d * s * 1.5f) * Z), (int)((y + sinf(a) * d * s * 1.5f + (bad ? 0.06f * q * q : 0.018f * q * q)) * Z), m % 3 ? 2 : 3,
                    ramp[q < l * 0.6f ? 6 : 3]);
            }
        }
    }
    if (good) {
        float u = (t - 6) / 18;
        if (u > 0 && u < 1) {
            for (i = 0; i < 9; i++) {
                float a = i * 0.698f + 0.2f, g = sat(u * 3.2f) * 1;
                crystal(cx + cosf(a) * (26 + 6 * k), cy + 6 + sinf(a) * (20 + 6 * k), 5 * k, (30 + 16 * hsh(i, 39)) * k, 1.5708f + a, g, sat((u - 0.72f) * 3.8f), i + 20,
                        alt);
            }
        }
        shatter(cx, cy + 20, k * 1.2f, t - 20, 900, 16, alt);
    }
    critical(cx, cy, ramp, alt);
}

/* wind (13): whirls that close on the target and part */
static void gust(int n, float y0, float y1, Ramp r) {
    for (int i = 0; i < n; i++) {
        float per = 9 + 5 * hsh(i, 101), c = fmodf(t + hsh(i, 102) * per, per) / per, y = y0 + (y1 - y0) * hsh(i, 103), x = cx - 190 + 380 * c * 1.15f,
              l = (18 + 40 * hsh(i, 104)) * sinf(c * 3.14f);
        if (t < end - 4 * hsh(i, 105) - 1) {
            stroke(x, y + 3 * sinf(c * 5 + i), x - l, y + 3 * sinf(c * 5 + i - 0.6f), 0.75f, 0.2f, 0.85f, r);
        }
    }
}

static void debris(int n, float x, float half, float tall, Ramp r) {
    for (int i = 0; i < n; i++) {
        float a = t * 0.75f + i * 2.4f, h = fmodf(hsh(i, 111) * tall + t * (1.5f + 2 * hsh(i, 112)), tall), q = h / tall, w = half * (0.5f + 0.8f * q) * 1.15f;
        if (sinf(a) > -0.35f && t < end - 3) {
            piece(px, SHARD, x + cosf(a) * w, base - h + sinf(a) * w * 0.2f, (1.7f + 1.8f * hsh(i, 113)) * k, 1.7f, a * 2 + i, 1.0f, 0.05f, 0, r, 255);
        }
    }
}

static void fx_whirls(void) {
    static const float AT[4][4] = {{0}, {-1, 1}, {-1.3f, 1.3f, 0}, {-2.15f, -0.95f, 0.95f, 2.15f}};
    int n = many, i;
    float in = smo(t / 5), w = smo((t - end + 7) / 7), sw = sinf(t / end * 3.1416f);
    gust(bad ? 3 : 4 + 4 * J, cy - 70, base, alt);
    if (bad) {
        n = SDL_max(1, n - 1);
    }
    for (i = 0; i < n; i++) {
        float d = J == 0 ? 0 : AT[J][i] * (78 - 30 * sw) * 0.8f, half = (20 + 3 * J) * (i == 2 && J == 2 ? 0.8f : 1) * k * 0.82f * (0.35f + 0.65f * in),
              high = bad ? 100 * reach
                     : J ? 290
                         : 150 * reach,
              x = cx + d * side;
        whirl(x, base + (i & 1 ? 5 : 1) + (J == 2 && i == 2 ? 7 : 0), half, high, t * (i & 1 ? 1.0f : 1.12f) + i * 9, 0.17f * i + 0.1f, J == 0 || bad ? 0.28f : 0.42f,
              SDL_max(1 - in, w), ramp);
        for (int m = 0; m < 4; m++) {
            float q = fmodf(t * 0.12f + m * 0.25f, 1);
            if (t < end - 3) {
                ringl(x, base + 3, half * (0.7f + 1.2f * q), half * (0.2f + 0.28f * q), 1.0f, 0.35f + 0.4f * q, t * 0.5f + m, 0.7f - 0.4f * q, ramp);
            }
        }
        debris(bad ? 2 : 3 + 2 * J, x, half, high > 200 ? 170 : high * 0.8f, alt);
    }
    if (good) {
        float g = smo((t - 6) / 6);
        whirl(cx, base + 8, (34 + 6 * J) * g * k * 0.8f, (120 + 20 * J) * reach, t * 1.35f, 0.6f, 0.22f, SDL_max(1 - g, w), alt);
        for (i = 0; i < 6; i++) {
            float a = t * 0.9f + i * 1.047f, h = 18 + i * 17;
            if (g > 0.6f && w < 0.4f) {
                blade(cx + cosf(a) * (34 + h * 0.2f) * k, base - h, 13 + 3 * J, 4, cosf(a) > 0 ? -0.5f : 3.64f, 26, 0.05f, i & 1 ? alt : ramp);
            }
        }
    }
    critical(cx, cy, ramp, alt);
}

/* wind (14): blades of air that cut across, and the cut left where they cross */
static void fx_blades(void) {
    int n = bad ? many / 2 : many + (good ? 2 : 0), i, m;
    gust(bad ? 2 : 3 + 3 * J, cy - 80, cy + 60, ramp);
    for (i = 0; i < n; i++) {
        float st = 1 + i * (end - 12) / SDL_max(1, n - 1), q = t - st,
              a = (i & 1 ? 3.1416f : 0) + (i & 1 ? -1 : 1) * (0.45f + 0.35f * (hsh(i, 121) * 2 - 1)) + (hsh(i, 122) < 0.3f ? -0.9f * (i & 1 ? -1 : 1) : 0),
              sp = (bad ? 13 : 19) + 4 * J * 0.5f, ox = (hsh(i, 123) * 2 - 1) * (24 + 16 * J), oy = (hsh(i, 124) * 2 - 1) * (20 + 9 * J), d = (q - 5) * sp,
              rad = (15 + 5 * hsh(i, 125) + 4 * J) * k * 0.72f;
        Ramp r = good && i % 3 == 0 ? alt : ramp;
        if (q < 0) {
            continue;
        }
        if (q < 14 && fabsf(d) < 185) {
            blade(cx + ox + cosf(a) * d, cy + oy + sinf(a) * d, rad * 1.25f, rad * 0.42f, a, rad * (bad ? 1.5f : 3.4f), (bad ? 0.2f : 0) + SDL_max(0.0f, (d - 95) / 90),
                  r);
        }
        if (q > 4 && q < 11 && !bad) {
            float u = (q - 4) / 7, l = (34 + 14 * J) * k * 0.6f;
            spike(px, cx + ox - cosf(a) * l, cy + oy - sinf(a) * l, a, l * 2 * u * u, l * 2 * smo(u * 3), 2.3f * (1 - u) + 0.5f, 1.4f - 0.7f * u, r); /* the cut */
            for (m = 0; m < 4; m++) {
                float b = a + (hsh(i * 4 + m, 126) - 0.5f) * 1.4f, v = 3 + 3 * hsh(i * 4 + m, 127), w = q - 4;
                drop(cx + ox + cosf(b) * v * w, cy + oy + sinf(b) * v * w, cosf(b), sinf(b), 1.2f * (1 - u), r);
            }
        }
    }
    if (good) {
        for (i = 0; i < 2; i++) {
            float q = t - 17 - i * 3, a = i ? 2.45f : 0.69f, l = (82 + 12 * J) * SDL_min(k, 1.5f) * 0.85f;
            if (q > 0 && q < 9) {
                float u = q / 9;
                spike(px, cx - cosf(a) * l, cy - sinf(a) * l, a, l * 2 * u * u * u, l * 2 * smo(u * 4), (6 + J) * (1 - u) + 0.6f, 1.6f - 0.6f * u, alt);
            }
        }
    }
    critical(cx, cy, ramp, alt);
}

/* current as the game draws it: fine threads that wander, bright where they start and dark where they end */
static float wan(int s, float x) {
    int i = (int)floorf(x);
    return hsh(s, i + 4000) + (hsh(s, i + 4001) - hsh(s, i + 4000)) * smo(x - i) - 0.5f;
}

static void thread(float x, float y, float a, float l, float w, int seed, float hi, float lo, int fork, Ramp r) {
    const int m = SDL_clamp((int)(l / 2.6f), 3, 40);
    float p[41][2], b = a + wan(seed, 9.5f) * 0.5f;
    int i;
    p[0][0] = x, p[0][1] = y;
    for (i = 1; i <= m; i++) {
        float u = (float)i / m, c = b + wan(seed, u * l * 0.085f + t * 0.22f) * 2.3f * (0.25f + u) + wan(seed + 5, u * l * 0.3f) * 1.5f;
        p[i][0] = p[i - 1][0] + cosf(c) * l / m, p[i][1] = p[i - 1][1] + sinf(c) * l / m;
        if (fork && hsh(seed, i + 900) < 0.1f && u > 0.2f && u < 0.75f) {
            thread(p[i][0], p[i][1], c + (hsh(seed, i + 950) < 0.5f ? -0.55f : 0.55f), l * (1 - u) * 0.75f, w * 0.75f, seed + i * 17, hi + (lo - hi) * u, lo, 0, r);
        }
    }
    for (i = m; i > 0; i--) {
        float u = (i - 0.5f) / m;
        int lv = SDL_clamp((int)(hi + (lo - hi) * powf(u, 0.75f) + 0.5f), 0, 6);
        line(p[i - 1][0], p[i - 1][1], p[i][0], p[i][1], w * (1 - 0.6f * u), r[lv]);
    }
}

/* threads that twine from one point to the other, WIDE apart; GONE of 1 broken */
static void rope(float x0, float y0, float x1, float y1, float wide, int n, float w, int seed, float gone, Ramp r) {
    const float len = dist(x1 - x0, y1 - y0), dx = (x1 - x0) / (len + 0.01f), dy = (y1 - y0) / (len + 0.01f);
    const int m = SDL_clamp((int)(len / 2.8f), 3, 110);
    int s, i, pass;
    for (pass = 0; pass < 3; pass++) {
        for (s = 0; s < n; s++) {
            float px0 = 0, py0 = 0;
            int lead = s < (n + 1) / 2;
            if (pass == 2 && !lead) {
                continue;
            }
            for (i = 0; i <= m; i++) {
                float u = (float)i / m, d = u * len, hold = SDL_min(1.0f, SDL_min(d, len - d) / (wide * 2 + 4) + 0.25f),
                      o = (wan(seed + 900, d * 0.02f) * 2.6f + wan(seed + s * 7, d * 0.045f + s) * (lead ? 1.5f : 2.5f) + wan(seed + s * 7 + 3, d * 0.16f) * 0.6f) *
                          wide * hold,
                      X = x0 + dx * d - dy * o, Y = y0 + dy * d + dx * o;
                if (i && hsh(seed + s * 11, i / 5 + 60) >= gone) {
                    float b = wan(seed + s * 5 + 2, d * 0.06f) + 0.5f, k0 = w * (0.5f + 0.8f * b);
                    if (pass == 0) {
                        line(px0, py0, X, Y, k0 * 2.1f + 0.5f, r[lead ? 1 : 0]);
                    } else if (pass == 1) {
                        line(px0, py0, X, Y, k0 * 1.1f, r[lead ? (b > 0.4f ? 4 : 3) : 2]);
                    } else if (b > 0.25f) {
                        line(px0, py0, X, Y, k0 * 0.5f, r[b > 0.5f ? 6 : 5]);
                    }
                }
                if (i && pass == 1 && hsh(seed + s * 13, i + 200) < 0.045f && gone < 0.3f) {
                    thread(X, Y, atan2f(dy, dx) + (hsh(seed, i + s * 40 + 300) < 0.5f ? -1 : 1) * (0.5f + 0.6f * hsh(seed, i + 340)),
                           wide * (1.6f + 2.6f * hsh(seed, i + 380)), w * 0.7f, seed + i * 3 + s, 4, 1, 0, r);
                }
                px0 = X, py0 = Y;
            }
        }
    }
}

static void pour(float x, float b, float wide, float w, float q, float last, int seed, Ramp r) { /* one that comes down from above */
    if (q < 0 || q >= last + 4) {
        return;
    }
    int i, sh = seed * 100 + (int)(q / 3);
    float top = -14, tx = x + (hsh(seed, 141) - 0.5f) * 50, u = SDL_min(1.0f, (q + 0.6f) / 1.8f), gone = q < last ? 0 : (q - last) / 4;
    Ramp c = q < last ? r : blk;
    rope(tx, top, tx + (x - tx) * u, top + (b - top) * u, wide * (1 - 0.3f * gone), q < last ? (w > 1.5f ? 9 : 5) : 3, w * (q < last ? 1.1f - 0.4f * q / last : 0.7f), sh,
         gone, c);
    if (u < 1 || q >= last) {
        return;
    }
    for (i = 0; i < 16; i++) {
        float a = i * 0.3927f + 0.2f * hsh(sh, i);
        thread(x, b, a, wide * (1.2f + 2.4f * hsh(sh, i + 20)) * (fabsf(cosf(a)) * 0.75f + 0.25f), w * 0.8f, sh + i * 3, 6, 1, 1, r);
    }
    piece(px, PUFF + (sh & 3), x, b - 1, wide * (0.95f - 0.35f * q / last), 0.55f, q, 2.6f, 0.15f, 0, r, 255);
}

static void orb(float x, float y, float s, float u, int seed) {
    Ramp r;
    int m, n;
    float g, w;
    if (u <= 0 || u >= 1) {
        return;
    }
    r = bad ? ramp : u < 0.2f ? alt : u < 0.78f ? ramp : blk;
    g = (u < 0.22f ? 0.3f + 0.7f * smo(u / 0.22f) : 1 + 0.06f * sinf(t * 1.7f + seed));
    w = sat((u - 0.78f) / 0.22f);
    n = (int)(26 + s * 0.55f);
    for (m = 0; m < n; m++) {
        float a = (m + 0.7f * hsh(seed, m)) * 6.2832f / n, l = s * (0.5f + 0.5f * hsh(seed, m + 50) + (m % 5 == 0 ? 0.22f : 0)) * g;
        if (hsh(seed, m + 90) < w) {
            continue;
        }
        thread(x + cosf(a) * s * 0.3f * g, y + sinf(a) * s * 0.3f * g, a, l * 0.85f, (m % 3 ? 0.55f : 0.85f) * (0.6f + s * 0.012f), seed * 64 + m, 4.6f, 0.4f, m % 2, r);
    }
    {
        const float R = s * 0.62f * g;
        for (int Y = SDL_max(0, (int)((y - R) * Z)); Y < SDL_min(H, (int)((y + R) * Z) + 1); Y++) {
            for (int X = SDL_max(0, (int)((x - R) * Z)); X < SDL_min(W, (int)((x + R) * Z) + 1); X++) {
                float dx = (X + 0.5f) / Z - x, dy = (Y + 0.5f) / Z - y, d = dist(dx, dy) / (s * g), e, v;
                if (d > 0.62f) {
                    continue;
                }
                e = nz((int)(atan2f(dy, dx) * 20.372f * 3) + seed * 9, (int)(t * 1.3f) + seed * 5);
                v = (0.4f + 0.2f * e * e - d) * 15 + w * -3;
                if (v <= 0 || (w > 0 && nz(X / 2 + seed, Y / 2) < w * 1.1f)) {
                    continue;
                }
                px[Y * W + X] = r[SDL_clamp((int)(v + 1.6f), 2, 6)];
            }
        }
    }
}

static void fx_orbs(void) {
    int n = bad ? SDL_max(1, many - 1) : many, i;
    float life = bad ? 13 : 18, P[8][2], S[8];
    for (i = 0; i < n; i++) {
        const float *p = J < 2 ? NEAR_AT[i] : WIDE_AT[i];
        float sc = (J < 2 ? 0.95f : J < 3 ? 0.7f : 0.9f) * (bad ? 0.8f : 1);
        P[i][0] = cx + (p[0] + hsh(i, 981) * 12 - 6) * sc * side, P[i][1] = cy + p[1] * sc, S[i] = i * (end - life - 1) / SDL_max(1, n - 1);
    }
    if (!bad) {
        for (i = 1; i < n; i++) {
            float q = t - S[i] - 3;
            if (q > 0 && q < 10) {
                rope(P[i - 1][0], P[i - 1][1], P[i][0], P[i][1], 4 + 0.8f * J, 3, 0.5f + 0.08f * J, i * 77 + (int)(t / 3), q > 7 ? (q - 7) / 3 : 0, ramp);
            }
        }
    }
    for (i = 0; i < n; i++) {
        orb(P[i][0], P[i][1], (38 + 4 * (i == 0) - 2 * J) * k, (t - S[i]) / life, i + 2);
    }
    if (good) {
        pour(cx, base + 6, 13 + 2.4f * J, 1.51f + 0.07f * J, t - 12, 13, 57, alt);
    }
    critical(cx, cy, ramp, alt);
}

static void fx_strikes(void) {
    static const float AT[7] = {0, -62, 58, -112, 108, -32, 34};
    int n = bad ? SDL_max(1, many / 2) : many, i;
    float last = bad ? 8 : 12;
    for (i = 0; i < n; i++) {
        pour(cx + (AT[i] + hsh(i, 981) * 14 - 7) * side * (0.7f + 0.12f * J), base + 4 + (i % 3 - 1) * 6, (8 + 1.3f * J) * (bad ? 0.7f : 1) * (i ? 0.85f : 1),
             (1.0f + 0.14f * J) * (bad ? 0.7f : 1), t - i * (end - last - 4) / SDL_max(1, n - 1 + (n == 1)), last, i + 3, ramp);
    }
    if (J == 0 && !bad) {
        pour(cx + 6, base + 4, 8, 1, t - 14, 11, 17, ramp);
    }
    if (good) {
        pour(cx, base + 6, 14 + 2.4f * J, 1.55f + 0.08f * J, t - 10, 15, 31, alt);
    }
    puffs(1 + J, cx, base, 50 + 20 * J, 26, 10 * k, 14, 16, smoke, 112);
    critical(cx, cy, ramp, alt);
}

/* machine (18, 65): a sight locks, flashes white, and it blows; black smoke and scrap */
static void sight(float x, float y, float s, float u, Ramp r) {
    if (u <= 0 || u >= 1) {
        return;
    }
    float g = 1.9f - 0.9f * smo(u * 1.6f), a = (1 - smo(u * 1.6f)) * 1.6f;
    if (u > 0.7f && ((int)t & 1)) {
        return;
    }
    ringl(x, y, s * g, s * g, 0.9f, 0, 0, 1.0f, r);
    ringl(x, y, s * 0.55f, s * 0.55f, 0.5f, 0, 0, 0.8f, r);
    for (int i = 0; i < 4; i++) {
        float c = cosf(a + i * 1.5708f), d = sinf(a + i * 1.5708f);
        stroke(x + c * s * g * 0.72f, y + d * s * g * 0.72f, x + c * s * g * 1.28f, y + d * s * g * 1.28f, 0.8f, 0.8f, 1.3f, r);
    }
    dot(px, (int)(x * Z) - 1, (int)(y * Z) - 1, 3, r[6]);
}

static void blast(float x, float y, float s, float q, int seed) { /* Q: pictures since the flash */
    int i;
    if (q < 0 || q >= 19) {
        return;
    }
    for (i = 0; i < 5; i++) {
        float u = (q - 6 - hsh(seed, i)) / 12, a = i * 1.2566f + seed;
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, x + cosf(a) * s * (0.3f + 0.35f * u), y + sinf(a) * s * (0.22f + 0.3f * u) - s * 0.75f * u, s * (0.44f + 0.3f * u), 1, a + u, 0.8f,
                  0.15f + 0.7f * u, 0.4f * u, smoke, 168);
        }
    }
    if (q < 9) {
        float u = q / 9;
        ringl(x, y + s * 0.1f, s * (0.5f + 1.5f * u), s * (0.14f + 0.42f * u), 1.7f * (1 - u) + 0.5f, 0.1f + 0.5f * u, seed, 1.4f - 0.9f * u, ramp);
    }
    if (q < 2.2f) {
        piece(px, PUFF + 1, x, y, s * (0.75f + 0.15f * q), 0.8f, seed, 4, 0.08f, 0, ramp, 255);
        return;
    }
    {
        float u = (q - 2.2f) / 12;
        if (u < 1) {
            for (i = 0; i < 7; i++) {
                float a = i * 0.8976f + seed * 1.3f, d = i == 6 ? 0 : s * (0.42f + 0.18f * u), h = (1.5f - 1.45f * u) * (0.85f + 0.3f * hsh(seed, i + 9));
                piece(px, PUFF + (i + seed) % 4, x + cosf(a) * d, y + sinf(a) * d * 0.8f - s * 0.12f * u, s * (i == 6 ? 0.62f : 0.46f) * (0.9f + 0.25f * u), 1,
                      a * 2 + u * 0.6f, h, 0.1f + 0.55f * SDL_max(0.0f, u - 0.35f), SDL_max(0.0f, u - 0.4f) * 0.9f, ramp, 255);
            }
        }
    }
}

static void scrap(int n, float x, float y, float s, float t0, float v0, Ramp r, int seed) { /* it flies, falls and bounces */
    for (int i = 0; i < n; i++) {
        float q = t - t0 - hsh(seed + i, 201) * 2, a = -3.5f + 3.86f * hsh(seed + i, 202), v = v0 * (0.55f + 0.6f * hsh(seed + i, 203)), vx = cosf(a) * v,
              vy = sinf(a) * v * 1.15f, X, Y, g = 0.42f, G = base + 12 * hsh(seed + i, 204), fall;
        if (q < 0 || t > end - 2 * hsh(seed + i, 205)) {
            continue;
        }
        X = x + vx * q;
        Y = y + vy * q + g * 0.5f * q * q;
        fall = (-vy + sqrtf(vy * vy + 2 * g * SDL_max(G - y, 1.0f))) / g;
        if (q > fall) {
            float p = q - fall, vb = sqrtf(vy * vy + 2 * g * (G - y)) * 0.42f, T = 2 * vb / g;
            X = x + vx * fall + vx * 0.45f * SDL_min(p, T);
            Y = G - SDL_max(0.0f, vb * p - g * 0.5f * p * p);
            if (p > T) {
                Y = G;
            }
        }
        gear(X, Y, (6 + 6.5f * hsh(seed + i, 206)) * s * (1 - 0.85f * smo((t - end + 6 + 4 * hsh(seed + i, 205)) / 7)), q * 0.35f * (i & 1 ? 1 : -1) * (q < fall + 6) + i,
             0.62f + 0.38f * fabsf(cosf(q * 0.3f + i)), i % 4, r);
    }
}

static void fx_blasts(void) {
    int n = bad ? SDL_max(1, many - 1) : many, i;
    float lock = bad ? 5 : 7;
    for (i = n - 1; i >= 0; i--) {
        const float *p = J < 2 ? NEAR_AT[i] : WIDE_AT[i];
        float sc = (J < 2   ? 0.95f
                    : J < 3 ? 0.7f
                            : 0.92f) *
                   (bad ? 0.8f : 1),
              x = cx + (p[0] + hsh(i, 981) * 12 - 6) * sc * side, y = cy + p[1] * sc * 0.92f, st = i * (end - lock - 16) / SDL_max(1, n - 1),
              s = (44 - 2.6f * J) * k * (i ? 0.88f : 1);
        blast(x, y, bad ? s * 0.85f : s, t - st - lock, i + 1);
        sight(x, y, 14 * k, (t - st) / lock, alt);
    }
    if (good) {
        float s = 34 * k;
        sight(cx, cy, s, (t - 3) / 11, ramp);
        blast(cx, cy, s * 1.5f, t - 14, 9);
    }
    for (i = 0; i < (bad ? 3 : 7 + 6 * J); i++) {
        float s = lock + hsh(i, 191) * (end - lock - 10), q = t - s, a = hsh(i, 192) * 6.28f, v = 3 + 4 * hsh(i, 193);
        if (q > 0 && q < 9) {
            stroke(cx + cosf(a) * v * q * k, cy + sinf(a) * v * q * k * 0.8f + 0.12f * q * q, cx + cosf(a) * v * (q - 1.4f) * k,
                   cy + sinf(a) * v * (q - 1.4f) * k * 0.8f + 0.12f * q * q, 0.9f * (1 - q / 11), 0.2f, 1.3f - 0.08f * q, ramp);
        }
    }
    scrap(bad ? 2 : 2 + 2 * J, cx, cy, 0.75f * SDL_min(k, 1.4f), lock + 2, 5.4f, blk, 30);
    critical(cx, cy, ramp, blk);
}

/* machine (17): a load of scrap that bursts out */
static void fx_scrap(void) {
    int i, n = bad ? many / 2 : many;
    float q;
    if (t < 5) {
        float u = t / 5;
        for (i = 0; i < 6 + 2 * J; i++) {
            float a = i * 2.4f, d = (58 * (1 - u) + 4) * k;
            gear(cx + cosf(a) * d, cy + sinf(a) * d * 0.8f, (6.5f) * k * (0.7f + 0.5f * hsh(i, 211)), a + t * 0.5f, 1, i % 4, blk);
        }
    } /* it gathers */
    q = t - 4.5f;
    if (q > 0 && q < 8) {
        float u = q / 8;
        ringl(cx, cy, (12 + 62 * smo(u)) * k, (10 + 48 * smo(u)) * k, 2.2f * (1 - u) + 0.4f, 0.15f + 0.5f * u, 1, 1.4f - 0.9f * u, ramp);
        if (q < 3.5f) {
            piece(px, PUFF + 1, cx, cy, (17 + 4 * q) * k, 1, q, bad ? 1 : 2.6f, 0.12f + 0.12f * q, 0.18f * q, ramp, 255);
        }
    }
    scrap(n, cx, cy, k * (bad ? 0.8f : 1) * 0.95f, 4.5f, (bad ? 5 : 8.6f) + 0.4f * J, blk, 60);
    if (good) {
        for (i = 0; i < 3; i++) {
            float a = i * 2.094f + t * 0.22f, g = smo((t - 7) / 5) * smo((end - t) / 5), d = 47 * k * 0.85f;
            gear(cx + cosf(a) * d, cy + sinf(a) * d * 0.8f, 20 * k * g + 0.1f, t * 0.28f * (i & 1 ? -1 : 1), 1, 0, alt);
        }
        for (i = 0; i < 14 + 6 * J; i++) {
            float s = 8 + hsh(i, 221) * 16, z = t - s, a = hsh(i, 222) * 6.28f;
            if (z > 0 && z < 7) {
                stroke(cx + cosf(a) * (34 + 6 * z), cy + sinf(a) * (28 + 5 * z) + 0.15f * z * z, cx + cosf(a) * (28 + 5 * z), cy + sinf(a) * (23 + 4 * z) + 0.15f * z * z,
                       0.9f * (1 - z / 8), 0.2f, 1.4f, ramp);
            }
        }
    }
    for (i = 0; i < (bad ? 3 : 8 + 5 * J); i++) {
        float z = t - 5 - hsh(i, 231) * 12, a = hsh(i, 232) * 6.28f, v = 3 + 4 * hsh(i, 233);
        if (z > 0 && z < 8) {
            stroke(cx + cosf(a) * v * z, cy + sinf(a) * v * z * 0.8f + 0.14f * z * z, cx + cosf(a) * v * (z - 1.3f), cy + sinf(a) * v * (z - 1.3f) * 0.8f + 0.14f * z * z,
                   0.8f * (1 - z / 9), 0.2f, 1.3f, ramp);
        }
    }
    puffs(bad ? 3 : 1 + J, cx, base, 40 + 16 * J, 16, 9 * k, 10, 18, smoke, 112);
    critical(cx, cy, ramp, blk);
}

static Uint32 r_hole(float v) { return ramp[SDL_clamp((int)(v * 4.6f), 0, 6)]; }

/* dark (6, 7): it draws everything in, opens violet and white, and leaves a green rind */
static void fx_dark(void) {
    int n = bad ? SDL_max(1, many - 1) : many, i, m;
    float life = bad ? 14 : 18;
    for (i = 0; i < n; i++) {
        const float *p = J < 2 ? NEAR_AT[i] : WIDE_AT[i];
        float sc = (J < 2   ? 0.95f
                    : J < 3 ? 0.7f
                            : 0.92f) *
                   (bad ? 0.8f : 1),
              x = cx + (p[0] + hsh(i, 981) * 12 - 6) * sc * side, y = cy + p[1] * sc * 0.92f, st = i * (end - life) / SDL_max(1, n - 1), q = t - st,
              s = (34 - 1.5f * J) * k * (i ? 0.88f : 1), u = q / life;
        if (q <= 0 || u >= 1) {
            continue;
        }
        if (u < 0.3f) {
            float v = u / 0.3f;
            for (m = 0; m < (bad ? 5 : 9); m++) {
                float a = m * 0.7f + hsh(i, m) * 0.6f + v * 1.1f, d = s * (2.1f * (1 - v) + 0.15f) * (0.7f + 0.5f * hsh(i, m + 30));
                stroke(x + cosf(a) * d, y + sinf(a) * d, x + cosf(a - 0.18f) * (d + s * 0.35f * (1 - v)), y + sinf(a - 0.18f) * (d + s * 0.35f * (1 - v)), 1.1f, 0.2f,
                       0.9f, ramp);
            }
            piece(px, PUFF + i % 4, x, y, s * (0.25f + 0.3f * v), 1, v * 2, 1.1f, 0.2f, 0, blk, 255);
            piece(px, PUFF + (i + 1) % 4, x, y, s * (0.12f + 0.2f * v), 1, v * 3, 0.9f, 0.2f, 0, alt, 255);
        } else {
            float v = (u - 0.3f) / 0.7f, g = 0.62f + 0.45f * smo(v * 3);
            if (v < 0.62f) {
                float h = SDL_max(0.0f, v - 0.16f) * 1.75f;
                for (m = 0; m < 6; m++) {
                    float a = m * 1.047f + i;
                    piece(px, PUFF + (m + i) % 4, x + cosf(a) * s * 0.36f * g, y + sinf(a) * s * 0.3f * g, s * 0.62f * g, 1, a + v, 1.35f - 1.1f * v, 0.12f + 0.2f * v, h,
                          ramp, 255);
                }
                piece(px, PUFF + i % 4, x, y, s * 0.8f * g, 1, i + v, 2.2f - 3.4f * v, 0.3f + 0.4f * v, h * 1.2f, ramp, 255);
            } else {
                for (m = 0; m < 7; m++) {
                    float a = m * 0.8976f + i;
                    piece(px, PUFF + (m + i) % 4, x + cosf(a) * s * 0.5f * g, y + sinf(a) * s * 0.42f * g, s * 0.42f * g, 1, a + v, 1.15f - 0.8f * (v - 0.62f),
                          0.14f + (v - 0.62f) * 1.5f, 0.45f, bad ? ramp : alt, 255);
                }
            }
        }
    }
    if (good) {
        float q = t - 9, g = smo(q / 6) * smo((end - 1 - t) / 5), s = 30 * k * g;
        if (q > 0 && g > 0.05f) { /* a hole in the middle that swallows the sparks */
            for (m = 0; m < 26 + 6 * J; m++) {
                float c = fmodf(t * 0.06f + hsh(m, 241), 1), a = m * 2.4f + c * 4.5f, d = s * (2.9f - 2.1f * c);
                stroke(cx + cosf(a) * d, cy + sinf(a) * d * 0.62f, cx + cosf(a - 0.3f) * d * 1.12f, cy + sinf(a - 0.3f) * d * 0.7f, 1.5f + 0.9f * c, 0.2f,
                       0.5f + 0.7f * c, m % 3 ? ramp : alt);
            }
            {
                const float R = s * 1.35f;
                for (int y = (int)((cy - R) * Z); y < (cy + R) * Z; y++) {
                    for (int x = (int)((cx - R) * Z); x < (cx + R) * Z; x++) {
                        float a = (x + 0.5f) / Z - cx, b = (y + 0.5f) / Z - cy, l = dist(a, b) / s, w = atan2f(b, a), n;
                        if (l > 1.34f || x < 0 || x >= W || y < 0 || y >= H) {
                            continue;
                        }
                        n = nz((int)((w + l * 1.6f + t * 0.32f) * 20.372f * 2), (int)(l * 26 - t * 2));
                        l += 0.1f * (nz((int)((w + t * 0.1f) * 20.372f), 40) - 0.5f); /* torn fire turning round nothing */
                        if (l < 0.72f) {
                            px[y * W + x] = blk[l > 0.64f && n > 0.5f ? 2 : 0];
                        } else {
                            float v = 1.25f - fabsf(l - 0.84f) * 4.2f + (n - 0.5f) * 1.7f;
                            if (v > 0.15f) {
                                px[y * W + x] = r_hole(v);
                            }
                        }
                    }
                }
            }
        }
    }
    for (i = 0; i < (bad ? 3 : 8 + 6 * J); i++) {
        float s = 1 + hsh(i, 251) * (end - 12), q = t - s, a = hsh(i, 252) * 6.28f, l = 10;
        if (q > 0 && q < l) {
            float d = (70 + 26 * J) * (1 - q / l) + 6;
            dot(px, (int)((cx + cosf(a + q * 0.09f) * d * 1.2f) * Z), (int)((cy + sinf(a + q * 0.09f) * d * 0.85f) * Z), q > l * 0.5f ? 3 : 2,
                (i % 3 ? ramp : alt)[q > l * 0.5f ? 5 : 3]);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* dark (62): needles from every side that stick where they meet */
static void fx_needles(void) {
    int n = bad ? many / 2 : many, i;
    float pop = end - 8;
    for (i = 0; i < n; i++) {
        float st = i * (pop - 9) / SDL_max(1, n - 1), q = t - st, a = i * 2.399f + 0.5f * hsh(i, 261), stop = (9 + 15 * hsh(i, 262)) * k,
              len = (34 + 12 * hsh(i, 263)) * (0.75f + 0.25f * k), d, c = cosf(a), s = sinf(a) * 0.9f, w = (1.5f + 0.3f * J) * (bad ? 0.8f : 1);
        if (q < 0) {
            continue;
        }
        d = SDL_max(stop, 235 - q * 34);
        if (t < pop) {
            Ramp r = i % 4 == 0 && !bad ? alt : ramp;
            if (d > stop) {
                stroke(cx + c * (d + len), cy + s * (d + len), cx + c * (d + len + 60), cy + s * (d + len + 60), 0.9f, 0.2f, 0.35f, ramp);
            }
            float sh = d == stop ? sinf(q * 3) * expf(-(q - 6.5f) * 0.5f) * 1.5f : 0;
            spike(px, cx - s * sh, cy + c * sh, a, d, d + len, w * 1.25f, 1.35f, r);
            stroke(cx + c * (d + 2), cy + s * (d + 2), cx + c * (d + len * 0.75f), cy + s * (d + len * 0.75f), 0.5f, 0.3f, 1.6f, r);
            if (d == stop && q < 10.5f) {
                float u = (q - 6.4f) / 4;
                if (u > 0 && u < 1) {
                    piece(px, STAR, cx + c * stop, cy + s * stop, 17 * k * (1 - u), 1, a, 1.6f, 0.1f, 0, r, 255);
                }
            }
        } else {
            float v = t - pop, b = a + (hsh(i, 264) - 0.5f) * 0.5f, e = stop + v * (6 + 5 * hsh(i, 265));
            if (v < 7) {
                spike(px, cx, cy, b, e, e + len * 0.45f * (1 - v / 8), w, 1.3f - 0.12f * v, ramp);
            }
        }
    }
    {
        float g = smo((t - 5) / (pop - 5)) * (t < pop ? 1 : 0), s = (7 + 14 * g) * k;
        if (t > 5 && t < pop && !bad) {
            piece(px, PUFF + (int)(t / 2) % 4, cx, cy, s, 1, t * 0.4f, 0.9f, 0.15f, 0, ramp, 255);
            piece(px, PUFF + (int)(t / 2 + 1) % 4, cx, cy, s * 0.72f, 1, -t * 0.5f, 0.8f, 0.15f, 0, blk, 255);
        }
    }
    {
        float v = (t - pop) / (end - pop);
        if (v > 0 && v < 1) {
            ringl(cx, cy, (14 + 60 * smo(v)) * k, (12 + 48 * smo(v)) * k, 3 * (1 - v) + 0.4f, 0.1f + 0.6f * v, 2, 1.5f - v, ramp);
            if (v < 0.6f) {
                for (i = 0; i < 5; i++) {
                    piece(px, PUFF + i % 4, cx + cosf(i * 1.257f) * (9 + 16 * v) * k, cy + sinf(i * 1.257f) * (8 + 13 * v) * k, (19 + 9 * v) * k, 1, i + v,
                          2.0f - 2.4f * v, 0.15f + 0.5f * v, v, ramp, 255);
                }
            }
            if (good && v < 0.8f) {
                for (i = 0; i < 8; i++) {
                    spike(px, cx, cy, i * 0.7854f + 0.2f, 80 * k * v * v, (i & 1 ? 64 : 98) * k * smo(v * 2.5f), 5 * k * (1 - v), 1.6f - v, i & 1 ? ramp : alt);
                }
            }
        }
    }
    if (good) {
        float g = smo((t - 3) / 6) * (t < pop);
        if (g > 0) {
            ringl(cx, cy, 62 * k * 0.8f * g, 52 * k * 0.8f * g, 1.2f, 0.3f, t * 0.25f, 1.1f, alt);
            ringl(cx, cy, 74 * k * 0.8f * g, 62 * k * 0.8f * g, 0.8f, 0.5f, -t * 0.3f, 0.9f, ramp);
        }
    }
    critical(cx, cy, ramp, alt);
}

/* dark (63): columns of cold light with two threads wound round them */
static void fx_beams(void) {
    static const float AT[5][2] = {{0, 3}, {-60, -3}, {60, -4}, {-112, -8}, {112, -9}};
    int n = many, i;
    if (bad) {
        n = SDL_max(1, n - 1);
    }
    for (i = n - 1; i >= 0; i--) {
        float st = i * (end * 0.45f) / SDL_max(1, n), q = t - st, x = cx + side * (J == 1 ? (i ? 34 : -34) : AT[i][0]), b = base + AT[i][1] + 3,
              h = (14 + 2.2f * J) * (i && J > 1 ? 0.85f : 1) * (bad ? 0.75f : 1) * (good ? 1.2f : 1),
              open = q < 4 ? 0.16f + 0.06f * q : smo((q - 4) / 3) * (1 + 0.14f * sinf(q * 1.3f)), w = sat((t - end + 6) / 6);
        if (q <= 0) {
            continue;
        }
        if (q > 4) {
            for (int m = 0; m < 3; m++) {
                float c = fmodf(q * 0.11f + m * 0.33f, 1);
                ringl(x, b, h * (1.1f + 2.1f * c), h * (0.3f + 0.62f * c), 1.5f * (1 - c) + 0.3f, 0.2f + 0.6f * c, q * 0.3f + m, 1.2f - 0.8f * c, ramp);
            }
        }
        beam(x, b, h, t, 0.21f * i, open * (1 - 0.6f * w), w, ramp);
        if (q > 4 && w < 0.5f) {
            for (int m = 0; m < 6; m++) {
                float c = fmodf(q * 0.09f + hsh(i * 9 + m, 271), 1), X = x + (hsh(i * 9 + m, 272) * 2 - 1) * h * 1.9f;
                dot(px, (int)(X * Z), (int)((b - c * 130) * Z), c < 0.5f ? 3 : 2, ramp[c < 0.6f ? 6 : 4]);
            }
        }
    }
    if (good) {
        for (i = 0; i < 3; i++) {
            float g = smo((t - 7 - i * 2) / 5) * smo((end - t) / 5), y = cy - 34 + i * 34, rx = (46 + 8 * J) * g * k * 0.75f;
            ringl(cx, y, rx, rx * 0.3f, 2.1f, 0.18f, t * 0.35f * (i & 1 ? 1 : -1) + i, 1.3f, alt);
        }
        for (i = 0; i < 10 + 4 * J; i++) {
            float c = fmodf(t * 0.07f + hsh(i, 281), 1), a = i * 2.4f + t * 0.3f;
            if (t > 7 && t < end - 4) {
                piece(px, SHARD, cx + cosf(a) * 44 * k, base - c * 130, 3.4f * k * (1 - c * 0.6f), 1.9f, 0.1f, 1.2f, 0.05f, 0, alt, 255);
            }
        }
    }
    critical(cx, cy, ramp, alt);
}

#include "fxstates.h"

static void (*const ELEMENTS[KINDS])(void) = {
    [SPLASH] = fx_splash, [SPIRES] = fx_spires, [FROST] = fx_frost, [WHIRLS] = fx_whirls, [BLADES] = fx_blades,   [STRIKES] = fx_strikes,
    [ORBS] = fx_orbs,     [BLASTS] = fx_blasts, [SCRAP] = fx_scrap, [DARK] = fx_dark,     [NEEDLES] = fx_needles, [BEAMS] = fx_beams,
    [QUAKE] = fx_quake,   [BOULDERS] = fx_boulders, [RAYS] = fx_rays, [HALO] = fx_halo, [VINES] = fx_vines, [LEAVES] = fx_leaves,
    [POISON] = fx_poison, [JOLTS] = fx_jolts, [DAZE] = fx_daze, [SLEEP] = fx_sleep, [DOOM] = fx_doom, [DRAIN] = fx_drain, [CHAINS] = fx_chains,
    [DOLL] = fx_doll,     [RUNES] = fx_runes, [GHOST] = fx_ghost, [HAND] = fx_hand, [TWINKLE] = fx_twinkle, [PIXELS] = fx_pixels,
    [CIRCLE] = fx_circle, [BOOST] = fx_boost, [WINGS] = fx_wings, [LOCK] = fx_lock, [FLURRY] = fx_flurry, [SWORD] = fx_sword, [SLASH] = fx_slash, [CLAWS] = fx_claws, [CAST] = fx_cast,
    [MUZZLE] = fx_muzzle,
};

/* The picture number F_ of an element's effect */
static void paint_element(Run *run, int f_) {
    /* what each has places or time for */
    static const int MOST[KINDS] = {[SPLASH] = 8, [SPIRES] = 7, [FROST] = 8,  [WHIRLS] = 4, [BLADES] = 40,  [STRIKES] = 7,
                                    [ORBS] = 8,   [BLASTS] = 8, [SCRAP] = 80, [DARK] = 8,   [NEEDLES] = 80, [BEAMS] = 5, [QUAKE] = 7};
    const Stage *st = &run->r->stage[run->stage];
    const Uint32(*ramps)[7] = run->ramp;
    const int kind = run->r->kind;
    px = run->img->pixels, J = run->stage - 1, F = f_, good = run->edge > 0, bad = run->edge < 0, crit = run->critical;
    many = SDL_clamp(st->bursts, 1, MOST[kind] != 0 ? MOST[kind] : 8), look = run->look;
    if (J < 2 && (kind == SPLASH || kind == FROST || kind == ORBS || kind == BLASTS || kind == DARK)) {
        many = SDL_min(many, 4);
    }
    if (kind == WHIRLS) {
        many = SDL_min(many, J + 1);
    }
    s_chance = run->seed, s_rng = run->seed, side = run->seed & 0x10000 ? -1 : 1;
    end = bad ? 23 : STEPS, k = st->size * run->size * (good ? 1.1f : bad ? 0.8f : 1);
    t = crit ? (f_ < 8 ? SDL_min((float)f_ * 1.3f, 5.0f) : 5 + (float)(f_ - 7) * 27 / 25) : (float)f_; /* a critical stands still a moment */
    cx = W / 2 / Z + (run->row ? (run->seed & 0x20000 ? 30.0f : -30.0f) : 0), cy = H / 2 / Z;
    base = cy + SDL_clamp(run->ground, 24.0f, H / 2 / Z - 8.0f), reach = SDL_clamp((base - cy) / 58, 1.0f, 2.2f);
    ramp = ramps[good ? ADVANTAGE : bad ? DISADVANTAGE : NORMAL], alt = bad ? ramp : ramps[ACCENT], smoke = ramps[SMOKE], blk = ramps[BURNT];
    memset(px, 0, W * H * 4);
    if (t < end) {
        ELEMENTS[kind]();
    }
    for (int i = 0; kind >= QUAKE && i < W * H; i++) { /* the card takes it premultiplied (gfx_image_update): else what fades turns white */
        const Uint32 c = px[i], a = c >> 24;
        if (a != 0 && a != 255) {
            px[i] = a << 24 | (c >> 16 & 255) * a / 255 << 16 | (c >> 8 & 255) * a / 255 << 8 | (c & 255) * a / 255;
        }
    }
}
