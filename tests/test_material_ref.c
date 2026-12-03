/* Normative scalar reference tests: frozen 940f6864 corpus parity, SHA-256 manifest, and algebraic witnesses. */
#include "corpus_scenes.h"
#include "material_ref.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

static void sha256_bytes(const uint8_t *data, size_t len, char out_hex[65]) {
    static const uint32_t K[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
    };
    uint32_t h[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    };
    size_t padded = ((len + 9 + 63) / 64) * 64;
    uint8_t *buf = calloc(padded, 1);
    assert(buf != NULL);
    memcpy(buf, data, len);
    buf[len] = 0x80u;
    uint64_t bit_len = (uint64_t)len * 8u;
    for (int i = 0; i < 8; i++) {
        buf[padded - 1 - (size_t)i] = (uint8_t)(bit_len >> (i * 8));
    }
    for (size_t off = 0; off < padded; off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) {
            const uint8_t *p = &buf[off + (size_t)i * 4];
            w[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
        }
        for (int i = 16; i < 64; i++) {
            uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }
    free(buf);
    for (int i = 0; i < 8; i++) {
        snprintf(&out_hex[i * 8], 9, "%08x", h[i]);
    }
    out_hex[64] = '\0';
}

static uint8_t *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "open %s failed\n", path);
        return NULL;
    }
    assert(fseek(f, 0, SEEK_END) == 0);
    long sz = ftell(f);
    assert(sz >= 0);
    assert(fseek(f, 0, SEEK_SET) == 0);
    uint8_t *buf = malloc((size_t)sz + 1);
    assert(buf != NULL);
    assert(fread(buf, 1, (size_t)sz, f) == (size_t)sz);
    buf[sz] = 0;
    fclose(f);
    *out_len = (size_t)sz;
    return buf;
}

static uint8_t *load_pam(const char *path, int *out_w, int *out_h) {
    size_t len = 0;
    uint8_t *raw = read_file_all(path, &len);
    assert(raw != NULL);
    const char *hdr = (const char *)raw;
    const char *end = strstr(hdr, "ENDHDR\n");
    assert(end != NULL);
    int w = 0, h = 0, d = 0, mv = 0;
    assert(sscanf(hdr, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH %d\nMAXVAL %d\n", &w, &h, &d, &mv) == 4);
    assert(w > 0 && h > 0 && d == 4 && mv == 255);
    size_t off = (size_t)((end + 7) - hdr);
    size_t px_bytes = (size_t)w * (size_t)h * 4;
    assert(len == off + px_bytes);
    uint8_t *rgba = malloc(px_bytes);
    assert(rgba != NULL);
    memcpy(rgba, raw + off, px_bytes);
    free(raw);
    *out_w = w;
    *out_h = h;
    return rgba;
}

static void unpack_straight_rgba(uint32_t c, float out[4]) {
    out[0] = (float)(c & 0xffu) / 255.0f;
    out[1] = (float)((c >> 8) & 0xffu) / 255.0f;
    out[2] = (float)((c >> 16) & 0xffu) / 255.0f;
    out[3] = (float)((c >> 24) & 0xffu) / 255.0f;
}

static uint8_t quant_u8(float v) {
    float x = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    float q = x * 255.0f + 0.5f;
    return q >= 255.0f ? 255u : (uint8_t)q;
}

static void blend_over_unorm8(uint8_t *px, const float straight_col[4], float cov) {
    float a = straight_col[3] * cov;
    if (a <= 0.0f) {
        return;
    }
    uint8_t sq[4] = {
        quant_u8(straight_col[0] * a),
        quant_u8(straight_col[1] * a),
        quant_u8(straight_col[2] * a),
        quant_u8(a),
    };
    unsigned inv = 255u - (unsigned)sq[3];
    for (int ch = 0; ch < 4; ch++) {
        unsigned v = (unsigned)sq[ch] + ((unsigned)px[ch] * inv + 127u) / 255u;
        px[ch] = v > 255u ? 255u : (uint8_t)v;
    }
}

static void render_backdrop_rects(const corpus_scene *s, uint8_t *dst) {
    float clr[4];
    unpack_straight_rgba(s->clear, clr);
    uint8_t clear_p[4] = {
        quant_u8(clr[0] * clr[3]),
        quant_u8(clr[1] * clr[3]),
        quant_u8(clr[2] * clr[3]),
        quant_u8(clr[3]),
    };
    for (int i = 0; i < s->width * s->height; i++) {
        memcpy(&dst[4 * i], clear_p, 4);
    }
    for (int k = 0; k < s->bg_count; k++) {
        const corpus_rect *r = &s->bg[k];
        float c[4];
        unpack_straight_rgba(r->colour, c);
        int x0 = r->x < 0 ? 0 : r->x;
        int y0 = r->y < 0 ? 0 : r->y;
        int x1 = r->x + r->w > s->width ? s->width : r->x + r->w;
        int y1 = r->y + r->h > s->height ? s->height : r->y + r->h;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                uint8_t *px = &dst[(size_t)(y * s->width + x) * 4];
                if (r->punch) {
                    memset(px, 0, 4);
                } else {
                    float a = c[3];
                    float inv = 1.0f - a;
                    for (int ch = 0; ch < 3; ch++) {
                        px[ch] = quant_u8(c[ch] * a + ((float)px[ch] / 255.0f) * inv);
                    }
                    px[3] = quant_u8(a + ((float)px[3] / 255.0f) * inv);
                }
            }
        }
    }
}

