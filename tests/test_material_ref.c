/* Normative scalar reference tests: frozen 940f6864 corpus parity, SHA-256 manifest, and algebraic witnesses. */
#include "corpus_scenes.h"
#include "material_ref.h"

#include <assert.h>
#include <float.h>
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

typedef uint8_t *(*fixture_read_fn)(void *ctx, const char *filename, size_t *out_len);

static uint8_t *read_fixture_from_dir(void *ctx, const char *filename, size_t *out_len) {
    const char *corpus_dir = (const char *)ctx;
    char fpath[512];
    snprintf(fpath, sizeof fpath, "%s/%s", corpus_dir, filename);
    return read_file_all(fpath, out_len);
}

static bool is_lower_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

static int find_corpus_scene(const char *fname) {
    for (int i = 0; i < CORPUS_SCENE_COUNT; i++) {
        if (strcmp(CORPUS_SCENES[i].filename, fname) == 0) {
            return i;
        }
    }
    return -1;
}

static bool verify_corpus_manifest_ex(const char *mdata, size_t mlen, fixture_read_fn reader, void *ctx) {
    if (mdata == NULL || mlen == 0 || reader == NULL) {
        return false;
    }
    bool seen[CORPUS_SCENE_COUNT] = {false};
    int seen_count = 0;
    size_t pos = 0;
    while (pos < mlen) {
        const char *line = mdata + pos;
        size_t line_len = 0;
        while (pos + line_len < mlen && line[line_len] != '\n') {
            if (line[line_len] == '\0' || line[line_len] == '\r') {
                return false;
            }
            line_len++;
        }
        pos += line_len + (pos + line_len < mlen ? 1 : 0);
        if (line_len < 67 || line[64] != ' ' || line[65] != ' ') {
            return false;
        }
        for (size_t i = 0; i < 64; i++) {
            if (!is_lower_hex(line[i])) {
                return false;
            }
        }
        size_t name_len = line_len - 66;
        if (name_len == 0 || name_len >= 128) {
            return false;
        }
        char fname[128];
        memcpy(fname, line + 66, name_len);
        fname[name_len] = '\0';
        for (size_t i = 0; i < name_len; i++) {
            if (fname[i] == ' ' || fname[i] == '\t' || fname[i] == '/') {
                return false;
            }
        }
        int idx = find_corpus_scene(fname);
        if (idx < 0 || seen[idx]) {
            return false;
        }
        seen[idx] = true;
        seen_count++;
        size_t flen = 0;
        uint8_t *fdata = reader(ctx, fname, &flen);
        if (fdata == NULL) {
            return false;
        }
        char got_hex[65];
        sha256_bytes(fdata, flen, got_hex);
        free(fdata);
        if (memcmp(got_hex, line, 64) != 0) {
            return false;
        }
    }
    if (seen_count != CORPUS_SCENE_COUNT) {
        return false;
    }
    for (int i = 0; i < CORPUS_SCENE_COUNT; i++) {
        if (!seen[i]) {
            return false;
        }
    }
    return true;
}

typedef struct corrupt_reader_ctx {
    const char *corpus_dir;
    const char *target_file;
} corrupt_reader_ctx;

static uint8_t *read_fixture_corrupt_one_byte(void *ctx, const char *filename, size_t *out_len) {
    const corrupt_reader_ctx *c = (const corrupt_reader_ctx *)ctx;
    uint8_t *buf = read_fixture_from_dir((void *)c->corpus_dir, filename, out_len);
    if (buf != NULL && strcmp(filename, c->target_file) == 0 && *out_len > 0) {
        buf[*out_len - 1] ^= 0x01u;
    }
    return buf;
}

static void test_manifest_negative_controls(const char *corpus_dir, const char *valid_manifest, size_t valid_len) {
    /* 1. Duplicate entry replacing another scene (same line count) must fail. */
    const char *first_nl = strchr(valid_manifest, '\n');
    assert(first_nl != NULL);
    size_t first_len = (size_t)(first_nl - valid_manifest) + 1;
    const char *last_nl = valid_manifest + valid_len - 1;
    assert(*last_nl == '\n');
    const char *prev_nl = last_nl - 1;
    while (prev_nl > valid_manifest && *prev_nl != '\n') {
        prev_nl--;
    }
    assert(*prev_nl == '\n');
    size_t prefix_len = (size_t)(prev_nl - valid_manifest) + 1;

    char *dup = malloc(prefix_len + first_len + 1);
    assert(dup != NULL);
    memcpy(dup, valid_manifest, prefix_len);
    memcpy(dup + prefix_len, valid_manifest, first_len);
    dup[prefix_len + first_len] = '\0';
    assert(!verify_corpus_manifest_ex(dup, prefix_len + first_len, read_fixture_from_dir, (void *)corpus_dir));
    free(dup);

    /* 2. Missing scene (drop last line) must fail. */
    assert(!verify_corpus_manifest_ex(valid_manifest, prefix_len, read_fixture_from_dir, (void *)corpus_dir));

    /* 3. Unknown / renamed filename must fail. */
    char *renamed = malloc(valid_len + 16);
    assert(renamed != NULL);
    memcpy(renamed, valid_manifest, valid_len + 1);
    char *pos_name = strstr(renamed, "09_turned_fallback.pam");
    assert(pos_name != NULL);
    memcpy(pos_name, "99_unknown_fixture.pam", 22);
    assert(!verify_corpus_manifest_ex(renamed, valid_len, read_fixture_from_dir, (void *)corpus_dir));
    free(renamed);

    /* 4. Malformed hex (uppercase, non-hex, short digest, wrong separator, extra blank line) must fail. */
    char *bad_hex = malloc(valid_len + 4);
    assert(bad_hex != NULL);
    memcpy(bad_hex, valid_manifest, valid_len + 1);
    bad_hex[0] = 'A';
    assert(!verify_corpus_manifest_ex(bad_hex, valid_len, read_fixture_from_dir, (void *)corpus_dir));
    bad_hex[0] = 'g';
    assert(!verify_corpus_manifest_ex(bad_hex, valid_len, read_fixture_from_dir, (void *)corpus_dir));
    memcpy(bad_hex, valid_manifest, valid_len + 1);
    bad_hex[65] = '\t';
    assert(!verify_corpus_manifest_ex(bad_hex, valid_len, read_fixture_from_dir, (void *)corpus_dir));
    memcpy(bad_hex, valid_manifest, valid_len + 1);
    bad_hex[valid_len] = '\n';
    bad_hex[valid_len + 1] = '\0';
    assert(!verify_corpus_manifest_ex(bad_hex, valid_len + 1, read_fixture_from_dir, (void *)corpus_dir));
    free(bad_hex);

    /* 5. 1-byte PAM corruption must fail digest authentication. */
    corrupt_reader_ctx cctx = {.corpus_dir = corpus_dir, .target_file = CORPUS_SCENES[0].filename};
    assert(!verify_corpus_manifest_ex(valid_manifest, valid_len, read_fixture_corrupt_one_byte, &cctx));
    printf("manifest_negative_controls OK\n");
}

static void test_manifest_and_corpus_parity(const char *corpus_dir) {
    char mpath[512];
    snprintf(mpath, sizeof mpath, "%s/MANIFEST.sha256", corpus_dir);
    size_t mlen = 0;
    uint8_t *mdata = read_file_all(mpath, &mlen);
    assert(mdata != NULL && mlen > 0);
    assert(verify_corpus_manifest_ex((const char *)mdata, mlen, read_fixture_from_dir, (void *)corpus_dir));
    test_manifest_negative_controls(corpus_dir, (const char *)mdata, mlen);
    free(mdata);
    int checked = CORPUS_SCENE_COUNT;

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
    assert(crease_fixed < 0.30f);
    umber_ref_height_sample sf_lo = umber_ref_eval_height(&fixed, &p_sharp, 18.0f - 0.05f, 16.0f + 0.05f);
    umber_ref_height_sample sf_hi = umber_ref_eval_height(&fixed, &p_sharp, 18.0f + 0.05f, 16.0f - 0.05f);
    float crease_tight =
        hypotf(sf_lo.grad_normal[0] - sf_hi.grad_normal[0], sf_lo.grad_normal[1] - sf_hi.grad_normal[1]);
    assert(crease_tight < 0.025f && crease_tight < 0.15f * crease_fixed);

    /* Smooth default at sharp outer tip extends the Lp super-ellipse slope beyond 1 and clamps optical thickness >= 0. */
    umber_ref_height_sample tip = umber_ref_eval_height(&fixed, &p_sharp, 14.5f, 12.5f);
    float tip_slope = hypotf(tip.grad_normal[0], tip.grad_normal[1]);
    assert(tip_slope > 1.0f && tip_slope <= 1.70f);
    assert(tip.h_rim < 0.0f && fmaxf(tip.height, 0.0f) == 0.0f);

    /* Mitred opt-in restores crisp 45-degree diagonal facet while keeping wide-band clamp (Fix A). */
    umber_ref_material mitred = fixed;
    mitred.mitred_corners = true;
    umber_ref_height_sample ma = umber_ref_eval_height(&mitred, &p_wide, 40.0f, 31.95f);
    umber_ref_height_sample mb = umber_ref_eval_height(&mitred, &p_wide, 40.0f, 32.05f);
    assert(fabsf(mitred.refraction * (ma.grad_disp[1] - mb.grad_disp[1])) < 0.05f);
    umber_ref_height_sample sm1 = umber_ref_eval_height(&mitred, &p_sharp, 18.0f - 0.6f, 16.0f + 0.6f);
    umber_ref_height_sample sm2 = umber_ref_eval_height(&mitred, &p_sharp, 18.0f + 0.6f, 16.0f - 0.6f);
    float crease_mitred = hypotf(sm1.grad_normal[0] - sm2.grad_normal[0], sm1.grad_normal[1] - sm2.grad_normal[1]);
    assert(crease_mitred > 0.5f);
    umber_ref_height_sample mtip = umber_ref_eval_height(&mitred, &p_sharp, 14.5f, 12.5f);
    assert(mtip.s_rim > 0.0f && hypotf(mtip.grad_normal[0], mtip.grad_normal[1]) <= 1.0f);
    printf("wide_band_and_sharp_corners OK (tear %.2f->%.4f, crease %.2f->%.4f, mitred %.2f)\n", legacy_tear,
           fixed_tear, crease_legacy, crease_fixed, crease_mitred);
}

