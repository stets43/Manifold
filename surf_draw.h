/* SPDX-License-Identifier: MPL-2.0 */
/* (1.4.0) The surface in 3-D (EDIT's Surface tab, and Perform's box smaller): the plane, torus or sphere the notes sit on, as a wireframe that turns to keep
 * layer 1's path in front; each node where it sits, lit by how much it rings; the generators' points with short
 * trails (layer 1 crosses, layer 2 dots). The places are the engine's own (engine.c layout, surf_pt): longitude and
 * latitude on the sphere, the two ways round on the torus. The far side is drawn first and dimmer. Part of app.c;
 * the screen's work alone (the main loop, 10 frames a second), nothing the sound reads. */

#define SD_TR 16                         /* a point's trail: the frames kept (10 a second) */
#define SD_RM 0.66f                      /* the torus: the ring's radius, the tube's */
#define SD_RT 0.32f
#define SD_PL 0.80f                      /* the plane: half its side */
#define SD_C 0.18f                       /* the perspective: the eye 1 / SD_C away (k = 1 / (1 + SD_C * depth)) */

static uint8_t sd_tx[NUM_LAYERS][MAX_PTS][SD_TR] PLAT_POOL, sd_ty[NUM_LAYERS][MAX_PTS][SD_TR] PLAT_POOL;
static struct {
    float yaw, pit;                      /* the view: turned about the up axis, tilted toward the top (turns) */
    uint32_t last, fr;                   /* the last trail sample (ms), the frames drawn */
    uint8_t i, surf, ok, np[NUM_LAYERS];
} sd PLAT_POOL;

typedef struct { float cyw, syw, cpt, spt, ox, oy, r; int surf, big; int32_t top, bh; } sd_view;
static sd_view sd_v PLAT_POOL;           /* (the frame's view: the first band makes it, the second draws with it too) */

/* the marks, placed once a frame (the first band) and drawn by both bands: screen x, y + SD_YO (bytes, clipped),
   and a flags byte each: SF_FRONT facing the viewer; SF_FAR toward the back; SF_JOIN (a trail) joined to the one
   before; SF_SHOW (a node) shown */
#define SD_YO 40
enum { SF_FRONT = 1, SF_FAR = 2, SF_JOIN = 4, SF_SHOW = 8 };
static uint8_t sd_nx[MAX_NODES] PLAT_POOL, sd_ny[MAX_NODES] PLAT_POOL, sd_nf[MAX_NODES] PLAT_POOL;
static uint8_t sd_px[NUM_LAYERS][MAX_PTS][SD_TR + 1] PLAT_POOL, sd_py[NUM_LAYERS][MAX_PTS][SD_TR + 1] PLAT_POOL,
               sd_pf[NUM_LAYERS][MAX_PTS][SD_TR + 1] PLAT_POOL;   /* (the trail, oldest first; the last the point) */

static float sd_wrap(float d) { return d - fm_floorf(d + 0.5f); }   /* -0.5 .. 0.5 */

/* the wireframe, placed once a frame (the first band) and drawn from here by each band and side: each point's x, y +
   SD_YO (bytes, clipped) and a flags byte: SW_NEW a line starts there (no step to it); SW_FRONT the step to it faces
   the eye; SW_EDGE an outline's; the low five bits, its nearness (0 .. 31) */
#define SD_WMAX 520                      /* (the most: the big torus, 372 points and its two outlines' 130) */
enum { SW_NEW = 0x80, SW_FRONT = 0x40, SW_EDGE = 0x20 };
static uint8_t sd_wx[SD_WMAX] PLAT_POOL, sd_wy[SD_WMAX] PLAT_POOL, sd_wf[SD_WMAX] PLAT_POOL;
static int16_t sd_wn PLAT_POOL;
static uint16_t sd_pal[33] PLAT_POOL;   /* the frame's colours: the near side by nearness (0 .. 31), the far side (32) */

static void sd_wput(int32_t x, int32_t y, uint8_t fl, float d)
{
    if (sd_wn >= SD_WMAX)
        return;
    y += 40;                             /* (SD_YO) */
    sd_wx[sd_wn] = (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x);
    sd_wy[sd_wn] = (uint8_t)(y < 0 ? 0 : y > 255 ? 255 : y);
    sd_wf[sd_wn] = (uint8_t)(fl | (uint8_t)(fm_clampf(-d, 0.0f, 1.0f) * 31.0f + 0.5f));
    sd_wn++;
}