static void test_manifest_and_corpus_parity(const char *corpus_dir) {
    char mpath[512];
    snprintf(mpath, sizeof mpath, "%s/MANIFEST.sha256", corpus_dir);
    size_t mlen = 0;
    uint8_t *mdata = read_file_all(mpath, &mlen);
    assert(mdata != NULL && mlen > 0);
    int checked = 0;
    char *line = (char *)mdata;
    while (line != NULL && *line != '\0') {
        char *nl = strchr(line, '\n');
        if (nl != NULL) {
            *nl = '\0';
        }
        char expected_hex[65] = "";
        char fname[128] = "";
        if (sscanf(line, "%64s  %127s", expected_hex, fname) == 2) {
            char fpath[512];
            snprintf(fpath, sizeof fpath, "%s/%s", corpus_dir, fname);
            size_t flen = 0;
            uint8_t *fdata = read_file_all(fpath, &flen);
            assert(fdata != NULL);
            char got_hex[65];
            sha256_bytes(fdata, flen, got_hex);
            free(fdata);
            if (strcmp(got_hex, expected_hex) != 0) {
                fprintf(stderr, "SHA-256 mismatch for %s: got %s expected %s\n", fname, got_hex, expected_hex);
                assert(0);
            }
            checked++;
        }
        line = nl != NULL ? nl + 1 : NULL;
    }
    free(mdata);
    assert(checked == CORPUS_SCENE_COUNT);

    int worst_all = 0;
    for (int i = 0; i < CORPUS_SCENE_COUNT; i++) {
        const corpus_scene *s = &CORPUS_SCENES[i];
        char fpath[512];
        snprintf(fpath, sizeof fpath, "%s/%s", corpus_dir, s->filename);
        int fw = 0, fh = 0;
        uint8_t *frozen = load_pam(fpath, &fw, &fh);
        assert(fw == s->width && fh == s->height);

        size_t sz = (size_t)s->width * (size_t)s->height * 4;
        uint8_t *ref_img = calloc(sz, 1);
        assert(ref_img != NULL);
        render_backdrop_rects(s, ref_img);

        if (s->turn_fb.enabled) {
            /* Unturned fallback fill, followed by turned badge fill. */
            umber_ref_material fb_mat = umber_ref_default_material();
            unpack_straight_rgba(s->turn_fb.fallback_colour, fb_mat.base_colour);
            fb_mat.studio_gain = 0.0f;
            fb_mat.ior = 1.0f;
            fb_mat.dither = 0.0f;
            fb_mat.frost_space = UMBER_REF_FROST_EXACT;
            fb_mat.transmission = 1.0f;
            memcpy(fb_mat.fallback_colour, fb_mat.base_colour, sizeof fb_mat.fallback_colour);
            fb_mat.compat_flags = UMBER_REF_COMPAT_LEGACY_940F6864;
            /* Composite fallback as straight OVER via non-transmissive exact fill. */
            umber_ref_material fill_mat = umber_ref_default_material();
            unpack_straight_rgba(s->turn_fb.fallback_colour, fill_mat.base_colour);
            fill_mat.studio_gain = 0.0f;
            fill_mat.ior = 1.0f;
            fill_mat.dither = 0.0f;
            umber_ref_placement p_fb = {
                .box = {s->box[0], s->box[1], s->box[2], s->box[3]},
                .radii = {s->radii[0], s->radii[1], s->radii[2], s->radii[3]},
                .opacity = 1.0f,
                .viewport = {(float)s->width, (float)s->height},
            };
            for (int y = 0; y < s->height; y++) {
                for (int x = 0; x < s->width; x++) {
                    umber_ref_height_sample hs =
                        umber_ref_eval_height(&fill_mat, &p_fb, (float)x + 0.5f, (float)y + 0.5f);
                    blend_over_unorm8(&ref_img[(size_t)(y * s->width + x) * 4], fill_mat.base_colour, hs.coverage);
                }
            }
            umber_ref_material badge_mat = umber_ref_default_material();
            unpack_straight_rgba(s->turn_fb.badge_colour, badge_mat.base_colour);
            badge_mat.studio_gain = 0.0f;
            badge_mat.ior = 1.0f;
            badge_mat.dither = 0.0f;
            umber_ref_placement p_badge = {
                .box = {s->turn_fb.badge_box[0], s->turn_fb.badge_box[1], s->turn_fb.badge_box[2],
                        s->turn_fb.badge_box[3]},
                .radii = {s->turn_fb.badge_radii[0], s->turn_fb.badge_radii[1], s->turn_fb.badge_radii[2],
                          s->turn_fb.badge_radii[3]},
                .opacity = 1.0f,
                .viewport = {(float)s->width, (float)s->height},
                .turned = true,
                .turn_angle = s->turn_fb.angle,
                .turn_pivot = {s->box[0] + 0.5f * s->box[2], s->box[1] + 0.5f * s->box[3]},
            };
            for (int y = 0; y < s->height; y++) {
                for (int x = 0; x < s->width; x++) {
                    umber_ref_height_sample hs =
                        umber_ref_eval_height(&badge_mat, &p_badge, (float)x + 0.5f, (float)y + 0.5f);
                    blend_over_unorm8(&ref_img[(size_t)(y * s->width + x) * 4], badge_mat.base_colour, hs.coverage);
                }
            }
            (void)fb_mat;
        } else {
            umber_ref_material mat;
            umber_ref_placement place;
            umber_ref_liquid_glass_preset(&s->lens, s->box, s->radii, (float)s->width, (float)s->height, true, &mat,
                                          &place);
            if (s->border.enabled) {
                unpack_straight_rgba(s->border.colour, mat.rim_light_colour);
                unpack_straight_rgba(s->border.colour2, mat.rim_light_colour2);
                mat.rim_light_width = s->border.width;
                mat.rim_light_angle = s->border.angle;
                mat.rim_light_tail = s->border.tail;
            }
            assert(umber_ref_composite_rgba8(ref_img, s->width, s->height, NULL, &mat, NULL, &place, false) == 1);
        }

        int max_diff = 0;
        int diff_px = 0;
        for (size_t p = 0; p < (size_t)s->width * (size_t)s->height; p++) {
            int pd = 0;
            for (int ch = 0; ch < 4; ch++) {
                int d = abs((int)ref_img[4 * p + (size_t)ch] - (int)frozen[4 * p + (size_t)ch]);
                if (d > pd) {
                    pd = d;
                }
            }
            if (pd > 0) {
                diff_px++;
            }
            if (pd > max_diff) {
                max_diff = pd;
            }
        }
        printf("corpus %-20s max_diff=%d diff_px=%d/%d\n", s->name, max_diff, diff_px, s->width * s->height);
        assert(max_diff <= 1);
        if (max_diff > worst_all) {
            worst_all = max_diff;
        }
        free(ref_img);
        free(frozen);
    }
    printf("corpus_parity OK (checked=%d, worst_max_diff=%d)\n", checked, worst_all);
}