static void test_corner_bevel_modes(void) {
    /* 1. Smooth default vs mitred opt-in across r = 0, 6, 11 (band = 14) and continuity into r = 14. */
    umber_ref_material smooth = umber_ref_default_material();
    smooth.transmission = 1.0f;
    smooth.frost = 0.5f;
    smooth.refraction = -14.0f;
    smooth.rim_band = 14.0f;
    smooth.rim_curve = 0.5f;
    smooth.edge_gain = 0.8f;
    smooth.rim_scatter = 6.0f;
    smooth.studio_gain = 1.0f;
    smooth.dither = 0.0f;
    umber_ref_material mitred = smooth;
    mitred.mitred_corners = true;

    const float tight_radii[3] = {0.0f, 6.0f, 11.0f};
    for (int i = 0; i < 3; i++) {
        float r = tight_radii[i];
        umber_ref_placement pl = {
            .box = {14.0f, 12.0f, 52.0f, 40.0f},
            .radii = {r, r, r, r},
            .opacity = 1.0f,
            .viewport = {80.0f, 64.0f},
        };
        float diag_x = 14.0f + 5.0f;
        float diag_y = 12.0f + 5.0f;
        umber_ref_height_sample sa = umber_ref_eval_height(&smooth, &pl, diag_x - 0.25f, diag_y + 0.25f);
        umber_ref_height_sample sb = umber_ref_eval_height(&smooth, &pl, diag_x + 0.25f, diag_y - 0.25f);
        float smooth_step = hypotf(sa.grad_rim[0] - sb.grad_rim[0], sa.grad_rim[1] - sb.grad_rim[1]);
        umber_ref_height_sample sa_t = umber_ref_eval_height(&smooth, &pl, diag_x - 0.025f, diag_y + 0.025f);
        umber_ref_height_sample sb_t = umber_ref_eval_height(&smooth, &pl, diag_x + 0.025f, diag_y - 0.025f);
        float smooth_tight = hypotf(sa_t.grad_rim[0] - sb_t.grad_rim[0], sa_t.grad_rim[1] - sb_t.grad_rim[1]);
        assert(isfinite(smooth_step) && smooth_step < 0.10f && smooth_tight < 0.01f);
        umber_ref_height_sample ma = umber_ref_eval_height(&mitred, &pl, diag_x - 0.25f, diag_y + 0.25f);
        umber_ref_height_sample mb = umber_ref_eval_height(&mitred, &pl, diag_x + 0.25f, diag_y - 0.25f);
        float mitre_step = hypotf(ma.grad_rim[0] - mb.grad_rim[0], ma.grad_rim[1] - mb.grad_rim[1]);
        float mode_diff = hypotf(sa.grad_rim[0] - ma.grad_rim[0], sa.grad_rim[1] - ma.grad_rim[1]);
        assert(mode_diff > 0.01f);
        if (r == 0.0f) {
            assert(mitre_step > 0.25f);
        }
    }

    /* Continuity as r approaches band_eff from below (13.999 -> 14.0 -> 14.001). */
    umber_ref_placement p_lo = {
        .box = {14.0f, 12.0f, 52.0f, 40.0f},
        .radii = {13.999f, 13.999f, 13.999f, 13.999f},
        .opacity = 1.0f,
        .viewport = {80.0f, 64.0f},
    };
    umber_ref_placement p_at = p_lo;
    p_at.radii[0] = p_at.radii[1] = p_at.radii[2] = p_at.radii[3] = 14.0f;
    umber_ref_height_sample h_lo = umber_ref_eval_height(&smooth, &p_lo, 19.5f, 17.5f);
    umber_ref_height_sample h_at = umber_ref_eval_height(&smooth, &p_at, 19.5f, 17.5f);
    assert(fabsf(h_lo.h_rim - h_at.h_rim) < 1e-2f);
    assert(hypotf(h_lo.grad_rim[0] - h_at.grad_rim[0], h_lo.grad_rim[1] - h_at.grad_rim[1]) < 1e-3f);
    assert(hypotf(h_lo.disp_rim[0] - h_at.disp_rim[0], h_lo.disp_rim[1] - h_at.disp_rim[1]) < 1e-3f);
    assert(hypotf(h_lo.smear_dir[0] - h_at.smear_dir[0], h_lo.smear_dir[1] - h_at.smear_dir[1]) < 1e-2f);

    /* 2. Unequal corners {0, 16, 16, 6} with edge_gain > 0: continuous across lx = 0 and ly = 0 in both modes. */
    umber_ref_placement p_uneq = {
        .box = {10.0f, 10.0f, 60.0f, 44.0f},
        .radii = {0.0f, 16.0f, 16.0f, 6.0f},
        .opacity = 1.0f,
        .viewport = {80.0f, 64.0f},
    };
    const umber_ref_material *modes[2] = {&smooth, &mitred};
    for (int m = 0; m < 2; m++) {
        float cx = 40.0f, cy = 32.0f;
        /* Top and bottom midlines (lx = 0). */
        float y_edges[2] = {12.5f, 51.5f};
        for (int e = 0; e < 2; e++) {
            umber_ref_height_sample hl = umber_ref_eval_height(modes[m], &p_uneq, cx - 0.005f, y_edges[e]);
            umber_ref_height_sample hr = umber_ref_eval_height(modes[m], &p_uneq, cx + 0.005f, y_edges[e]);
            assert(fabsf(hl.h_rim - hr.h_rim) < 1e-3f);
            assert(fabsf(hl.edge_taper - hr.edge_taper) < 1e-3f);
            assert(hypotf(hl.grad_rim[0] - hr.grad_rim[0], hl.grad_rim[1] - hr.grad_rim[1]) < 1e-3f);
            assert(hypotf(hl.disp_rim[0] - hr.disp_rim[0], hl.disp_rim[1] - hr.disp_rim[1]) < 1e-3f);
            assert(hypotf(hl.smear_dir[0] - hr.smear_dir[0], hl.smear_dir[1] - hr.smear_dir[1]) < 1e-2f);
        }
        /* Left and right midlines (ly = 0). */
        float x_edges[2] = {12.5f, 67.5f};
        for (int e = 0; e < 2; e++) {
            umber_ref_height_sample ht = umber_ref_eval_height(modes[m], &p_uneq, x_edges[e], cy - 0.005f);
            umber_ref_height_sample hb = umber_ref_eval_height(modes[m], &p_uneq, x_edges[e], cy + 0.005f);
            assert(fabsf(ht.h_rim - hb.h_rim) < 1e-3f);
            assert(fabsf(ht.edge_taper - hb.edge_taper) < 1e-3f);
            assert(hypotf(ht.grad_rim[0] - hb.grad_rim[0], ht.grad_rim[1] - hb.grad_rim[1]) < 1e-3f);
            assert(hypotf(ht.disp_rim[0] - hb.disp_rim[0], ht.disp_rim[1] - hb.disp_rim[1]) < 1e-3f);
            assert(hypotf(ht.smear_dir[0] - hb.smear_dir[0], ht.smear_dir[1] - hb.smear_dir[1]) < 1e-2f);
        }
    }

    /* 3. Folded tight corner (waist > 0, r < band): finite, smooth, and matches unfolded outside fold span. */
    umber_ref_placement p_fold = {
        .box = {16.0f, 8.0f, 48.0f, 64.0f},
        .radii = {4.0f, 4.0f, 4.0f, 4.0f},
        .fold = 22.0f,
        .waist = 6.0f,
        .span = 16.0f,
        .opacity = 1.0f,
        .viewport = {80.0f, 80.0f},
    };
    umber_ref_placement p_unfold = p_fold;
    p_unfold.waist = 0.0f;
    umber_ref_height_sample f_in = umber_ref_eval_height(&smooth, &p_fold, 21.5f, 13.5f);
    umber_ref_height_sample f_out = umber_ref_eval_height(&smooth, &p_fold, 21.5f, 66.5f);
    umber_ref_height_sample u_out = umber_ref_eval_height(&smooth, &p_unfold, 21.5f, 66.5f);
    assert(isfinite(f_in.h_rim) && isfinite(f_in.grad_rim[0]) && isfinite(f_in.grad_rim[1]));
    assert(isfinite(f_in.disp_rim[0]) && isfinite(f_in.disp_rim[1]) && isfinite(f_in.smear_dir[0]));
    assert(fabsf(f_out.grad_rim[0] - u_out.grad_rim[0]) < 1e-6f &&
           fabsf(f_out.grad_rim[1] - u_out.grad_rim[1]) < 1e-6f);

    /* 4. Byte-identical output when every corner satisfies r_i >= band_eff. */
    const int W = 80, H = 64;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *img_smooth = malloc(sz);
    uint8_t *img_mitred = malloc(sz);
    assert(img_smooth != NULL && img_mitred != NULL);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            uint8_t *p0 = &img_smooth[(size_t)(y * W + x) * 4];
            p0[0] = (uint8_t)((x * 3) & 255);
            p0[1] = (uint8_t)((y * 4) & 255);
            p0[2] = (uint8_t)(((x + y) * 2) & 255);
            p0[3] = 255;
        }
    }
    memcpy(img_mitred, img_smooth, sz);
    umber_ref_placement p_wide_r = {
        .box = {10.0f, 10.0f, 60.0f, 44.0f},
        .radii = {14.0f, 16.0f, 18.0f, 20.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_studio studio = umber_ref_default_studio();
    assert(umber_ref_composite_rgba8(img_smooth, W, H, NULL, &smooth, &studio, &p_wide_r, false) == 1);
    assert(umber_ref_composite_rgba8(img_mitred, W, H, NULL, &mitred, &studio, &p_wide_r, false) == 1);
    assert(memcmp(img_smooth, img_mitred, sz) == 0);
    free(img_smooth);
    free(img_mitred);

    /* 5. Take margin: unchanged when r_i >= band_eff or mitred; 1.70/1.35-scaled when smooth with any r_i < band_eff. */
    float m_wide_smooth = umber_ref_take_margin(&smooth, &p_wide_r);
    float m_wide_mitred = umber_ref_take_margin(&mitred, &p_wide_r);
    assert(m_wide_smooth == 20.0f && m_wide_mitred == 20.0f);
    float m_tight_mitred = umber_ref_take_margin(&mitred, &p_uneq);
    float m_tight_smooth = umber_ref_take_margin(&smooth, &p_uneq);
    assert(m_tight_mitred == 20.0f && m_tight_smooth == 32.0f);

    /* 6. Folded tight-corner take bound: actual taps stay strictly within 1.70/1.35 planned margin across curves. */
    umber_ref_placement p_fold_tight = {
        .box = {30.0f, 80.0f, 48.0f, 40.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .fold = 80.0f,
        .waist = 8.0f,
        .span = 1.0f,
        .opacity = 1.0f,
        .viewport = {160.0f, 144.0f},
    };
    const float curves[3] = {0.0f, 0.5f, 1.0f};
    for (int ci = 0; ci < 3; ci++) {
        umber_ref_material mf = umber_ref_default_material();
        mf.transmission = 1.0f;
        mf.rim_band = 14.0f;
        mf.rim_curve = curves[ci];
        mf.refraction = -20.0f;
        mf.rim_scatter = 1.0f;
        mf.studio_gain = 0.0f;
        mf.dither = 0.0f;
        umber_ref_height_sample hf = umber_ref_eval_height(&mf, &p_fold_tight, 35.5f, 80.5f);
        float grad_mag = hypotf(hf.disp_rim[0], hf.disp_rim[1]);
        float scat_mag = hypotf(hf.smear_dir[0], hf.smear_dir[1]);
        float planned = umber_ref_take_margin(&mf, &p_fold_tight);
        assert(grad_mag < 1.70f && scat_mag < 1.35f);
        assert(fabsf(mf.refraction) * grad_mag + scat_mag <= planned);
        assert(planned == 36.0f);
        mf.mitred_corners = true;
        assert(umber_ref_take_margin(&mf, &p_fold_tight) == 21.0f);
    }

    /* 7. Folded unequal midline continuity across lx = 0 under subpixel translation. */
    umber_ref_placement p_fseam = {
        .box = {30.5f, 59.875f, 48.0f, 40.0f},
        .radii = {0.0f, 16.0f, 16.0f, 6.0f},
        .fold = 63.875f,
        .waist = 22.0f,
        .span = 12.0f,
        .opacity = 1.0f,
        .viewport = {160.0f, 144.0f},
    };
    for (int m = 0; m < 2; m++) {
        umber_ref_material ms = umber_ref_default_material();
        ms.transmission = 1.0f;
        ms.rim_band = 14.0f;
        ms.rim_curve = 0.5f;
        ms.edge_gain = 1.0f;
        ms.refraction = -20.0f;
        ms.rim_scatter = 1.0f;
        ms.studio_gain = 0.0f;
        ms.dither = 0.0f;
        ms.mitred_corners = m != 0;
        umber_ref_placement pa = p_fseam, pb = p_fseam;
        pa.box[0] = 30.5f + 0.0001f;
        pb.box[0] = 30.5f - 0.0001f;
        umber_ref_height_sample ha = umber_ref_eval_height(&ms, &pa, 54.5f, 70.5f);
        umber_ref_height_sample hb = umber_ref_eval_height(&ms, &pb, 54.5f, 70.5f);
        assert(fabsf(ha.coverage - hb.coverage) < 1e-4f);
        assert(hypotf(ha.grad_rim[0] - hb.grad_rim[0], ha.grad_rim[1] - hb.grad_rim[1]) < 1e-4f);
        assert(hypotf(ha.disp_rim[0] - hb.disp_rim[0], ha.disp_rim[1] - hb.disp_rim[1]) < 1e-4f);
    }

    /* 8. Unequal wide-quadrant byte identity: wide quadrants (r_q >= band_eff) match across smooth and mitred. */
    {
        const int UW = 96, UH = 96;
        size_t usz = (size_t)UW * (size_t)UH * 4;
        uint8_t *bg = malloc(usz);
        uint8_t *os = malloc(usz);
        uint8_t *om = malloc(usz);
        assert(bg && os && om);
        for (int y = 0; y < UH; y++) {
            for (int x = 0; x < UW; x++) {
                uint8_t *q = &bg[(size_t)(y * UW + x) * 4];
                q[0] = (uint8_t)((y * 7) & 255);
                q[1] = (uint8_t)((x * 5) & 255);
                q[2] = (uint8_t)(((x + y) * 3) & 255);
                q[3] = 255;
            }
        }
        memcpy(os, bg, usz);
        memcpy(om, bg, usz);
        umber_ref_placement pu = {
            .box = {16.0f, 20.0f, 64.0f, 56.0f},
            .radii = {0.0f, 16.0f, 16.0f, 6.0f},
            .opacity = 1.0f,
            .viewport = {(float)UW, (float)UH},
        };
        umber_ref_material mu = umber_ref_default_material();
        mu.transmission = 1.0f;
        mu.rim_band = 14.0f;
        mu.rim_curve = 0.5f;
        mu.edge_gain = 1.0f;
        mu.refraction = -20.0f;
        mu.rim_scatter = 1.0f;
        mu.studio_gain = 0.0f;
        mu.dither = 0.0f;
        mu.frost_space = UMBER_REF_FROST_EXACT;
        assert(umber_ref_composite_rgba8(os, UW, UH, bg, &mu, &studio, &pu, false) == 1);
        mu.mitred_corners = true;
        assert(umber_ref_composite_rgba8(om, UW, UH, bg, &mu, &studio, &pu, false) == 1);
        for (int y = 0; y < UH; y++) {
            for (int x = 48; x < UW; x++) {
                size_t off = (size_t)(y * UW + x) * 4;
                assert(memcmp(&os[off], &om[off], 4) == 0);
            }
        }
        free(om);
        free(os);
        free(bg);
    }

    /* 9. Intermediate-radius tangency C^2 convergence: one-sided d(grad_x)/dx converges to 0 from both sides. */
    {
        umber_ref_placement pt = {
            .box = {20.0f, 24.0f, 56.0f, 48.0f},
            .radii = {6.0f, 6.0f, 6.0f, 6.0f},
            .opacity = 1.0f,
            .viewport = {160.0f, 144.0f},
        };
        umber_ref_material mt = umber_ref_default_material();
        mt.transmission = 1.0f;
        mt.rim_band = 14.0f;
        mt.rim_curve = 0.5f;
        mt.studio_gain = 0.0f;
        mt.dither = 0.0f;
        float prev_d2 = 1.0f;
        for (float e = 0.125f; e > 0.003f; e *= 0.5f) {
            umber_ref_height_sample ha = umber_ref_eval_height(&mt, &pt, 34.0f - e, 29.0f);
            umber_ref_height_sample hb = umber_ref_eval_height(&mt, &pt, 34.0f, 29.0f);
            umber_ref_height_sample hc = umber_ref_eval_height(&mt, &pt, 34.0f + e, 29.0f);
            assert(hb.coverage == 1.0f);
            float d2_arc = fabsf((hb.grad_rim[0] - ha.grad_rim[0]) / e);
            float d2_str = fabsf((hc.grad_rim[0] - hb.grad_rim[0]) / e);
            assert(d2_str == 0.0f && d2_arc < prev_d2);
            prev_d2 = d2_arc;
        }
        assert(prev_d2 < 1e-5f);
    }
    printf("corner_bevel_modes OK (margin wide=%.0f mitred=%.0f smooth_tight=%.0f)\n", m_wide_smooth, m_tight_mitred,
           m_tight_smooth);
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
    float diff_anchor =
        fabsf(rgb_screen[0] - rgb_elem[0]) + fabsf(rgb_screen[1] - rgb_elem[1]) + fabsf(rgb_screen[2] - rgb_elem[2]);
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

static void test_edge_gain_all_sides_and_short_tangency(void) {
    /* 1. 32x20 box: both long (top/bottom) and short (left/right) straight sides taper smoothly. */
    umber_ref_material mat = umber_ref_default_material();
    mat.rim_band = 4.0f;
    mat.rim_curve = 1.0f;
    mat.edge_gain = 1.0f;
    mat.refraction = -10.0f;
    umber_ref_placement rect = {
        .box = {8.0f, 8.0f, 32.0f, 20.0f},
        .radii = {4.0f, 4.0f, 4.0f, 4.0f},
        .opacity = 1.0f,
        .viewport = {64.0f, 48.0f},
    };
    umber_ref_height_sample top_mid = umber_ref_eval_height(&mat, &rect, 24.0f, 8.5f);
    umber_ref_height_sample bot_mid = umber_ref_eval_height(&mat, &rect, 24.0f, 27.5f);
    umber_ref_height_sample left_mid = umber_ref_eval_height(&mat, &rect, 8.5f, 18.0f);
    umber_ref_height_sample right_mid = umber_ref_eval_height(&mat, &rect, 39.5f, 18.0f);
    assert(fabsf(top_mid.edge_taper - 0.55f) < 1e-4f);
    assert(fabsf(bot_mid.edge_taper - 0.55f) < 1e-4f);
    assert(fabsf(left_mid.edge_taper - 0.55f) < 1e-4f);
    assert(fabsf(right_mid.edge_taper - 0.55f) < 1e-4f);
    assert(fabsf(left_mid.disp_rim[0] - left_mid.grad_rim[0] * 0.55f) < 1e-5f);
    assert(fabsf(right_mid.disp_rim[0] - right_mid.grad_rim[0] * 0.55f) < 1e-5f);

    /* Tangency points reach edge_taper == 1.0 continuously on both long and short sides. */
    umber_ref_height_sample top_tan = umber_ref_eval_height(&mat, &rect, 12.0f, 8.5f);
    umber_ref_height_sample left_tan = umber_ref_eval_height(&mat, &rect, 8.5f, 12.0f);
    assert(fabsf(top_tan.edge_taper - 1.0f) < 1e-4f);
    assert(fabsf(left_tan.edge_taper - 1.0f) < 1e-4f);

    /* 2. Sub-pixel straight segment (20.5x20, r=10): continuous sweep across x = 18.0 +/- 0.0001. */
    mat.rim_band = 8.0f;
    umber_ref_placement sub = {
        .box = {8.0f, 8.0f, 20.5f, 20.0f},
        .radii = {10.0f, 10.0f, 10.0f, 10.0f},
        .opacity = 1.0f,
        .viewport = {48.0f, 48.0f},
    };
    umber_ref_height_sample tl = umber_ref_eval_height(&mat, &sub, 18.0f - 0.0001f, 8.5f);
    umber_ref_height_sample tr = umber_ref_eval_height(&mat, &sub, 18.0f + 0.0001f, 8.5f);
    float tan_jump = hypotf(mat.refraction * (tl.grad_disp[0] - tr.grad_disp[0]),
                            mat.refraction * (tl.grad_disp[1] - tr.grad_disp[1]));
    assert(fabsf(tl.edge_taper - 1.0f) < 1e-4f);
    assert(fabsf(tr.edge_taper - 1.0f) < 1e-4f);
    assert(tan_jump < 0.01f);
    umber_ref_height_sample sub_mid = umber_ref_eval_height(&mat, &sub, 18.25f, 8.5f);
    assert(fabsf(sub_mid.edge_taper - 0.55f) < 1e-4f);

    /* 3. Smallest representable positive straight side above 20 (half_span = 2^-20): midpoint tapers to 0.55. */
    float tiny_w = nextafterf(20.0f, INFINITY);
    umber_ref_placement tiny_straight = {
        .box = {8.0f, 8.0f, tiny_w, 20.0f},
        .radii = {10.0f, 10.0f, 10.0f, 10.0f},
        .opacity = 1.0f,
        .viewport = {48.0f, 48.0f},
    };
    umber_ref_height_sample tiny_mid = umber_ref_eval_height(&mat, &tiny_straight, 8.0f + 0.5f * tiny_w, 8.5f);
    assert(isfinite(tiny_mid.edge_taper) && fabsf(tiny_mid.edge_taper - 0.55f) < 1e-4f);
    printf("edge_gain_all_sides_and_short_tangency OK (tan_jump=%.6f px)\n", tan_jump);
}

static void test_narrow_fold_silhouette_and_identity(void) {
    /* Narrow fold probe: box={16,8,32,48}, fold=32, waist=15, span=0.1, zero optical power. */
    const int W = 64, H = 64;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *dst = malloc(sz);
    assert(dst != NULL);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        dst[4 * i + 0] = 212;
        dst[4 * i + 1] = 212;
        dst[4 * i + 2] = 212;
        dst[4 * i + 3] = 255;
    }
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 1.0f;
    mat.frost = 0.0f;
    mat.refraction = 0.0f;
    mat.rim_band = 0.0f;
    mat.rim_scatter = 0.0f;
    mat.ior = 1.0f;
    mat.studio_gain = 0.0f;
    mat.dither = 0.0f;
    umber_ref_placement place = {
        .box = {16.0f, 8.0f, 32.0f, 48.0f},
        .radii = {8.0f, 8.0f, 8.0f, 8.0f},
        .fold = 32.0f,
        .waist = 15.0f,
        .span = 0.1f,
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_take take = {0};
    assert(umber_ref_take_filter(dst, W, H, &mat, &place, false, &take) == 1);
    /* Every covered pixel must stay inside the true half-pixel silhouette AND strictly inside take.region. */
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            umber_ref_height_sample hs = umber_ref_eval_height(&mat, &place, px, py);
            bool outside_half_px = px <= 15.5f || px >= 48.5f || py <= 7.5f || py >= 56.5f;
            if (outside_half_px) {
                assert(hs.coverage == 0.0f);
            }
            if (hs.coverage > 0.0f) {
                assert(px >= (float)take.region[0] && px <= (float)(take.region[0] + take.region[2]));
                assert(py >= (float)take.region[1] && py <= (float)(take.region[1] + take.region[3]));
            }
        }
    }
    /* Subpixel probes near y = fold +/- 0.05 and fold +/- 0.45 outside the box must also have zero coverage. */
    float probe_ys[] = {31.55f, 31.95f, 32.0f, 32.05f, 32.45f};
    for (size_t i = 0; i < sizeof probe_ys / sizeof *probe_ys; i++) {
        umber_ref_height_sample out_l = umber_ref_eval_height(&mat, &place, 12.5f, probe_ys[i]);
        umber_ref_height_sample out_r = umber_ref_eval_height(&mat, &place, 51.5f, probe_ys[i]);
        assert(out_l.coverage == 0.0f && out_r.coverage == 0.0f);
    }
    umber_ref_take_free(&take);

    /* Zero optical power must be exact identity (212 -> 212) across the entire canvas. */
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        assert(dst[4 * i + 0] == 212 && dst[4 * i + 1] == 212 && dst[4 * i + 2] == 212 && dst[4 * i + 3] == 255);
    }

    /* Folded exterior half-pixel bound witness: box={16.5,8,32,48}, radii=0, fold=31.22, waist=15, span=2. */
    umber_ref_placement ext_place = {
        .box = {16.5f, 8.0f, 32.0f, 48.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .fold = 31.22f,
        .waist = 15.0f,
        .span = 2.0f,
        .opacity = 1.0f,
        .viewport = {64.0f, 64.0f},
    };
    umber_ref_height_sample ext_hs = umber_ref_eval_height(&mat, &ext_place, 48.5f, 32.5f);
    assert(isfinite(ext_hs.sdf) && ext_hs.sdf >= 0.5f && ext_hs.coverage == 0.0f);

    /* Tight circular-disk exterior witness: fold=31.15625 misses the half-pixel disk around (48.5, 32.5). */
    ext_place.fold = 31.15625f;
    umber_ref_height_sample disk_hs = umber_ref_eval_height(&mat, &ext_place, 48.5f, 32.5f);
    assert(isfinite(disk_hs.sdf) && disk_hs.sdf >= 0.5f && disk_hs.coverage == 0.0f);
    memset(dst, 0, sz);
    umber_ref_material opaque_fold = umber_ref_default_material();
    opaque_fold.ior = 1.0f;
    opaque_fold.studio_gain = 0.0f;
    opaque_fold.dither = 0.0f;
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &opaque_fold, NULL, &ext_place, false) == 1);
    const uint8_t *disk_px = &dst[(size_t)(32 * W + 48) * 4];
    assert(disk_px[0] == 0 && disk_px[1] == 0 && disk_px[2] == 0 && disk_px[3] == 0);

    /* Narrow asymmetric-radius feasible island witness (within 0.3665 px of (32.5, 32.5)). */
    umber_ref_placement narrow_island = {
        .box = {16.5f, 32.129f, 32.0f, 48.0f},
        .radii = {0.0f, 8.0f, 3.0f, 7.0f},
        .fold = 33.125f,
        .waist = 15.0f,
        .span = 1.0f,
        .opacity = 1.0f,
        .viewport = {64.0f, 96.0f},
    };
    umber_ref_height_sample ni_hs = umber_ref_eval_height(&opaque_fold, &narrow_island, 32.5f, 32.5f);
    assert(isfinite(ni_hs.sdf) && ni_hs.sdf <= 0.3666f && ni_hs.coverage > 0.13f);

    /* Continuity across 0.5 px distance threshold for folded glow (no 0.5 -> 15 jump). */
    umber_ref_material gmat = opaque_fold;
    gmat.base_colour[3] = 0.0f;
    gmat.emission[0] = 1.0f;
    gmat.emission[3] = 1.0f;
    gmat.emission_glow = 2.0f;
    umber_ref_placement gp = {
        .box = {16.5f, 8.0f, 32.0f, 48.0f},
        .fold = 32.5f,
        .waist = 15.0f,
        .span = 0.51290f,
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_height_sample gs0 = umber_ref_eval_height(&gmat, &gp, 48.5f, 32.5f);
    gp.span = 0.51295f;
    umber_ref_height_sample gs1 = umber_ref_eval_height(&gmat, &gp, 48.5f, 32.5f);
    assert(fabsf(gs1.sdf - gs0.sdf) < 0.001f && gs0.sdf < 0.5f && gs1.sdf > 0.5f && gs1.sdf < 0.501f);
    memset(dst, 0, sz);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        dst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &gmat, NULL, &gp, false) == 1);
    assert(abs((int)dst[(size_t)(32 * W + 48) * 4] - 151) <= 1);

    /* Tall-pane width-capped narrow shoulder witness: exact distance 0.2158 px at (32.5, 32.5). */
    umber_ref_placement shoulder = {
        .box = {31.5f, 31.28f, 2.0f, 48.0f},
        .radii = {0.0f, 0.5f, 0.75f, 0.25f},
        .fold = 36.5f,
        .waist = 1.91676784f,
        .span = 8.0f,
        .opacity = 1.0f,
        .viewport = {(float)W, 96.0f},
    };
    umber_ref_height_sample sh_hs = umber_ref_eval_height(&opaque_fold, &shoulder, 32.5f, 32.5f);
    assert(isfinite(sh_hs.sdf) && fabsf(sh_hs.sdf - 0.21581f) < 0.001f && sh_hs.coverage > 0.28f);
    umber_ref_height_sample sh_far = umber_ref_eval_height(&opaque_fold, &shoulder, 32.5f, 33.5f);
    assert(isfinite(sh_far.sdf) && fabsf(sh_far.sdf - 1.21581f) < 0.001f && sh_far.coverage == 0.0f);

    /* Extreme small-span witness: box={16,-24,32,48}, fold=0, waist=15, span=1e-38 at (47.5, 5e-39). */
    umber_ref_material rim_mat = mat;
    rim_mat.rim_band = 8.0f;
    umber_ref_placement tiny_span_place = {
        .box = {16.0f, -24.0f, 32.0f, 48.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .fold = 0.0f,
        .waist = 15.0f,
        .span = 1e-38f,
        .opacity = 1.0f,
        .viewport = {64.0f, 64.0f},
    };
    umber_ref_height_sample ts_hs = umber_ref_eval_height(&rim_mat, &tiny_span_place, 47.5f, 5e-39f);
    assert(isfinite(ts_hs.sdf) && isfinite(ts_hs.coverage));
    assert(isfinite(ts_hs.grad_rim[0]) && isfinite(ts_hs.grad_rim[1]));
    assert(isfinite(ts_hs.grad_normal[0]) && isfinite(ts_hs.grad_normal[1]));
    assert(isfinite(ts_hs.grad_disp[0]) && isfinite(ts_hs.grad_disp[1]));
    assert(ts_hs.grad_rim[1] > 0.0f);

    free(dst);
    printf("narrow_fold_silhouette_and_identity OK\n");
}