/* a place on the surface -> 3-D, and the way it faces: from its two angles' cosines and sines (the sphere: the
   longitude and the latitude; the torus: round the ring, round the tube) or, on the plane, its x and y */
static void sd_pn(int surf, float ca, float sa, float cb, float sb, float x, float y, float *p, float *n)
{
    if (surf == SURF_SPHERE) {
        n[0] = p[0] = cb * ca;
        n[1] = p[1] = cb * sa;
        n[2] = p[2] = sb;
    } else if (surf == SURF_TORUS) {
        float rr = SD_RM + SD_RT * cb;
        p[0] = rr * ca; p[1] = rr * sa; p[2] = SD_RT * sb;
        n[0] = cb * ca; n[1] = cb * sa; n[2] = sb;
    } else {                             /* (y down the page as on the flat map: the top of it the far edge) */
        p[0] = (fm_clampf(x, 0.0f, 1.0f) - 0.5f) * 2.0f * SD_PL;
        p[1] = (0.5f - fm_clampf(y, 0.0f, 1.0f)) * 2.0f * SD_PL;
        p[2] = 0.0f;
        n[0] = n[1] = 0.0f; n[2] = 1.0f;
    }
}

static float sd_b(int surf, float y)     /* the second angle: the sphere's latitude from its y, the torus's y */
{
    return surf == SURF_SPHERE ? (y - 0.5f) * 0.5f : y;
}

static void sd_at(int surf, float x, float y, float *p, float *n)   /* (the engine's places: engine.c, surf_pt) */
{
    float b = sd_b(surf, y);
    sd_pn(surf, fsin(x + 0.25f), fsin(x), fsin(b + 0.25f), fsin(b), x, y, p, n);
}

/* 3-D -> the screen; *d the depth (-1 near .. 1 far), *nd the way it faces (below 0: toward the eye); returns 1 when
   it faces the eye. The eye is near (the perspective), so facing is toward it, not just toward the front: (p - eye).n
   below 0, the eye at depth -1 / SD_C: the normal's depth + SD_C * p.n */
static int sd_projn(const sd_view *v, const float *p, const float *n, int32_t *px, int32_t *py, float *d, float *nd)
{
    float x1 = p[0] * v->cyw - p[1] * v->syw, y1 = p[0] * v->syw + p[1] * v->cyw;
    float up = p[2] * v->cpt + y1 * v->spt, dp = y1 * v->cpt - p[2] * v->spt, k = 1.0f / (1.0f + SD_C * dp);
    float ny = n[0] * v->syw + n[1] * v->cyw;
    *px = (int32_t)(v->ox + x1 * k * v->r + 0.5f);
    *py = (int32_t)(v->oy - up * k * v->r + 0.5f);
    *d = dp;
    *nd = v->surf == SURF_PLANE ? -1.0f : ny * v->cpt - n[2] * v->spt + SD_C * (p[0] * n[0] + p[1] * n[1] + p[2] * n[2]);
    return *nd < 0.0f;
}

static int sd_proj(const sd_view *v, const float *p, const float *n, int32_t *px, int32_t *py, float *d)
{
    float nd;
    return sd_projn(v, p, n, px, py, d, &nd);
}

static uint16_t sd_shade(uint16_t c, int front, float d)   /* nearer brighter; the far side half gone into the black */
{
    if (!front)
        return glo_mix(C_BLACK, c, 0.45f);
    return glo_mix(c, C_WHITE, fm_clampf(-d, 0.0f, 1.0f) * 0.18f);
}

static void sd_seg(const sd_view *v, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    if ((y0 < v->top - 1 && y1 < v->top - 1) || (y0 > v->top + v->bh && y1 > v->top + v->bh))
        return;                          /* (not in this band) */
    cv_line(x0, y0, x1, y1, c);
}

/* a line of the wireframe: n steps from (x0, y0) by (dx, dy) in the surface's coordinates, into the frame's points (a
   step's side: its two ends' together). The angles are walked by turning (no sine a step) */