static void test_folded_dome_c1(void) {
    /* Witness: rho0 = 16, waist = 8, span = 8, bulge = 1. */
    umber_ref_material mat = umber_ref_default_material();
    mat.bulge = 1.0f;
    mat.refraction = 4.0f;
    umber_ref_placement place = {
        .box = {10.0f, 10.0f, 32.0f, 80.0f},
        .radii = {16.0f, 16.0f, 16.0f, 16.0f},
        .fold = 50.0f,
        .waist = 8.0f,
        .span = 8.0f,
        .opacity = 1.0f,
        .viewport = {100.0f, 100.0f},
    };
    float cx = 26.0f;
    float ys[] = {50.0f, 52.0f, 54.0f, 58.0f, 65.0f};
    for (size_t i = 0; i < sizeof ys / sizeof *ys; i++) {
        umber_ref_height_sample hc = umber_ref_eval_height(&mat, &place, cx, ys[i]);
        umber_ref_height_sample hl = umber_ref_eval_height(&mat, &place, cx - 1e-3f, ys[i]);
        umber_ref_height_sample hr = umber_ref_eval_height(&mat, &place, cx + 1e-3f, ys[i]);
        assert(isfinite(hc.h_dome) && isfinite(hc.grad_dome[0]) && isfinite(hc.grad_dome[1]));
        assert(fabsf(hc.grad_dome[0]) < 1e-6f);
        assert(fabsf(hl.h_dome - hr.h_dome) < 1e-5f);
        assert(fabsf(hl.grad_dome[0] - hr.grad_dome[0]) < 1e-2f);
        assert(fabsf(hl.grad_dome[1] - hr.grad_dome[1]) < 1e-4f);
    }
    /* Pinched boundary |dx| = rho0 - waist = 8 at y = fold must vanish with zero gradient. */
    umber_ref_height_sample hb = umber_ref_eval_height(&mat, &place, cx + 8.0f, 50.0f);
    assert(fabsf(hb.h_dome) < 1e-6f);
    assert(fabsf(hb.grad_dome[0]) < 1e-6f && fabsf(hb.grad_dome[1]) < 1e-6f);

    /* Nearly closed waist: waist = 15.99 on rho0 = 16. */
    place.waist = 15.99f;
    umber_ref_height_sample hn = umber_ref_eval_height(&mat, &place, cx, 50.0f);
    assert(isfinite(hn.h_dome) && isfinite(hn.grad_dome[0]) && isfinite(hn.grad_dome[1]));
    assert(hn.h_dome >= 0.0f && fabsf(hn.grad_dome[0]) < 1e-6f);
    float margin = umber_ref_take_margin(&mat, &place);
    assert(isfinite(margin) && margin > 0.0f);
    printf("folded_dome_c1 OK\n");
}