static void test_exact_srgb_surface_terms(void) {
    const int W = 48, H = 48;
    size_t sz = (size_t)W * (size_t)H * 4;
    umber_ref_studio studio = umber_ref_default_studio();
    umber_ref_placement place = {
        .box = {8.0f, 8.0f, 32.0f, 32.0f},
        .radii = {6.0f, 6.0f, 6.0f, 6.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    /* 1. Opaque red + green emission in UMBER_REF_FROST_EXACT must evaluate to yellow, matching linear mode. */
    umber_ref_material em_exact = umber_ref_default_material();
    em_exact.frost_space = UMBER_REF_FROST_EXACT;
    em_exact.transmission = 0.0f;
    em_exact.base_colour[0] = 1.0f;
    em_exact.base_colour[1] = 0.0f;
    em_exact.base_colour[2] = 0.0f;
    em_exact.base_colour[3] = 1.0f;
    em_exact.emission[0] = 0.0f;
    em_exact.emission[1] = 1.0f;
    em_exact.emission[2] = 0.0f;
    em_exact.emission[3] = 1.0f;
    em_exact.studio_gain = 0.0f;
    em_exact.ior = 1.0f;
    em_exact.dither = 0.0f;
    umber_ref_material em_lin = em_exact;
    em_lin.frost_space = UMBER_REF_FROST_LINEAR;
    float es[4], ls[4], ec = 0.0f, lc = 0.0f;
    umber_ref_eval_pixel(&em_exact, &studio, &place, NULL, 24.5f, 24.5f, es, &ec);
    umber_ref_eval_pixel(&em_lin, &studio, &place, NULL, 24.5f, 24.5f, ls, &lc);
    assert(ec == 1.0f && es[0] > 0.99f && es[1] > 0.99f && es[2] < 0.01f && es[3] == 1.0f);
    for (int c = 0; c < 4; c++) {
        assert(fabsf(es[c] - ls[c]) < 1e-5f);
    }

    /* 2. Metallic gold in UMBER_REF_FROST_EXACT matches linear metallic shading. */
    umber_ref_material metal_ex = umber_ref_default_material();
    metal_ex.frost_space = UMBER_REF_FROST_EXACT;
    metal_ex.base_colour[0] = 0.95f;
    metal_ex.base_colour[1] = 0.72f;
    metal_ex.base_colour[2] = 0.25f;
    metal_ex.metallic = 1.0f;
    metal_ex.roughness = 0.12f;
    metal_ex.bulge = 0.35f;
    metal_ex.dither = 0.0f;
    umber_ref_material metal_lin = metal_ex;
    metal_lin.frost_space = UMBER_REF_FROST_LINEAR;
    umber_ref_eval_pixel(&metal_ex, &studio, &place, NULL, 24.5f, 24.5f, es, &ec);
    umber_ref_eval_pixel(&metal_lin, &studio, &place, NULL, 24.5f, 24.5f, ls, &lc);
    assert(ec == 1.0f && es[0] > es[2] + 0.1f);
    for (int c = 0; c < 4; c++) {
        assert(fabsf(es[c] - ls[c]) < 1e-5f);
    }

    /* 3. Beer-Lambert absorbing glass in UMBER_REF_FROST_EXACT. */
    umber_ref_material abs_ex = umber_ref_default_material();
    abs_ex.frost_space = UMBER_REF_FROST_EXACT;
    abs_ex.transmission = 1.0f;
    abs_ex.frost = 0.0f;
    abs_ex.ior = 1.0f;
    abs_ex.studio_gain = 0.0f;
    abs_ex.bulge = 0.8f;
    abs_ex.absorption[0] = 0.01f;
    abs_ex.absorption[1] = 0.08f;
    abs_ex.absorption[2] = 0.20f;
    abs_ex.dither = 0.0f;
    uint8_t *abs_dst = malloc(sz);
    assert(abs_dst != NULL);
    memset(abs_dst, 255, sz);
    assert(umber_ref_composite_rgba8(abs_dst, W, H, NULL, &abs_ex, NULL, &place, false) == 1);
    const uint8_t *ae = &abs_dst[(size_t)(24 * W + 9) * 4];
    const uint8_t *am = &abs_dst[(size_t)(24 * W + 24) * 4];
    assert(am[2] < ae[2] && am[0] > am[2] + 30);

    /* 4. Transmissive glass + studio reflection in UMBER_REF_FROST_EXACT adds specular highlight over dark bg. */
    umber_ref_material ts_ex = umber_ref_default_material();
    ts_ex.frost_space = UMBER_REF_FROST_EXACT;
    ts_ex.transmission = 1.0f;
    ts_ex.frost = 2.0f;
    ts_ex.ior = 1.5f;
    ts_ex.bulge = 0.4f;
    ts_ex.studio_gain = 1.0f;
    ts_ex.dither = 0.0f;
    uint8_t *lit_dst = calloc(sz, 1);
    uint8_t *unlit_dst = calloc(sz, 1);
    assert(lit_dst != NULL && unlit_dst != NULL);
    for (int i = 0; i < W * H; i++) {
        lit_dst[4 * i + 0] = unlit_dst[4 * i + 0] = 16;
        lit_dst[4 * i + 1] = unlit_dst[4 * i + 1] = 18;
        lit_dst[4 * i + 2] = unlit_dst[4 * i + 2] = 24;
        lit_dst[4 * i + 3] = unlit_dst[4 * i + 3] = 255;
    }
    umber_ref_material ts_unlit = ts_ex;
    ts_unlit.studio_gain = 0.0f;
    assert(umber_ref_composite_rgba8(lit_dst, W, H, NULL, &ts_ex, &studio, &place, false) == 1);
    assert(umber_ref_composite_rgba8(unlit_dst, W, H, NULL, &ts_unlit, &studio, &place, false) == 1);
    int peak_gain = 0;
    for (int y = 10; y < 38; y++) {
        for (int x = 10; x < 38; x++) {
            size_t idx = (size_t)(y * W + x) * 4;
            int g = (int)lit_dst[idx] - (int)unlit_dst[idx];
            if (g > peak_gain) {
                peak_gain = g;
            }
        }
    }
    assert(peak_gain > 20);
    free(abs_dst);
    free(lit_dst);
    free(unlit_dst);
    printf("exact_srgb_surface_terms OK (studio_peak_gain=%d)\n", peak_gain);
}

static void test_partial_alpha_opaque_over(void) {
    const int W = 32, H = 32;
    size_t sz = (size_t)W * (size_t)H * 4;
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 0.0f;
    mat.base_colour[0] = 1.0f;
    mat.base_colour[1] = 0.0f;
    mat.base_colour[2] = 0.0f;
    mat.base_colour[3] = 0.5f;
    mat.studio_gain = 0.0f;
    mat.ior = 1.0f;
    mat.dither = 0.0f;
    umber_ref_placement place = {
        .box = {6.0f, 6.0f, 20.0f, 20.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    uint8_t *dst = malloc(sz);
    assert(dst != NULL);

    /* 1. Over opaque white: must stay A=255 with red/white OVER blend (255, 127, 127, 255). */
    memset(dst, 255, sz);
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    const uint8_t *mid = &dst[(size_t)(16 * W + 16) * 4];
    assert(mid[3] == 255 && mid[0] == 255 && abs((int)mid[1] - 127) <= 1 && abs((int)mid[2] - 127) <= 1);

    /* 2. Over half-alpha white (128,128,128,128): premul OVER -> (192, 64, 64, 192). */
    memset(dst, 128, sz);
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    mid = &dst[(size_t)(16 * W + 16) * 4];
    assert(abs((int)mid[0] - 192) <= 1 && abs((int)mid[1] - 64) <= 1 && abs((int)mid[2] - 64) <= 1 &&
           abs((int)mid[3] - 192) <= 1);

    /* 3. Over clear (0,0,0,0): premul OVER -> (128, 0, 0, 128). */
    memset(dst, 0, sz);
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    mid = &dst[(size_t)(16 * W + 16) * 4];
    assert(abs((int)mid[0] - 128) <= 1 && mid[1] == 0 && mid[2] == 0 && abs((int)mid[3] - 128) <= 1);

    /* 4. Exact-sRGB mode non-transmissive partial alpha over opaque white also uses OVER. */
    mat.frost_space = UMBER_REF_FROST_EXACT;
    memset(dst, 255, sz);
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    mid = &dst[(size_t)(16 * W + 16) * 4];
    assert(mid[3] == 255 && mid[0] == 255 && abs((int)mid[1] - 127) <= 1 && abs((int)mid[2] - 127) <= 1);

    free(dst);
    printf("partial_alpha_opaque_over OK\n");
}

static void test_intrinsic_fallback_opaque_invariant(void) {
    const int W = 48, H = 48;
    size_t sz = (size_t)W * (size_t)H * 4;
    umber_ref_studio studio = umber_ref_default_studio();
    umber_ref_placement place = {
        .box = {8.0f, 8.0f, 32.0f, 32.0f},
        .radii = {6.0f, 6.0f, 6.0f, 6.0f},
        .opacity = 1.0f,
        .force_fallback = true,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_frost_space spaces[2] = {UMBER_REF_FROST_LINEAR, UMBER_REF_FROST_EXACT};
    for (int si = 0; si < 2; si++) {
        umber_ref_material mat = umber_ref_default_material();
        mat.frost_space = spaces[si];
        mat.transmission = 1.0f;
        mat.ior = 1.5f;
        mat.bulge = 0.4f;
        mat.elevation = 6.0f;
        mat.absorption[0] = 0.0f;
        mat.absorption[1] = 0.05f;
        mat.absorption[2] = 0.12f;
        mat.fallback_colour[0] = 0.85f;
        mat.fallback_colour[1] = 0.85f;
        mat.fallback_colour[2] = 0.85f;
        mat.fallback_colour[3] = 0.0f; /* Zero alpha must be ignored and forced opaque. */
        mat.rim_light_colour[0] = 1.0f;
        mat.rim_light_colour[1] = 1.0f;
        mat.rim_light_colour[2] = 1.0f;
        mat.rim_light_colour[3] = 0.9f;
        mat.rim_light_colour2[0] = 1.0f;
        mat.rim_light_colour2[1] = 1.0f;
        mat.rim_light_colour2[2] = 1.0f;
        mat.rim_light_colour2[3] = 0.0f;
        mat.rim_light_width = 2.0f;
        mat.dither = 0.0f;

        float src[4], cov = 0.0f;
        umber_ref_eval_pixel(&mat, &studio, &place, NULL, 24.5f, 24.5f, src, &cov);
        assert(cov == 1.0f && src[3] == 1.0f && src[0] > src[2] + 0.05f);

        /* Over clear target: interior must be fully opaque, warm-absorbed, with studio, shadow, and rim. */
        uint8_t *dst = calloc(sz, 1);
        uint8_t *dst_no_studio = calloc(sz, 1);
        uint8_t *dst_no_rim = calloc(sz, 1);
        assert(dst != NULL && dst_no_studio != NULL && dst_no_rim != NULL);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, &studio, &place, false) == 1);
        umber_ref_material mat_ns = mat;
        mat_ns.studio_gain = 0.0f;
        assert(umber_ref_composite_rgba8(dst_no_studio, W, H, NULL, &mat_ns, &studio, &place, false) == 1);
        umber_ref_material mat_nr = mat;
        mat_nr.rim_light_width = 0.0f;
        assert(umber_ref_composite_rgba8(dst_no_rim, W, H, NULL, &mat_nr, &studio, &place, false) == 1);
        const uint8_t *mid = &dst[(size_t)(24 * W + 24) * 4];
        const uint8_t *mid_ns = &dst_no_studio[(size_t)(24 * W + 24) * 4];
        assert(mid[3] == 255 && mid[0] > mid[2] + 10);
        assert(mid[0] > mid_ns[0] || mid[2] > mid_ns[2]);
        /* Elevation shadow adds alpha below the box (y=42, x=24). */
        assert(dst[(size_t)(42 * W + 24) * 4 + 3] > 5);
        /* Rim light brightens border pixel (x=9, y=16) relative to rim-disabled control. */
        assert(dst[(size_t)(16 * W + 9) * 4 + 2] > dst_no_rim[(size_t)(16 * W + 9) * 4 + 2] + 5);

        /* Partial transmission (0.5) with zero base/fallback alpha must also stay fully opaque on fallback. */
        umber_ref_material part_fb = mat;
        part_fb.transmission = 0.5f;
        part_fb.base_colour[0] = 0.2f;
        part_fb.base_colour[1] = 0.4f;
        part_fb.base_colour[2] = 0.6f;
        part_fb.base_colour[3] = 0.0f;
        part_fb.fallback_colour[3] = 0.0f;

        umber_ref_material part_fb_plain = part_fb;
        part_fb_plain.studio_gain = 0.0f;
        part_fb_plain.ior = 1.0f;
        part_fb_plain.emission[3] = 0.0f;
        part_fb_plain.rim_light_width = 0.0f;
        umber_ref_eval_pixel(&part_fb_plain, NULL, &place, NULL, 24.5f, 24.5f, src, &cov);
        assert(cov == 1.0f && src[3] == 1.0f);

        memset(dst, 0, sz);
        memset(dst_no_studio, 0, sz);
        memset(dst_no_rim, 0, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &part_fb, &studio, &place, false) == 1);
        umber_ref_material part_ns = part_fb;
        part_ns.studio_gain = 0.0f;
        assert(umber_ref_composite_rgba8(dst_no_studio, W, H, NULL, &part_ns, &studio, &place, false) == 1);
        umber_ref_material part_nr = part_fb;
        part_nr.rim_light_width = 0.0f;
        assert(umber_ref_composite_rgba8(dst_no_rim, W, H, NULL, &part_nr, &studio, &place, false) == 1);
        const uint8_t *pmid = &dst[(size_t)(24 * W + 24) * 4];
        const uint8_t *pmid_ns = &dst_no_studio[(size_t)(24 * W + 24) * 4];
        assert(pmid[3] == 255 && pmid[0] > pmid[2] + 10);
        assert(pmid[0] > pmid_ns[0] || pmid[2] > pmid_ns[2]);
        assert(dst[(size_t)(42 * W + 24) * 4 + 3] > 5);
        assert(dst[(size_t)(16 * W + 9) * 4 + 2] > dst_no_rim[(size_t)(16 * W + 9) * 4 + 2] + 5);

        memset(dst, 0, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &part_fb_plain, NULL, &place, false) == 1);
        assert(dst[(size_t)(24 * W + 24) * 4 + 3] == 255);

        free(dst);
        free(dst_no_studio);
        free(dst_no_rim);
    }
    printf("intrinsic_fallback_opaque_invariant OK\n");
}

static void test_active_partial_transmission_alpha(void) {
    const int W = 32, H = 32;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *dst = malloc(sz);
    assert(dst != NULL);
    umber_ref_placement place = {
        .box = {6.0f, 6.0f, 20.0f, 20.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_frost_space spaces[2] = {UMBER_REF_FROST_LINEAR, UMBER_REF_FROST_EXACT};
    for (int si = 0; si < 2; si++) {
        /* 1. transmission=0.5, base_a=0, neutral grade, ior=1, studio=0, dither=0. */
        umber_ref_material mat0 = umber_ref_default_material();
        mat0.frost_space = spaces[si];
        mat0.transmission = 0.5f;
        mat0.frost = 0.0f;
        mat0.base_colour[0] = 0.0f;
        mat0.base_colour[1] = 0.0f;
        mat0.base_colour[2] = 0.0f;
        mat0.base_colour[3] = 0.0f;
        mat0.ior = 1.0f;
        mat0.studio_gain = 0.0f;
        mat0.dither = 0.0f;

        /* Over opaque white: must stay exact (255,255,255,255). */
        memset(dst, 255, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat0, NULL, &place, false) == 1);
        const uint8_t *mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(mid[0] == 255 && mid[1] == 255 && mid[2] == 255 && mid[3] == 255);

        /* Over half-alpha white (128,128,128,128): preserves destination alpha and colour. */
        memset(dst, 128, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat0, NULL, &place, false) == 1);
        mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(abs((int)mid[0] - 128) <= 1 && abs((int)mid[1] - 128) <= 1 && abs((int)mid[2] - 128) <= 1 &&
               mid[3] == 128);

        /* Over punched clear (0,0,0,0): preserves clear transparency. */
        memset(dst, 0, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat0, NULL, &place, false) == 1);
        mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(mid[0] == 0 && mid[1] == 0 && mid[2] == 0 && mid[3] == 0);

        /* 2. transmission=0.5, base_a=1 (opaque red surface) over opaque, half-alpha, and punched targets. */
        umber_ref_material mat1 = mat0;
        mat1.base_colour[0] = 1.0f;
        mat1.base_colour[1] = 0.0f;
        mat1.base_colour[2] = 0.0f;
        mat1.base_colour[3] = 1.0f;

        /* Over opaque white: f_a=0.5 OVER white -> A=255, R=255, G=B=linear_to_srgb(0.5)≈188. */
        memset(dst, 255, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat1, NULL, &place, false) == 1);
        mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(mid[3] == 255 && mid[0] == 255 && abs((int)mid[1] - 188) <= 2 && abs((int)mid[2] - 188) <= 2);

        /* Over half-alpha white (128,128,128,128): pane_a = 0.5 + 0.5*0.5 = 0.75 (≈192). */
        memset(dst, 128, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat1, NULL, &place, false) == 1);
        mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(abs((int)mid[3] - 192) <= 1 && mid[0] > mid[1] + 50 && mid[0] <= mid[3] && mid[1] <= mid[3]);

        /* Over punched clear (0,0,0,0): pane_a = 0.5 (≈128), premultiplied red (128,0,0,128). */
        memset(dst, 0, sz);
        assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat1, NULL, &place, false) == 1);
        mid = &dst[(size_t)(16 * W + 16) * 4];
        assert(abs((int)mid[0] - 128) <= 1 && mid[1] == 0 && mid[2] == 0 && abs((int)mid[3] - 128) <= 1);
    }
    free(dst);
    printf("active_partial_transmission_alpha OK\n");
}