static void sd_curve(const sd_view *v, float x0, float y0, float dx, float dy, int n)
{
    float b0 = sd_b(v->surf, y0), db = sd_b(v->surf, y0 + dy) - b0;
    float ca = fsin(x0 + 0.25f), sa = fsin(x0), cb = fsin(b0 + 0.25f), sb = fsin(b0);
    float cda = fsin(dx + 0.25f), sda = fsin(dx), cdb = fsin(db + 0.25f), sdb = fsin(db);
    float p[3], q[3], d = 0.0f, nd, lnd = 0.0f, ld = 0.0f;
    int32_t bx, by;
    int i;
    for (i = 0; i <= n; i++) {
        float t;
        sd_pn(v->surf, ca, sa, cb, sb, x0 + dx * (float)i, y0 + dy * (float)i, p, q);
        sd_projn(v, p, q, &bx, &by, &d, &nd);
        sd_wput(bx, by, (uint8_t)(!i ? SW_NEW : lnd + nd < 0.0f ? SW_FRONT : 0), 0.5f * (ld + d));
        lnd = nd; ld = d;
        t = ca * cda - sa * sda; sa = sa * cda + ca * sda; ca = t;
        t = cb * cdb - sb * sdb; sb = sb * cdb + cb * sdb; cb = t;
    }
}

static void sd_wire(const sd_view *v)   /* (once a frame) the lines; the small box fewer */
{
    int k, b = v->big;
    if (v->surf == SURF_SPHERE) {
        for (k = b ? 1 : 2; k < (b ? 6 : 5); k++)   /* the latitudes (60 or 30 degrees each way); the meridians */
            sd_curve(v, 0.0f, (float)k / 6.0f, b ? 1.0f / 40.0f : 1.0f / 28.0f, 0.0f, b ? 40 : 28);
        for (k = 0; k < (b ? 8 : 6); k++)
            sd_curve(v, (float)k / (b ? 8.0f : 6.0f), 0.0f, 0.0f, b ? 1.0f / 20.0f : 1.0f / 14.0f, b ? 20 : 14);
    } else if (v->surf == SURF_TORUS) {
        int nr = b ? 16 : 12, nl = b ? 4 : 3;
        for (k = 0; k < nr; k++)         /* round the tube; round the ring */
            sd_curve(v, (float)k / (float)nr, 0.0f, 0.0f, 1.0f / 12.0f, 12);
        for (k = 0; k < nl; k++)
            sd_curve(v, 0.0f, (float)k / (float)nl + 0.125f, 1.0f / 40.0f, 0.0f, 40);
    } else {
        int ng = b ? 8 : 6;
        for (k = 0; k <= ng; k++) {      /* the sheet's grid: straight lines stay straight */
            sd_curve(v, (float)k / (float)ng, 0.0f, 0.0f, 0.25f, 4);
            sd_curve(v, 0.0f, (float)k / (float)ng, 0.25f, 0.0f, 4);
        }
    }
}

/* the frame's lines, one side: 0 the far, 1 the near, 2 the outlines (drawn between them) */
static void sd_wire_draw(const sd_view *v, int which)
{
    int i;
    for (i = 1; i < sd_wn; i++) {
        uint8_t f = sd_wf[i];
        int w = f & SW_EDGE ? 2 : f & SW_FRONT ? 1 : 0;
        if ((f & SW_NEW) || w != which)
            continue;
        sd_seg(v, sd_wx[i - 1], (int32_t)sd_wy[i - 1] - 40, sd_wx[i], (int32_t)sd_wy[i] - 40,
               sd_pal[w ? (f & 31) : 32]);
    }
}