static void test_unequal_corners_edge_gain(void) {
    /* 20x20 box, r_TL = 0, r_TR = 10, band = 8, reach = 10, rim_curve = 1. */
    umber_ref_material legacy = umber_ref_default_material();
    legacy.rim_band = 8.0f;
    legacy.rim_curve = 1.0f;
    legacy.edge_gain = 1.0f;
    legacy.refraction = -10.0f;
    legacy.compat_flags = UMBER_REF_COMPAT_LEGACY_940F6864;

    umber_ref_material fixed = legacy;
    fixed.compat_flags = UMBER_REF_COMPAT_NONE;

    umber_ref_placement place = {
        .box = {14.0f, 14.0f, 20.0f, 20.0f},
        .radii = {0.0f, 10.0f, 10.0f, 0.0f},
        .opacity = 1.0f,
        .viewport = {48.0f, 48.0f},
    };
    float cx = 24.0f;
    float y_top = 14.5f;
    umber_ref_height_sample ll = umber_ref_eval_height(&legacy, &place, cx - 0.01f, y_top);
    umber_ref_height_sample lr = umber_ref_eval_height(&legacy, &place, cx + 0.01f, y_top);
    float legacy_jump = hypotf(legacy.refraction * (ll.grad_disp[0] - lr.grad_disp[0]),
                               legacy.refraction * (ll.grad_disp[1] - lr.grad_disp[1]));
    assert(legacy_jump > 3.5f);

    umber_ref_height_sample fl = umber_ref_eval_height(&fixed, &place, cx - 0.01f, y_top);
    umber_ref_height_sample fr = umber_ref_eval_height(&fixed, &place, cx + 0.01f, y_top);
    float fixed_jump = hypotf(fixed.refraction * (fl.grad_disp[0] - fr.grad_disp[0]),
                              fixed.refraction * (fl.grad_disp[1] - fr.grad_disp[1]));
    assert(fixed_jump < 0.05f);

    /* Specular normal gradient must remain untapered by edge_gain. */
    umber_ref_material no_gain = fixed;
    no_gain.edge_gain = 0.0f;
    umber_ref_height_sample hg = umber_ref_eval_height(&fixed, &place, 23.0f, y_top);
    umber_ref_height_sample h0 = umber_ref_eval_height(&no_gain, &place, 23.0f, y_top);
    assert(fabsf(hg.grad_normal[0] - h0.grad_normal[0]) < 1e-6f);
    assert(fabsf(hg.grad_normal[1] - h0.grad_normal[1]) < 1e-6f);
    assert(hg.edge_taper < 1.0f);
    printf("unequal_corners_edge_gain OK (legacy_jump=%.2f px, fixed_jump=%.4f px)\n", legacy_jump, fixed_jump);
}