static void test_tiny_extents_finite(void) {
    float extents[] = {1e-25f, FLT_MIN, sqrtf(FLT_MIN), 2.0f * FLT_MIN};
    umber_ref_material mat = umber_ref_default_material();
    mat.bulge = 0.8f;
    mat.refraction = 6.0f;
    mat.rim_band = 4.0f;
    mat.edge_gain = 1.0f;
    mat.dither = 0.0f;
    umber_ref_studio studio = umber_ref_default_studio();
    for (size_t i = 0; i < sizeof extents / sizeof *extents; i++) {
        float s = extents[i];
        for (int folded = 0; folded < 2; folded++) {
            umber_ref_placement place = {
                .box = {10.0f, 10.0f, s, s},
                .radii = {0.0f, 0.0f, 0.0f, 0.0f},
                .fold = 10.0f,
                .waist = folded ? 0.25f * s : 0.0f,
                .span = folded ? 0.5f * s : 0.0f,
                .opacity = 1.0f,
                .viewport = {32.0f, 32.0f},
            };
            float pts[3][2] = {{10.0f, 10.0f}, {10.0f + 0.25f * s, 10.0f}, {10.5f, 10.5f}};
            for (int p = 0; p < 3; p++) {
                umber_ref_height_sample hs = umber_ref_eval_height(&mat, &place, pts[p][0], pts[p][1]);
                assert(isfinite(hs.sdf) && isfinite(hs.coverage) && isfinite(hs.s_rim) && isfinite(hs.h_rim));
                assert(isfinite(hs.grad_rim[0]) && isfinite(hs.grad_rim[1]));
                assert(isfinite(hs.disp_rim[0]) && isfinite(hs.disp_rim[1]));
                assert(isfinite(hs.smear_dir[0]) && isfinite(hs.smear_dir[1]));
                assert(isfinite(hs.h_dome) && isfinite(hs.grad_dome[0]) && isfinite(hs.grad_dome[1]));
                assert(isfinite(hs.height) && isfinite(hs.grad_normal[0]) && isfinite(hs.grad_normal[1]));
                assert(isfinite(hs.grad_disp[0]) && isfinite(hs.grad_disp[1]));
                assert(isfinite(hs.edge_taper) && isfinite(hs.dome_jacobian));
                float src[4], cov = 0.0f;
                umber_ref_eval_pixel(&mat, &studio, &place, NULL, pts[p][0], pts[p][1], src, &cov);
                assert(isfinite(cov) && isfinite(src[0]) && isfinite(src[1]) && isfinite(src[2]) && isfinite(src[3]));
            }
        }
    }
    printf("tiny_extents_finite OK\n");
}