static void sd_trail_take(int surf)      /* (once a frame, the first band's) each point's place, for its trail */
{
    uint32_t now = plat_ms();
    int l, j, k, fill = !sd.ok || sd.surf != (uint8_t)surf || now - sd.last > 400u;
    if (!fill && now - sd.last < 80u)
        return;
    if (!fill)
        sd.i = (uint8_t)((sd.i + 1) % SD_TR);
    for (l = 0; l < NUM_LAYERS; l++) {
        const GenSt *g = &S.layer[l].g;
        int np = g->npts < MAX_PTS ? g->npts : MAX_PTS, all = fill || sd.np[l] != (uint8_t)np;
        sd.np[l] = (uint8_t)np;
        for (j = 0; j < np; j++) {
            float x = g->qx[j], y = g->qy[j];
            uint8_t tx, ty;
            if (!(x == x) || !(y == y) || x > 1e6f || x < -1e6f || y > 1e6f || y < -1e6f)
                x = y = 0.5f;            /* (not a number, or flung far: the middle) */
            x = surf == SURF_PLANE ? fm_clampf(x, 0.0f, 1.0f) : x - fm_floorf(x);
            y = surf == SURF_TORUS ? y - fm_floorf(y) : fm_clampf(y, 0.0f, 1.0f);
            tx = (uint8_t)(x * 255.0f + 0.5f);
            ty = (uint8_t)(y * 255.0f + 0.5f);
            if (all)
                for (k = 0; k < SD_TR; k++) {
                    sd_tx[l][j][k] = tx;
                    sd_ty[l][j][k] = ty;
                }
            sd_tx[l][j][sd.i] = tx;
            sd_ty[l][j][sd.i] = ty;
        }
    }
    sd.surf = (uint8_t)surf;
    sd.ok = 1;
    sd.last = now;
}

static void sd_follow(int surf)          /* (once a frame) the view eases round to layer 1's path; the plane sways */
{
    float ty, tp;
    sd.fr++;
    if (surf == SURF_PLANE) {
        ty = 0.045f * fsin((float)sd.fr / 260.0f);
        tp = 0.13f;
    } else {
        ty = -0.25f - S.px;
        tp = surf == SURF_SPHERE ? fm_clampf((S.py - 0.5f) * 0.5f * 0.7f + 0.05f, -0.15f, 0.2f) : 0.13f;
    }
    if (!(ty == ty) || !(tp == tp) || ty > 1e6f || ty < -1e6f) {   /* (a path not a number, or flung far: the view
                                            stays where it was) */
        ty = sd.yaw;
        tp = sd.pit;
    }
    if (!(sd.yaw == sd.yaw) || !(sd.pit == sd.pit))
        sd.yaw = sd.pit = 0.1f;
    if (!sd.ok || sd.surf != (uint8_t)surf) {
        sd.yaw = ty;
        sd.pit = tp;
    } else {
        sd.yaw += sd_wrap(ty - sd.yaw) * 0.12f;
        sd.pit += (tp - sd.pit) * 0.12f;
    }
    sd.yaw -= fm_floorf(sd.yaw);
}

static uint8_t sd_c8(int32_t a)        /* a place on the screen, as a byte */
{
    return (uint8_t)(a < 0 ? 0 : a > 255 ? 255 : a);
}

static uint8_t sd_place(const sd_view *v, float x, float y, uint8_t *sx, uint8_t *sy)   /* -> the flags' side bits */
{
    float p[3], n[3], d;
    int32_t px, py;
    int f;
    if (!(x == x) || !(y == y) || x > 1e6f || x < -1e6f || y > 1e6f || y < -1e6f) {
        *sx = *sy = 0;                   /* (not a number, or flung far: off the box, unseen) */
        return 0;
    }
    sd_at(v->surf, x, y, p, n);
    f = sd_proj(v, p, n, &px, &py, &d);
    *sx = sd_c8(px);
    *sy = sd_c8(py + SD_YO);
    return (uint8_t)((f ? SF_FRONT : 0) | (d > 0.3f ? SF_FAR : 0));
}

static void sd_marks_make(const sd_view *v)   /* (once a frame) every mark placed */
{
    int i, l, j, k;
    for (i = 0; i < S.eng.n_nodes && i < MAX_NODES; i++) {
        const Node *nd = &S.eng.node[i];
        sd_nf[i] = 0;
        if (i >= S.eng.n_gen && !S.held[i] && !nd->active)
            continue;                    /* (a key's own note, on its twin: shown only while it plays) */
        sd_nf[i] = (uint8_t)(sd_place(v, nd->x, nd->y, &sd_nx[i], &sd_ny[i]) | SF_SHOW);
    }
    for (l = 0; l < NUM_LAYERS; l++)
        for (j = 0; j < sd.np[l]; j++) {
            const GenSt *g = &S.layer[l].g;
            float px = 0.0f, py = 0.0f;
            for (k = 0; k < SD_TR; k++) {    /* the trail, oldest first: broken where it jumps (a wrap, a new shape) */
                int s = (sd.i + 1 + k) % SD_TR;
                float tx = (float)sd_tx[l][j][s] / 255.0f, ty = (float)sd_ty[l][j][s] / 255.0f, dx = tx - px, dy = ty - py;
                uint8_t f = sd_place(v, tx, ty, &sd_px[l][j][k], &sd_py[l][j][k]);
                if (v->surf != SURF_PLANE) dx = sd_wrap(dx);
                if (v->surf == SURF_TORUS) dy = sd_wrap(dy);
                sd_pf[l][j][k] = (uint8_t)(f | (k && dx * dx + dy * dy < 0.04f ? SF_JOIN : 0));
                px = tx; py = ty;
            }
            sd_pf[l][j][SD_TR] = sd_place(v, g->qx[j], g->qy[j], &sd_px[l][j][SD_TR], &sd_py[l][j][SD_TR]);
        }
}