static void test_wide_band_and_sharp_corners(void) {
    /* Wide-band medial tear (band = 22 > rho0 = 12). */
    umber_ref_material legacy = umber_ref_default_material();
    legacy.rim_band = 22.0f;
    legacy.refraction = -20.0f;
    legacy.compat_flags = UMBER_REF_COMPAT_LEGACY_940F6864;

    umber_ref_material fixed = legacy;
    fixed.compat_flags = UMBER_REF_COMPAT_NONE;

    umber_ref_placement p_wide = {
        .box = {14.0f, 20.0f, 52.0f, 24.0f},
        .radii = {12.0f, 12.0f, 12.0f, 12.0f},
        .opacity = 1.0f,
        .viewport = {80.0f, 64.0f},
    };
    umber_ref_height_sample la = umber_ref_eval_height(&legacy, &p_wide, 40.0f, 31.95f);
    umber_ref_height_sample lb = umber_ref_eval_height(&legacy, &p_wide, 40.0f, 32.05f);
    float legacy_tear = fabsf(legacy.refraction * (la.grad_disp[1] - lb.grad_disp[1]));
    assert(legacy_tear > 5.0f);

    umber_ref_height_sample fa = umber_ref_eval_height(&fixed, &p_wide, 40.0f, 31.95f);
    umber_ref_height_sample fb = umber_ref_eval_height(&fixed, &p_wide, 40.0f, 32.05f);
    float fixed_tear = fabsf(fixed.refraction * (fa.grad_disp[1] - fb.grad_disp[1]));
    assert(fixed_tear < 0.05f);

    /* Sharp corners (r = 0 < band = 14) diagonal mitre crease elimination. */
    umber_ref_placement p_sharp = {
        .box = {14.0f, 12.0f, 52.0f, 40.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .opacity = 1.0f,
        .viewport = {80.0f, 64.0f},
    };
    legacy.rim_band = 14.0f;
    fixed.rim_band = 14.0f;
    umber_ref_height_sample sl1 = umber_ref_eval_height(&legacy, &p_sharp, 18.0f - 0.6f, 16.0f + 0.6f);
    umber_ref_height_sample sl2 = umber_ref_eval_height(&legacy, &p_sharp, 18.0f + 0.6f, 16.0f - 0.6f);
    float crease_legacy = hypotf(sl1.grad_normal[0] - sl2.grad_normal[0], sl1.grad_normal[1] - sl2.grad_normal[1]);
    assert(crease_legacy > 0.5f);

    umber_ref_height_sample sf1 = umber_ref_eval_height(&fixed, &p_sharp, 18.0f - 0.6f, 16.0f + 0.6f);
    umber_ref_height_sample sf2 = umber_ref_eval_height(&fixed, &p_sharp, 18.0f + 0.6f, 16.0f - 0.6f);
    float crease_fixed = hypotf(sf1.grad_normal[0] - sf2.grad_normal[0], sf1.grad_normal[1] - sf2.grad_normal[1]);
    assert(crease_fixed < 0.15f);

    /* Sharp outer tip has s_rim < 0, holds unit slope chamfer, and clamps optical thickness >= 0. */
    umber_ref_height_sample tip = umber_ref_eval_height(&fixed, &p_sharp, 14.5f, 12.5f);
    assert(tip.s_rim < 0.0f);
    float tip_slope = hypotf(tip.grad_normal[0], tip.grad_normal[1]);
    assert(fabsf(tip_slope - 1.0f) < 1e-4f);
    assert(fmaxf(tip.height, 0.0f) == 0.0f);
    printf("wide_band_and_sharp_corners OK (tear %.2f->%.4f, crease %.2f->%.4f)\n", legacy_tear, fixed_tear,
           crease_legacy, crease_fixed);
}

static void test_studio_grazing_and_jacobian(void) {
    umber_ref_material mat = umber_ref_default_material();
    mat.roughness = 0.2f;
    mat.studio_gain = 1.0f;
    umber_ref_studio studio = umber_ref_default_studio();
    umber_ref_placement place = {
        .box = {10.0f, 10.0f, 60.0f, 40.0f},
        .radii = {8.0f, 8.0f, 8.0f, 8.0f},
        .opacity = 1.0f,
        .viewport = {120.0f, 90.0f},
    };
    float slopes[] = {0.0f, 0.5f, 0.99f, 1.0f, 1.01f, 1.5f, 2.5f};
    float prev_rgb[3] = {0.0f, 0.0f, 0.0f};
    float rgb_99[3] = {0.0f, 0.0f, 0.0f}, rgb_100[3] = {0.0f, 0.0f, 0.0f}, rgb_101[3] = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < sizeof slopes / sizeof *slopes; i++) {
        float g[2] = {slopes[i], 0.0f};
        float rgb[3];
        umber_ref_eval_studio(&mat, &studio, &place, g, 40.0f, 30.0f, rgb);
        for (int c = 0; c < 3; c++) {
            assert(isfinite(rgb[c]) && rgb[c] >= 0.0f && rgb[c] < 10.0f);
        }
        if (slopes[i] == 0.99f) {
            memcpy(rgb_99, rgb, sizeof rgb);
        } else if (slopes[i] == 1.0f) {
            memcpy(rgb_100, rgb, sizeof rgb);
        } else if (slopes[i] == 1.01f) {
            memcpy(rgb_101, rgb, sizeof rgb);
        }
        memcpy(prev_rgb, rgb, sizeof rgb);
    }
    (void)prev_rgb;
    for (int c = 0; c < 3; c++) {
        assert(fabsf(rgb_99[c] - rgb_100[c]) < 0.05f);
        assert(fabsf(rgb_101[c] - rgb_100[c]) < 0.05f);
    }

    /* Screen anchor vs element anchor differentiation on off-centre placement. */
    umber_ref_placement off_place = place;
    off_place.box[0] = 4.0f;
    off_place.box[1] = 4.0f;
    off_place.box[2] = 24.0f;
    off_place.box[3] = 18.0f;
    float g_key[2] = {0.05f, 0.08f};
    float rgb_screen[3], rgb_elem[3];
    mat.light_anchor = UMBER_REF_ANCHOR_SCREEN;
    umber_ref_eval_studio(&mat, &studio, &off_place, g_key, 16.0f, 13.0f, rgb_screen);
    mat.light_anchor = UMBER_REF_ANCHOR_ELEMENT;
    umber_ref_eval_studio(&mat, &studio, &off_place, g_key, 16.0f, 13.0f, rgb_elem);
    float diff_anchor = fabsf(rgb_screen[0] - rgb_elem[0]) + fabsf(rgb_screen[1] - rgb_elem[1]) +
                        fabsf(rgb_screen[2] - rgb_elem[2]);
    assert(diff_anchor > 1e-2f);

    /* Dome Jacobian diagnostic: non-inverting vs inverted. */
    mat.refraction = 8.0f;
    mat.bulge = 0.4f;
    umber_ref_height_sample j_ok = umber_ref_eval_height(&mat, &place, 40.0f, 30.0f);
    assert(fabsf(j_ok.dome_jacobian - 0.36f) < 1e-5f && j_ok.dome_jacobian > 0.0f);
    mat.refraction = 12.0f;
    mat.bulge = 0.6f;
    umber_ref_height_sample j_inv = umber_ref_eval_height(&mat, &place, 40.0f, 30.0f);
    assert(fabsf(j_inv.dome_jacobian - (-0.44f)) < 1e-5f && j_inv.dome_jacobian < 0.0f);
    printf("studio_grazing_and_jacobian OK\n");
}