static void test_softbox_onb_continuity(void) {
    /* Softbox at {0.9, 0, 0.4358899} with auto-derived basis swept across x = 32 + 0.001 * i. */
    umber_ref_studio studio = {0};
    studio.count = 1;
    studio.boxes[0] = (umber_ref_softbox){
        .dir = {0.9f, 0.0f, 0.4358899f},
        .right = {0.0f, 0.0f, 0.0f},
        .half_angle_x = 0.45f,
        .half_angle_y = 0.05f,
        .radiance = {1.0f, 1.0f, 1.0f},
    };
    umber_ref_material mat = umber_ref_default_material();
    mat.roughness = 0.0f;
    mat.studio_gain = 1.0f;
    mat.light_anchor = UMBER_REF_ANCHOR_SCREEN;
    umber_ref_placement place = {
        .box = {0.0f, 0.0f, 64.0f, 64.0f},
        .opacity = 1.0f,
        .viewport = {64.0f, 64.0f},
    };
    /* Gradient reflecting along the softbox's in-plane right axis (~0.2 rad from ldir in x-z plane). */
    float g[2] = {-0.793f, 0.0f};
    float prev = -1.0f;
    float max_step = 0.0f;
    for (int i = -20; i <= 20; i++) {
        float x = 32.0f + 0.001f * (float)i;
        float rgb[3];
        umber_ref_eval_studio(&mat, &studio, &place, g, x, 32.0f, rgb);
        assert(isfinite(rgb[0]) && rgb[0] > 0.5f);
        if (prev >= 0.0f) {
            float step = fabsf(rgb[0] - prev);
            if (step > max_step) {
                max_step = step;
            }
        }
        prev = rgb[0];
    }
    assert(max_step < 0.01f);

    /* Explicit tangent hint magnitude invariance: small right={0,0.00032,0} must match unit right={0,1,0}. */
    umber_ref_studio studio_small = {0};
    studio_small.count = 1;
    studio_small.boxes[0] = (umber_ref_softbox){
        .dir = {0.0f, 0.0f, 1.0f},
        .right = {0.0f, 0.00032f, 0.0f},
        .half_angle_x = 0.45f,
        .half_angle_y = 0.05f,
        .radiance = {1.0f, 1.0f, 1.0f},
    };
    umber_ref_studio studio_unit = studio_small;
    studio_unit.boxes[0].right[1] = 1.0f;
    float g_sw[2] = {-0.1f, 0.078f};
    for (int i = -10; i <= 10; i++) {
        float y = 51.8296f + 0.0001f * (float)i;
        float rgb_s[3], rgb_u[3];
        umber_ref_eval_studio(&mat, &studio_small, &place, g_sw, 32.0f, y, rgb_s);
        umber_ref_eval_studio(&mat, &studio_unit, &place, g_sw, 32.0f, y, rgb_u);
        for (int c = 0; c < 3; c++) {
            assert(rgb_s[c] == 0.0f && rgb_u[c] == 0.0f);
        }
    }
    printf("softbox_onb_continuity OK (max_step=%.6f)\n", max_step);
}