static int sd_inband(const sd_view *v, int32_t y, int32_t m)
{
    return y + m >= v->top - 1 && y - m <= v->top + v->bh;
}

static void sd_marks(const sd_view *v, int pass)   /* the nodes, the trails, the points: this pass's side */
{
    int i, l, j, k, b = v->big;
    for (i = 0; i < S.eng.n_nodes && i < MAX_NODES; i++) {
        const Node *nd = &S.eng.node[i];
        uint8_t fl = sd_nf[i];
        int32_t x = sd_nx[i], y = (int32_t)sd_ny[i] - SD_YO, sz;
        int f = fl & SF_FRONT;
        float lv;
        uint16_t c;
        if (!(fl & SF_SHOW) || f != pass || !sd_inband(v, y, 6))
            continue;
        lv = nd->active ? fm_sqrtf(nd->level) * 40.0f : 0.0f;
        c = S.held[i] ? C_WHITE : lv > 0.5f ? C_HI : lv > 0.12f ? C_AMB : lv > 0.02f ? C_GRAY : C_DIM;
        sz = (lv > 0.5f || S.held[i] ? 5 : 3) + (f ? (b ? 2 : 0) - ((fl & SF_FAR) != 0) : 0);
        if (!f)
            c = glo_mix(C_BLACK, c, 0.5f);
        if (sz < 2)
            sz = 2;
        cv_rect(x - (sz - 1) / 2, y - (sz - 1) / 2, sz, sz, c);
    }
    for (l = 0; l < NUM_LAYERS; l++)
        for (j = 0; j < sd.np[l] && j < S.layer[l].g.npts; j++) {
            const GenSt *g = &S.layer[l].g;
            const uint8_t *X = sd_px[l][j], *Y = sd_py[l][j], *F = sd_pf[l][j];
            int32_t x, y, h;
            int f;
            uint16_t c;
            for (k = 1; k < SD_TR; k++)  /* the trail: oldest dimmest */
                if ((F[k] & SF_JOIN) && (F[k] & SF_FRONT) == pass) {
                    uint16_t tc = glo_mix(glo_mix(C_BLACK, C_AMB, 0.5f), C_HI, (float)k / (float)SD_TR);
                    sd_seg(v, X[k - 1], (int32_t)Y[k - 1] - SD_YO, X[k], (int32_t)Y[k] - SD_YO,
                           pass ? glo_mix(tc, C_WHITE, 0.25f) : glo_mix(C_BLACK, tc, 0.45f));
                }
            f = F[SD_TR] & SF_FRONT;
            x = X[SD_TR];
            y = (int32_t)Y[SD_TR] - SD_YO;
            if (f != pass || !sd_inband(v, y, 6))
                continue;
            c = g->e[j] > 0.3f ? C_WHITE : g->e[j] > 0.05f ? C_HI : C_GRAY;
            if (!f)
                c = glo_mix(C_BLACK, c, 0.5f);
            h = (b ? 4 : 3) + (f && b);  /* (a cross's arm) */
            if (l == 0) {
                cv_rect(x - h, y, 2 * h + 1, 1 + (f && b), c);
                cv_rect(x, y - h, 1 + (f && b), 2 * h + 1, c);
            } else
                cv_rect(x - 1 - (f && b), y - 1 - (f && b), 3 + 2 * (f && b), 3 + 2 * (f && b), c);
        }
}