static void test_copy_only_alpha_and_materials(void) {
    const int W = 48, H = 48;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *bg = calloc(sz, 1);
    assert(bg != NULL);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            uint8_t *px = &bg[(size_t)(y * W + x) * 4];
            if (x >= 24 && y >= 16 && y < 32) {
                /* Punched clear hole: (0,0,0,0). */
                memset(px, 0, 4);
            } else {
                /* Half-alpha premultiplied white: (128,128,128,128). */
                px[0] = 128;
                px[1] = 128;
                px[2] = 128;
                px[3] = 128;
            }
        }
    }

    /* 1. Copy-only frost == 0 identity and transparent destination-alpha preservation. */
    umber_ref_material clear_mat = umber_ref_default_material();
    clear_mat.transmission = 1.0f;
    clear_mat.frost = 0.0f;
    clear_mat.ior = 1.0f;
    clear_mat.studio_gain = 0.0f;
    clear_mat.dither = 0.0f;
    umber_ref_placement place = {
        .box = {8.0f, 8.0f, 32.0f, 32.0f},
        .radii = {6.0f, 6.0f, 6.0f, 6.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_take take = {0};
    assert(umber_ref_take_filter(bg, W, H, &clear_mat, &place, false, &take) == 1);
    assert(take.copy_only && take.factor == 1 && take.sigma == 0.0f && take.radius == 0.0f);
    umber_ref_take_free(&take);

    uint8_t *dst_corr = malloc(sz);
    uint8_t *dst_leg = malloc(sz);
    assert(dst_corr != NULL && dst_leg != NULL);
    memcpy(dst_corr, bg, sz);
    memcpy(dst_leg, bg, sz);
    assert(umber_ref_composite_rgba8(dst_corr, W, H, NULL, &clear_mat, NULL, &place, false) == 1);
    /* Corrected mode preserves half-alpha white and punched transparent hole exactly. */
    const uint8_t *half_px = &dst_corr[(size_t)(24 * W + 16) * 4];
    const uint8_t *hole_px = &dst_corr[(size_t)(24 * W + 30) * 4];
    assert(abs((int)half_px[0] - 128) <= 1 && half_px[3] == 128);
    assert(hole_px[0] == 0 && hole_px[1] == 0 && hole_px[2] == 0 && hole_px[3] == 0);

    /* Legacy OVER mode turns punched transparent hole opaque. */
    umber_ref_material leg_mat = clear_mat;
    leg_mat.frost_space = UMBER_REF_FROST_EXACT;
    leg_mat.compat_flags = UMBER_REF_COMPAT_LEGACY_940F6864;
    leg_mat.tint[0] = 0.5f;
    leg_mat.tint[1] = 0.5f;
    leg_mat.tint[2] = 0.5f;
    leg_mat.tint[3] = 0.5f;
    assert(umber_ref_composite_rgba8(dst_leg, W, H, NULL, &leg_mat, NULL, &place, false) == 1);
    const uint8_t *leg_hole = &dst_leg[(size_t)(24 * W + 30) * 4];
    assert(leg_hole[3] == 255 && leg_hole[0] > 50);

    /* 2. Material-intrinsic opaque fallback preserves shadow, absorption, specular and rim light. */
    umber_ref_studio studio = umber_ref_default_studio();
    umber_ref_material fb_mat = umber_ref_default_material();
    fb_mat.transmission = 1.0f;
    fb_mat.frost = 2.0f;
    fb_mat.refraction = -8.0f;
    fb_mat.rim_band = 8.0f;
    fb_mat.elevation = 6.0f;
    fb_mat.absorption[0] = 0.0f;
    fb_mat.absorption[1] = 0.05f;
    fb_mat.absorption[2] = 0.10f;
    fb_mat.fallback_colour[0] = 0.85f;
    fb_mat.fallback_colour[1] = 0.85f;
    fb_mat.fallback_colour[2] = 0.85f;
    fb_mat.fallback_colour[3] = 1.0f;
    fb_mat.rim_light_colour[0] = 1.0f;
    fb_mat.rim_light_colour[1] = 1.0f;
    fb_mat.rim_light_colour[2] = 1.0f;
    fb_mat.rim_light_colour[3] = 0.9f;
    fb_mat.rim_light_width = 2.0f;
    fb_mat.dither = 0.0f;

    uint8_t *fb_dst = malloc(sz);
    assert(fb_dst != NULL);
    memset(fb_dst, 240, sz);
    umber_ref_placement fb_place = place;
    fb_place.force_fallback = true;
    assert(umber_ref_composite_rgba8(fb_dst, W, H, NULL, &fb_mat, &studio, &fb_place, false) == 1);
    /* Shadow darkens pixels below the box (y = 42, x = 24). */
    assert(fb_dst[(size_t)(42 * W + 24) * 4] < 235);
    /* Centre shows warm-absorbed fallback (R > B). */
    const uint8_t *fb_mid = &fb_dst[(size_t)(24 * W + 24) * 4];
    assert(fb_mid[3] == 255 && fb_mid[0] > fb_mid[2] + 10);

    /* 3. Opaque metallic, matte, emissive + additive glow, and Beer-Lambert absorbing glass. */
    umber_ref_material metal = umber_ref_default_material();
    metal.base_colour[0] = 0.95f;
    metal.base_colour[1] = 0.72f;
    metal.base_colour[2] = 0.25f;
    metal.metallic = 1.0f;
    metal.roughness = 0.12f;
    metal.bulge = 0.35f;
    metal.dither = 0.0f;
    float m_src[4], m_cov = 0.0f;
    umber_ref_eval_pixel(&metal, &studio, &place, NULL, 24.5f, 24.5f, m_src, &m_cov);
    assert(m_cov == 1.0f && m_src[0] > m_src[2]);

    umber_ref_material matte = umber_ref_default_material();
    matte.base_colour[0] = 0.2f;
    matte.base_colour[1] = 0.4f;
    matte.base_colour[2] = 0.85f;
    matte.metallic = 0.0f;
    matte.roughness = 0.9f;
    matte.dither = 0.0f;
    float mt_src[4], mt_cov = 0.0f;
    umber_ref_eval_pixel(&matte, &studio, &place, NULL, 24.5f, 24.5f, mt_src, &mt_cov);
    assert(mt_cov == 1.0f && mt_src[2] > mt_src[0]);

    umber_ref_material em = umber_ref_default_material();
    em.base_colour[0] = 0.05f;
    em.base_colour[1] = 0.05f;
    em.base_colour[2] = 0.05f;
    em.studio_gain = 0.0f;
    em.emission[0] = 0.1f;
    em.emission[1] = 0.85f;
    em.emission[2] = 1.0f;
    em.emission[3] = 0.9f;
    em.emission_glow = 10.0f;
    em.dither = 0.0f;
    uint8_t *em_dst = calloc(sz, 1);
    assert(em_dst != NULL);
    for (int i = 0; i < W * H; i++) {
        em_dst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(em_dst, W, H, NULL, &em, NULL, &place, false) == 1);
    /* Outer glow brightens pixels outside box (x = 5, y = 24). */
    assert(em_dst[(size_t)(24 * W + 5) * 4 + 2] > 20);
    /* Interior is brightly lit cyan. */
    assert(em_dst[(size_t)(24 * W + 24) * 4 + 2] > 200);

    umber_ref_material beer = umber_ref_default_material();
    beer.transmission = 1.0f;
    beer.frost = 0.0f;
    beer.ior = 1.0f;
    beer.studio_gain = 0.0f;
    beer.bulge = 0.8f;
    beer.absorption[0] = 0.01f;
    beer.absorption[1] = 0.08f;
    beer.absorption[2] = 0.20f;
    beer.dither = 0.0f;
    uint8_t *beer_dst = malloc(sz);
    assert(beer_dst != NULL);
    memset(beer_dst, 255, sz);
    assert(umber_ref_composite_rgba8(beer_dst, W, H, NULL, &beer, NULL, &place, false) == 1);
    const uint8_t *b_edge = &beer_dst[(size_t)(24 * W + 9) * 4];
    const uint8_t *b_mid = &beer_dst[(size_t)(24 * W + 24) * 4];
    /* Thicker centre absorbs more blue than thin edge and shifts warm (R > B). */
    assert(b_mid[2] < b_edge[2] && b_mid[0] > b_mid[2] + 30);

    free(bg);
    free(dst_corr);
    free(dst_leg);
    free(fb_dst);
    free(em_dst);
    free(beer_dst);
    printf("copy_only_alpha_and_materials OK\n");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s CORPUS_DIR\n", argv[0]);
        return 2;
    }
    test_manifest_and_corpus_parity(argv[1]);
    test_folded_dome_c1();
    test_unequal_corners_edge_gain();
    test_wide_band_and_sharp_corners();
    test_studio_grazing_and_jacobian();
    test_copy_only_alpha_and_materials();
    printf("test_material_ref OK\n");
    return 0;
}