static void test_turned_rim_light_anchors(void) {
    const int W = 64, H = 64;
    size_t sz = (size_t)W * (size_t)H * 4;
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 0.0f;
    mat.base_colour[0] = 0.0f;
    mat.base_colour[1] = 0.0f;
    mat.base_colour[2] = 0.0f;
    mat.base_colour[3] = 1.0f;
    mat.studio_gain = 0.0f;
    mat.ior = 1.0f;
    mat.dither = 0.0f;
    mat.rim_light_width = 4.0f;
    mat.rim_light_angle = 0.0f;
    mat.rim_light_tail = 0.0f;
    mat.rim_light_colour[0] = 1.0f;
    mat.rim_light_colour[1] = 0.0f;
    mat.rim_light_colour[2] = 0.0f;
    mat.rim_light_colour[3] = 1.0f;
    mat.rim_light_colour2[0] = 0.0f;
    mat.rim_light_colour2[1] = 0.0f;
    mat.rim_light_colour2[2] = 1.0f;
    mat.rim_light_colour2[3] = 1.0f;

    /* 1. turned=true, turn_angle=0 must be bit-identical to turned=false for both anchors. */
    umber_ref_placement p_off = {
        .box = {8.0f, 8.0f, 24.0f, 24.0f},
        .radii = {4.0f, 4.0f, 4.0f, 4.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_placement p_zero = p_off;
    p_zero.turned = true;
    p_zero.turn_angle = 0.0f;
    p_zero.turn_pivot[0] = 20.0f;
    p_zero.turn_pivot[1] = 20.0f;

    uint8_t *a = calloc(sz, 1);
    uint8_t *b = calloc(sz, 1);
    assert(a != NULL && b != NULL);
    umber_ref_light_anchor anchors[2] = {UMBER_REF_ANCHOR_SCREEN, UMBER_REF_ANCHOR_ELEMENT};
    for (int ai = 0; ai < 2; ai++) {
        mat.light_anchor = anchors[ai];
        memset(a, 0, sz);
        memset(b, 0, sz);
        assert(umber_ref_composite_rgba8(a, W, H, NULL, &mat, NULL, &p_off, false) == 1);
        assert(umber_ref_composite_rgba8(b, W, H, NULL, &mat, NULL, &p_zero, false) == 1);
        assert(memcmp(a, b, sz) == 0);
    }

    /* 1b. Large off-centre pivot at 0 and 360 degrees must be bit-identical to unturned for both anchors. */
    umber_ref_material rim_off = mat;
    rim_off.rim_light_width = 1.0f;
    rim_off.rim_light_angle = 27.0f;
    umber_ref_placement p_big_off = {
        .box = {16.0f, 8.0f, 32.0f, 48.0f},
        .radii = {7.0f, 7.0f, 7.0f, 7.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    float zero_angles[2] = {0.0f, 360.0f};
    for (int ai = 0; ai < 2; ai++) {
        rim_off.light_anchor = anchors[ai];
        memset(a, 0, sz);
        assert(umber_ref_composite_rgba8(a, W, H, NULL, &rim_off, NULL, &p_big_off, false) == 1);
        for (int zi = 0; zi < 2; zi++) {
            umber_ref_placement p_big_turn = p_big_off;
            p_big_turn.turned = true;
            p_big_turn.turn_angle = zero_angles[zi];
            p_big_turn.turn_pivot[0] = 16777216.0f;
            p_big_turn.turn_pivot[1] = 16777216.0f;
            memset(b, 0, sz);
            assert(umber_ref_composite_rgba8(b, W, H, NULL, &rim_off, NULL, &p_big_turn, false) == 1);
            const uint8_t *pa = &a[(size_t)(7 * W + 21) * 4];
            const uint8_t *pb = &b[(size_t)(7 * W + 21) * 4];
            assert(memcmp(pa, pb, 4) == 0);
            assert(memcmp(a, b, sz) == 0);
        }
    }

    /* 2. Quarter-turn (90 deg CW): screen anchor stays fixed left->right; element anchor rotates top->bottom. */
    umber_ref_placement p_qtr = {
        .box = {4.0f, 4.0f, 56.0f, 56.0f},
        .radii = {4.0f, 4.0f, 4.0f, 4.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
        .turned = true,
        .turn_angle = 90.0f,
        .turn_pivot = {32.0f, 32.0f},
    };
    mat.light_anchor = UMBER_REF_ANCHOR_SCREEN;
    memset(a, 0, sz);
    assert(umber_ref_composite_rgba8(a, W, H, NULL, &mat, NULL, &p_qtr, false) == 1);
    const uint8_t *sc_left = &a[(size_t)(32 * W + 5) * 4];
    const uint8_t *sc_right = &a[(size_t)(32 * W + 58) * 4];
    const uint8_t *sc_top = &a[(size_t)(5 * W + 32) * 4];
    assert(sc_left[0] > sc_left[2] + 100 && sc_right[2] > sc_right[0] + 150 && sc_top[2] > sc_top[0] + 150);

    mat.light_anchor = UMBER_REF_ANCHOR_ELEMENT;
    memset(b, 0, sz);
    assert(umber_ref_composite_rgba8(b, W, H, NULL, &mat, NULL, &p_qtr, false) == 1);
    const uint8_t *el_top = &b[(size_t)(5 * W + 32) * 4];
    const uint8_t *el_bot = &b[(size_t)(58 * W + 32) * 4];
    const uint8_t *el_left = &b[(size_t)(32 * W + 5) * 4];
    assert(el_top[0] > el_top[2] + 150 && el_bot[2] > el_bot[0] + 150 && el_left[2] > el_left[0] + 150);

    free(a);
    free(b);
    printf("turned_rim_light_anchors OK\n");
}

static void test_emission_glow_premul_and_fold(void) {
    const int W = 64, H = 64;
    size_t sz = (size_t)W * (size_t)H * 4;
    /* 1. Glow over clear (0,0,0,0) target must maintain premultiplied A >= max(R, G, B) everywhere. */
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 0.0f;
    mat.base_colour[0] = 0.0f;
    mat.base_colour[1] = 0.0f;
    mat.base_colour[2] = 0.0f;
    mat.base_colour[3] = 0.0f;
    mat.studio_gain = 0.0f;
    mat.ior = 1.0f;
    mat.emission[0] = 1.0f;
    mat.emission[1] = 0.25f;
    mat.emission[2] = 0.0f;
    mat.emission[3] = 0.9f;
    mat.emission_glow = 12.0f;
    mat.dither = 0.0f;
    umber_ref_placement place = {
        .box = {16.0f, 16.0f, 32.0f, 32.0f},
        .radii = {6.0f, 6.0f, 6.0f, 6.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    uint8_t *clear_dst = calloc(sz, 1);
    assert(clear_dst != NULL);
    assert(umber_ref_composite_rgba8(clear_dst, W, H, NULL, &mat, NULL, &place, false) == 1);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        const uint8_t *px = &clear_dst[4 * i];
        assert(px[0] <= px[3] && px[1] <= px[3] && px[2] <= px[3]);
    }
    const uint8_t *outer_glow = &clear_dst[(size_t)(32 * W + 12) * 4];
    assert(outer_glow[0] > 30 && outer_glow[3] >= outer_glow[0]);

    /* 1b. Linear-light glow falloff witness: box={16,8,32,48}, em=(1,0,0,1), glow=8 at pixel (49,32). */
    umber_ref_material rmat = mat;
    rmat.frost_space = UMBER_REF_FROST_LINEAR;
    rmat.emission[0] = 1.0f;
    rmat.emission[1] = 0.0f;
    rmat.emission[2] = 0.0f;
    rmat.emission[3] = 1.0f;
    rmat.emission_glow = 8.0f;
    umber_ref_placement rplace = {
        .box = {16.0f, 8.0f, 32.0f, 48.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    uint8_t *opaque_dst = calloc(sz, 1);
    assert(opaque_dst != NULL);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        opaque_dst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(opaque_dst, W, H, NULL, &rmat, NULL, &rplace, false) == 1);
    const uint8_t *op_px = &opaque_dst[(size_t)(32 * W + 49) * 4];
    assert(abs((int)op_px[0] - 160) <= 1 && op_px[1] == 0 && op_px[2] == 0 && op_px[3] == 255);

    /* Same witness over punched clear target preserves linear-light brightness and valid premul A >= RGB. */
    memset(clear_dst, 0, sz);
    assert(umber_ref_composite_rgba8(clear_dst, W, H, NULL, &rmat, NULL, &rplace, false) == 1);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        const uint8_t *px = &clear_dst[4 * i];
        assert(px[0] <= px[3] && px[1] <= px[3] && px[2] <= px[3]);
    }
    const uint8_t *cl_px = &clear_dst[(size_t)(32 * W + 49) * 4];
    assert(abs((int)cl_px[0] - 160) <= 1 && cl_px[1] == 0 && cl_px[2] == 0 && cl_px[3] >= cl_px[0]);

    /* Over opaque grey (128,128,128,255): linear-light additive mixing raises red to ~199, leaving G/B=128. */
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        opaque_dst[4 * i + 0] = 128;
        opaque_dst[4 * i + 1] = 128;
        opaque_dst[4 * i + 2] = 128;
        opaque_dst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(opaque_dst, W, H, NULL, &rmat, NULL, &rplace, false) == 1);
    const uint8_t *gr_px = &opaque_dst[(size_t)(32 * W + 49) * 4];
    assert(abs((int)gr_px[0] - 199) <= 2 && gr_px[1] == 128 && gr_px[2] == 128 && gr_px[3] == 255);

    /* Exact frost mode preserves linear-light glow radiance over opaque black and clear targets. */
    rmat.frost_space = UMBER_REF_FROST_EXACT;
    memset(opaque_dst, 0, sz);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        opaque_dst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(opaque_dst, W, H, NULL, &rmat, NULL, &rplace, false) == 1);
    const uint8_t *ex_op = &opaque_dst[(size_t)(32 * W + 49) * 4];
    assert(abs((int)ex_op[0] - 160) <= 1 && ex_op[1] == 0 && ex_op[2] == 0 && ex_op[3] == 255);
    memset(clear_dst, 0, sz);
    assert(umber_ref_composite_rgba8(clear_dst, W, H, NULL, &rmat, NULL, &rplace, false) == 1);
    const uint8_t *ex_cl = &clear_dst[(size_t)(32 * W + 49) * 4];
    assert(abs((int)ex_cl[0] - 160) <= 1 && ex_cl[1] == 0 && ex_cl[2] == 0 && ex_cl[3] >= ex_cl[0]);
    free(opaque_dst);
    free(clear_dst);

    /* 2. Folded silhouette glow: pinched-away notch (box={16,8,32,48}, waist=15, span=8) attenuates properly. */
    umber_ref_material fmat = mat;
    fmat.emission[0] = 0.0f;
    fmat.emission[1] = 1.0f;
    fmat.emission[2] = 0.0f;
    fmat.emission[3] = 1.0f;
    fmat.emission_glow = 8.0f;
    umber_ref_placement fplace = {
        .box = {16.0f, 8.0f, 32.0f, 48.0f},
        .radii = {8.0f, 8.0f, 8.0f, 8.0f},
        .fold = 32.0f,
        .waist = 15.0f,
        .span = 8.0f,
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    uint8_t *fdst = calloc(sz, 1);
    assert(fdst != NULL);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        fdst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(fdst, W, H, NULL, &fmat, NULL, &fplace, false) == 1);
    uint8_t g_notch = fdst[(size_t)(32 * W + 18) * 4 + 1];
    uint8_t g_neck = fdst[(size_t)(32 * W + 30) * 4 + 1];
    uint8_t g_body = fdst[(size_t)(16 * W + 18) * 4 + 1];
    /* Compare against unfolded control at the same notch pixel to prove strong folded attenuation. */
    umber_ref_placement uplace = fplace;
    uplace.waist = 0.0f;
    uint8_t *udst = calloc(sz, 1);
    assert(udst != NULL);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        udst[4 * i + 3] = 255;
    }
    assert(umber_ref_composite_rgba8(udst, W, H, NULL, &fmat, NULL, &uplace, false) == 1);
    uint8_t g_unfolded_notch = udst[(size_t)(32 * W + 18) * 4 + 1];
    free(udst);
    assert(g_notch + 100 < g_unfolded_notch && g_notch + 80 < g_neck && g_neck < g_body && g_body > 200);

    /* 3. Turned glow (40x12 bar turned 90 deg CW around centre): vertical tips glow, horizontal flanks dim. */
    umber_ref_placement tplace = {
        .box = {12.0f, 26.0f, 40.0f, 12.0f},
        .radii = {4.0f, 4.0f, 4.0f, 4.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
        .turned = true,
        .turn_angle = 90.0f,
        .turn_pivot = {32.0f, 32.0f},
    };
    memset(fdst, 0, sz);
    assert(umber_ref_composite_rgba8(fdst, W, H, NULL, &fmat, NULL, &tplace, false) == 1);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        assert(fdst[4 * i + 1] <= fdst[4 * i + 3]);
    }
    uint8_t g_top_tip = fdst[(size_t)(14 * W + 32) * 4 + 1];
    uint8_t g_left_flank = fdst[(size_t)(32 * W + 14) * 4 + 1];
    assert(g_top_tip > 200 && g_left_flank < 15);
    free(fdst);
    printf("emission_glow_premul_and_fold OK (notch=%u, neck=%u, body=%u)\n", g_notch, g_neck, g_body);
}

static void fill_linear_ramp_bg(uint8_t *rgba, int w, int h) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t *px = &rgba[(size_t)(y * w + x) * 4];
            px[0] = (uint8_t)(x * 3 <= 255 ? x * 3 : 255);
            px[1] = (uint8_t)(y * 3 <= 255 ? y * 3 : 255);
            px[2] = 64;
            px[3] = 255;
        }
    }
}