/* the torus's outline: where it turns from facing the eye to facing away. Round the ring at angle u, with K =
   sin(u + yaw) and the tube at angle v, the facing (sd_projn) is cos v (K cos tilt + SD_C R) - sin v sin tilt + SD_C r:
   zero where A cos v + B sin v = C, A = K cos tilt + SD_C R, B = -sin tilt, C = -SD_C r; so v = the angle of (A, B)
   plus or minus the angle whose cosine is C / |(A, B)| (the outer edge and the inner). No sine a step */
static void sd_torus_edge(const sd_view *v)
{
    int k, w, n = v->big ? 64 : 48;
    float cd = fsin(1.0f / (float)n + 0.25f), sn = fsin(1.0f / (float)n);
    for (w = -1; w <= 1; w += 2) {
        float ca = 1.0f, sa = 0.0f, p[3], q[3], d;
        int32_t x, y;
        for (k = 0; k <= n; k++) {
            float K = ca * v->syw + sa * v->cyw, A = K * v->cpt + SD_C * SD_RM, B = -v->spt;
            float M = fm_sqrtf(A * A + B * B), c0 = A / M, s0 = B / M, cdl = fm_clampf(-SD_C * SD_RT / M, -1.0f, 1.0f);
            float sdl = (float)w * fm_sqrtf(1.0f - cdl * cdl), t;
            sd_pn(SURF_TORUS, ca, sa, c0 * cdl - s0 * sdl, s0 * cdl + c0 * sdl, 0.0f, 0.0f, p, q);
            sd_projn(v, p, q, &x, &y, &d, &t);
            sd_wput(x, y, (uint8_t)(SW_EDGE | (k ? 0 : SW_NEW)), d);
            t = ca * cd - sa * sn; sa = sa * cd + ca * sn; ca = t;
        }
    }
}

/* the whole view in the box (X0, Y0, W, H), the band at page row top, bh rows high (each band draws what falls in
   it; the first band turns the view, takes the trails and places the marks for both) */
static void draw_surface_3d(int32_t X0, int32_t Y0, int32_t W, int32_t H, int32_t top, int32_t bh)
{
    sd_view *v = &sd_v;
    int surf = S.eng.surface;
    if (top == 0 || v->surf != surf) {
        sd_follow(surf);
        sd_trail_take(surf);
        v->surf = surf;
        v->big = W > 140;
        v->cyw = fsin(sd.yaw + 0.25f);
        v->syw = fsin(sd.yaw);
        v->cpt = fsin(sd.pit + 0.25f);
        v->spt = fsin(sd.pit);
        v->ox = (float)X0 + (float)W * 0.5f;
        v->oy = (float)Y0 + (float)H * 0.5f;
        v->r = (float)W * 0.46f;
        v->top = top;
        sd_marks_make(v);
        {   /* the lines, and the colours: the near side the theme's accent, nearer toward the highlight */
            int k;
            for (k = 0; k < 32; k++)
                sd_pal[k] = glo_mix(C_AMB, C_HI, 0.6f * (float)k / 31.0f);
            sd_pal[32] = glo_mix(C_BLACK, C_AMB, 0.42f);
            sd_wn = 0;
            sd_wire(v);
            if (surf == SURF_SPHERE)     /* the outline under the perspective: 1 / sqrt(1 - SD_C^2) of the radius */
                for (k = 0; k <= 48; k++)
                    sd_wput((int32_t)(v->ox + v->r * 1.0166f * fsin((float)k / 48.0f + 0.25f) + 0.5f),
                            (int32_t)(v->oy + v->r * 1.0166f * fsin((float)k / 48.0f) + 0.5f),
                            (uint8_t)(SW_EDGE | (k ? 0 : SW_NEW)), 0.0f);
            if (surf == SURF_TORUS)
                sd_torus_edge(v);
        }
    }
    v->top = top;
    v->bh = bh;
    sd_wire_draw(v, 0);                  /* the far side, then the outline, then the near side over it */
    sd_marks(v, 0);
    sd_wire_draw(v, 2);
    sd_wire_draw(v, 1);
    sd_marks(v, 1);
    if (W >= 160 && top == 0) {          /* (EDIT's tab: its name; Perform shows it in its text) */
        char t[12];
        value_text(P_SURFACE, S.base[P_SURFACE], t, sizeof t);
        cv_text(X0 + 2, Y0 + 1, &FONT_XS, t, C_DIM);
    }
}