static void test_dome_optical_transport(void) {
    const int W = 80, H = 80;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *dst = malloc(sz);
    assert(dst != NULL);
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 1.0f;
    mat.frost = 0.0f;
    mat.rim_band = 0.0f;
    mat.rim_scatter = 0.0f;
    mat.bulge = 0.5f;
    mat.refraction = 8.0f;
    mat.ior = 1.0f;
    mat.studio_gain = 0.0f;
    mat.dither = 0.0f;

    /* 1. Unfolded dome optical transport. */
    fill_linear_ramp_bg(dst, W, H);
    umber_ref_placement p_unfold = {
        .box = {16.0f, 16.0f, 48.0f, 48.0f},
        .radii = {12.0f, 12.0f, 12.0f, 12.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &p_unfold, false) == 1);
    umber_ref_height_sample hu = umber_ref_eval_height(&mat, &p_unfold, 52.5f, 40.5f);
    assert(hu.grad_dome[0] < -0.5f);
    float qx_u = 52.5f + mat.refraction * hu.grad_dome[0];
    int exp_r_u = (int)lroundf((qx_u - 0.5f) * 3.0f);
    const uint8_t *pu = &dst[(size_t)(40 * W + 52) * 4];
    assert(abs((int)pu[0] - exp_r_u) <= 2 && abs((int)pu[0] - 52 * 3) >= 15);

    /* 2. Folded dome optical transport along spine (only fold term drives grad_dome[1]). */
    fill_linear_ramp_bg(dst, W, H);
    umber_ref_placement p_fold = {
        .box = {16.0f, 8.0f, 32.0f, 64.0f},
        .radii = {16.0f, 16.0f, 16.0f, 16.0f},
        .fold = 40.0f,
        .waist = 8.0f,
        .span = 12.0f,
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &p_fold, false) == 1);
    umber_ref_height_sample hf = umber_ref_eval_height(&mat, &p_fold, 32.5f, 45.5f);
    assert(fabsf(hf.grad_dome[1]) > 0.3f);
    float qy_f = 45.5f + mat.refraction * hf.grad_dome[1];
    int exp_g_f = (int)lroundf((qy_f - 0.5f) * 3.0f);
    const uint8_t *pf = &dst[(size_t)(45 * W + 32) * 4];
    assert(abs((int)pf[1] - exp_g_f) <= 2 && abs((int)pf[1] - 45 * 3) >= 10);

    /* 3. 90-degree turned dome: local Y gradient rotates into screen X displacement. */
    fill_linear_ramp_bg(dst, W, H);
    umber_ref_placement p_turn = {
        .box = {16.0f, 24.0f, 48.0f, 32.0f},
        .radii = {16.0f, 16.0f, 16.0f, 16.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
        .turned = true,
        .turn_angle = 90.0f,
        .turn_pivot = {40.0f, 40.0f},
    };
    assert(umber_ref_composite_rgba8(dst, W, H, NULL, &mat, NULL, &p_turn, false) == 1);
    umber_ref_height_sample ht = umber_ref_eval_height(&mat, &p_turn, 48.5f, 40.5f);
    assert(fabsf(ht.grad_dome[0]) < 1e-5f && ht.grad_dome[1] > 0.5f);
    float qx_t = 48.5f - mat.refraction * ht.grad_dome[1];
    int exp_r_t = (int)lroundf((qx_t - 0.5f) * 3.0f);
    const uint8_t *pt = &dst[(size_t)(40 * W + 48) * 4];
    assert(abs((int)pt[0] - exp_r_t) <= 2 && abs((int)pt[0] - 48 * 3) >= 12);
    assert(abs((int)pt[1] - 40 * 3) <= 2);

    free(dst);
    printf("dome_optical_transport OK\n");
}

static void fill_vivid_stripe_bg(uint8_t *dst, int w, int h, int period, bool vertical) {
    int mid = (vertical ? w : h) / 2;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int coord = vertical ? x : y;
            bool on = ((abs(coord - mid) / period) & 1) == 0;
            uint8_t *p = &dst[(size_t)(y * w + x) * 4];
            p[0] = on ? 240u : 20u;
            p[1] = on ? 30u : 210u;
            p[2] = on ? 220u : 40u;
            p[3] = 255u;
        }
    }
}

static int span_contrast_r(const uint8_t *img, int w, int x0, int y0, int x1, int y1) {
    int lo = 255, hi = 0;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            int r = img[(size_t)(y * w + x) * 4];
            if (r < lo) {
                lo = r;
            }
            if (r > hi) {
                hi = r;
            }
        }
    }
    return hi - lo;
}

static void test_rim_softness(void) {
    const int W = 192, H = 192;
    size_t sz = (size_t)W * (size_t)H * 4;
    uint8_t *bg = malloc(sz);
    uint8_t *px0 = malloc(sz);
    uint8_t *px16 = malloc(sz);
    uint8_t *px48 = malloc(sz);
    uint8_t *px_f0 = malloc(sz);
    uint8_t *px_f32 = malloc(sz);
    assert(bg && px0 && px16 && px48 && px_f0 && px_f32);

    umber_ref_placement pl = {
        .box = {40.0f, 40.0f, 112.0f, 112.0f},
        .radii = {24.0f, 24.0f, 24.0f, 24.0f},
        .opacity = 1.0f,
        .viewport = {(float)W, (float)H},
    };
    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 1.0f;
    mat.frost = 0.0f;
    mat.refraction = -12.0f;
    mat.rim_band = 24.0f;
    mat.rim_curve = 0.5f;
    mat.studio_gain = 0.0f;
    mat.ior = 1.0f;
    mat.dither = 0.0f;

    /* 1. Margin grows by 3.5 * rim_softness when rim_band > 0, unchanged otherwise. */
    float m0 = umber_ref_take_margin(&mat, &pl);
    mat.rim_softness = 16.0f;
    float m16 = umber_ref_take_margin(&mat, &pl);
    assert(m16 >= m0 + 56.0f - 1.0f);
    mat.rim_softness = -10.0f;
    assert(umber_ref_take_margin(&mat, &pl) == m0);
    mat.rim_softness = NAN;
    assert(umber_ref_take_margin(&mat, &pl) == m0);
    mat.rim_band = 0.0f;
    mat.rim_softness = 32.0f;
    assert(umber_ref_take_margin(&mat, &pl) == 0.0f);
    mat.rim_band = 24.0f;
    mat.rim_softness = 0.0f;

    /* 2. 2D isotropic softening (both horizontal and vertical stripes) with sharp frost==0 interior. */
    for (int axis = 0; axis < 2; axis++) {
        fill_vivid_stripe_bg(bg, W, H, 24, axis == 0);
        memcpy(px0, bg, sz);
        memcpy(px16, bg, sz);
        memcpy(px48, bg, sz);
        mat.frost = 0.0f;
        mat.rim_softness = 0.0f;
        assert(umber_ref_composite_rgba8(px0, W, H, NULL, &mat, NULL, &pl, false) == 1);
        mat.rim_softness = 16.0f;
        assert(umber_ref_composite_rgba8(px16, W, H, NULL, &mat, NULL, &pl, false) == 1);
        mat.rim_softness = 48.0f;
        assert(umber_ref_composite_rgba8(px48, W, H, NULL, &mat, NULL, &pl, false) == 1);

        /* Interior stays bit-exact sharp across rim_softness = 0, 16, 48 when frost == 0. */
        for (int y = 72; y < 120; y++) {
            for (int x = 72; x < 120; x++) {
                size_t off = (size_t)(y * W + x) * 4;
                assert(memcmp(&px0[off], &px16[off], 4) == 0);
                assert(memcmp(&px0[off], &px48[off], 4) == 0);
            }
        }
        /* Outer rim strip softens monotonically in both X (top edge) and Y (left edge). */
        int c0 = axis == 0 ? span_contrast_r(px0, W, 68, 42, 124, 46) : span_contrast_r(px0, W, 42, 68, 46, 124);
        int c16 = axis == 0 ? span_contrast_r(px16, W, 68, 42, 124, 46) : span_contrast_r(px16, W, 42, 68, 46, 124);
        int c48 = axis == 0 ? span_contrast_r(px48, W, 68, 42, 124, 46) : span_contrast_r(px48, W, 42, 68, 46, 124);
        assert(c0 > 180 && c16 > 10 && c16 < c0 / 2 && c48 < c16 / 2);
    }

    /* 3. Frost independence: frost=8 keeps interior identical while rim softens further at rim_softness=32. */
    fill_vivid_stripe_bg(bg, W, H, 16, true);
    memcpy(px_f0, bg, sz);
    memcpy(px_f32, bg, sz);
    mat.frost = 8.0f;
    mat.rim_softness = 0.0f;
    assert(umber_ref_composite_rgba8(px_f0, W, H, NULL, &mat, NULL, &pl, false) == 1);
    mat.rim_softness = 32.0f;
    assert(umber_ref_composite_rgba8(px_f32, W, H, NULL, &mat, NULL, &pl, false) == 1);
    for (int y = 72; y < 120; y++) {
        for (int x = 72; x < 120; x++) {
            size_t off = (size_t)(y * W + x) * 4;
            assert(memcmp(&px_f0[off], &px_f32[off], 4) == 0);
        }
    }
    int cf0 = span_contrast_r(px_f0, W, 68, 42, 124, 46);
    int cf32 = span_contrast_r(px_f32, W, 68, 42, 124, 46);
    assert(cf0 > 40 && cf32 < cf0 / 2);

    /* 4. Rotated (turned), folded, mitred, and rim_scatter combinations all composite cleanly and soften the rim. */
    mat.frost = 0.0f;
    mat.rim_scatter = 6.0f;
    umber_ref_placement variants[3] = {pl, pl, pl};
    variants[0].turned = true;
    variants[0].turn_angle = 30.0f;
    variants[0].turn_pivot[0] = 96.0f;
    variants[0].turn_pivot[1] = 96.0f;
    variants[1].fold = 96.0f;
    variants[1].waist = 10.0f;
    variants[1].span = 24.0f;
    variants[2].radii[0] = variants[2].radii[1] = variants[2].radii[2] = variants[2].radii[3] = 4.0f;
    for (int vi = 0; vi < 3; vi++) {
        mat.mitred_corners = (vi == 2);
        memcpy(px0, bg, sz);
        memcpy(px48, bg, sz);
        mat.rim_softness = 0.0f;
        assert(umber_ref_composite_rgba8(px0, W, H, NULL, &mat, NULL, &variants[vi], false) == 1);
        mat.rim_softness = 32.0f;
        assert(umber_ref_composite_rgba8(px48, W, H, NULL, &mat, NULL, &variants[vi], false) == 1);
        int changed = 0;
        for (size_t i = 0; i < sz; i += 4) {
            if (px0[i] != px48[i] || px0[i + 1] != px48[i + 1] || px0[i + 2] != px48[i + 2]) {
                changed++;
            }
        }
        assert(changed > 200);
        /* Centre pixel stays unaffected by rim_softness when frost == 0. */
        size_t mid = (size_t)(96 * W + 96) * 4;
        assert(memcmp(&px0[mid], &px48[mid], 4) == 0);
    }

    free(bg);
    free(px0);
    free(px16);
    free(px48);
    free(px_f0);
    free(px_f32);
    printf("rim_softness OK\n");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s CORPUS_DIR\n", argv[0]);
        return 2;
    }
    test_manifest_and_corpus_parity(argv[1]);
    test_folded_dome_c1();
    test_unequal_corners_edge_gain();
    test_edge_gain_all_sides_and_short_tangency();
    test_narrow_fold_silhouette_and_identity();
    test_wide_band_and_sharp_corners();
    test_corner_bevel_modes();
    test_studio_grazing_and_jacobian();
    test_softbox_onb_continuity();
    test_copy_only_alpha_and_materials();
    test_exact_srgb_surface_terms();
    test_partial_alpha_opaque_over();
    test_intrinsic_fallback_opaque_invariant();
    test_active_partial_transmission_alpha();
    test_tiny_extents_finite();
    test_turned_rim_light_anchors();
    test_emission_glow_premul_and_fold();
    test_dome_optical_transport();
    test_rim_softness();
    printf("test_material_ref OK\n");
    return 0;
}
