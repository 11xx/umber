// Specialized instance shaders: premultiplied RGBA output over signed-distance coverage.
// Coverage rule, directional borders and lens compositing are documented in DEVELOPMENT.md.

#include "common.slang"

struct Instance {
    float4 quad;   // x0, y0, x1, y1 of the pixels it may touch (clipped on CPU)
    float4 box;    // the shape's or glyph's unclipped x, y, width, height
    float4 radii;  // top left, top right, bottom right, bottom left
    float4 clip;   // x0, y0, x1, y1 clip bounds applied to quad on CPU
    float4 c0;     // colour, straight; a lens's fold: its row, waist and span
    float4 c1;     // a gradient's or specular border's second colour; a lens's tint
    float4 p0;     // by kind
    float4 p1;     // an image's or glyph's texture rectangle; a specular border's tail; a lens's blurred region
    float4 p2;     // a lens's saturation, scatter and rim curve; a turned instance's cosine, sine and centre
    uint4 meta;    // kind, texture, element, flags
};

static const uint FILL = 1, GRADIENT = 2, BORDER = 3, ARC = 4, SHADOW = 5, IMAGE = 6, GLYPH = 7, LENS = 8, MATERIAL = 9;
static const uint COLOUR_GLYPH = 1, TURNED = 4, INST_FORCE_FALLBACK = 8, INST_GLASS = 16;

struct GpuMaterial {
    float4 base_colour;
    float4 emission;
    float4 absorption_glow;
    float4 tint;
    float4 rim_light_colour;
    float4 rim_light_colour2;
    float4 fallback_tail;
    float4 surface;
    float4 optics;
    float4 grade;
    float4 depth_rim;
    uint4 meta;
};

struct GpuStudioLight {
    float4 dir_hx;
    float4 right_hy;
    float4 radiance;
};

struct GpuStudio {
    GpuStudioLight lights[4];
    float4 ambient_zenith;
    float4 ambient_horizon;
    float4 ambient_nadir;
    uint4 meta;
};

#if defined(UMBER_WGSL) || defined(UMBER_VK_PAGED)
// Each textured draw binds a 16-texture page in set 1 and carries its slot table in Frame.pages.
static const uint PAGE = 16;
struct Frame {
    float2 viewport;  // the target's size in pixels
    uint first;       // the first instance of this draw
    uint lens_base;   // the texture a lens's own number counts from
    uint4 pages[PAGE / 4]; // the texture slot each binding of the page holds
};
#ifdef UMBER_WGSL
[[vk::binding(2, 0)]] ConstantBuffer<Frame> frame;
#else
[[vk::push_constant]] ConstantBuffer<Frame> frame;
#endif
[[vk::binding(1, 0)]] SamplerState linear_sampler;
#define PAGE_TEXTURE(k) [[vk::binding(k, 1)]] Texture2D page_##k;
PAGE_TEXTURE(0) PAGE_TEXTURE(1) PAGE_TEXTURE(2) PAGE_TEXTURE(3) PAGE_TEXTURE(4) PAGE_TEXTURE(5) PAGE_TEXTURE(6)
PAGE_TEXTURE(7) PAGE_TEXTURE(8) PAGE_TEXTURE(9) PAGE_TEXTURE(10) PAGE_TEXTURE(11) PAGE_TEXTURE(12)
PAGE_TEXTURE(13) PAGE_TEXTURE(14) PAGE_TEXTURE(15)
[[vk::binding(0, 2)]] StructuredBuffer<GpuMaterial> materials;
[[vk::binding(1, 2)]] ConstantBuffer<GpuStudio> studio;
#else
struct Frame {
    float2 viewport;  // the target's size in pixels
    uint first;       // the first instance of this draw
    uint lens_base;   // the texture a lens's own number counts from
};
[[vk::push_constant]] ConstantBuffer<Frame> frame;
[[vk::binding(1, 0)]] Sampler2D textures[];
[[vk::binding(0, 1)]] StructuredBuffer<GpuMaterial> materials;
[[vk::binding(1, 1)]] ConstantBuffer<GpuStudio> studio;
#endif
[[vk::binding(0, 0)]] StructuredBuffer<Instance> instances;

struct Out {
    float4 position : SV_Position;
    nointerpolation uint index : INDEX;
    // a turned instance's position turned back into its shape's own frame; a turn is affine, so it is
    // exact between the corners
    float2 turned : TURNED;
};

[shader("vertex")]
Out vertex_main(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
    uint index = frame.first + instance;
    float4 q = instances[index].quad;
    // two triangles: 0 1 2, 2 1 3 over the corners (x0 y0) (x1 y0) (x0 y1) (x1 y1)
    uint corner = vertex == 3 ? 2 : vertex == 4 ? 1 : vertex == 5 ? 3 : vertex;
    float2 p = float2((corner & 1) != 0 ? q.z : q.x, (corner & 2) != 0 ? q.w : q.y);
    Out o;
    float2 ndc = p / frame.viewport * 2.0 - 1.0;
#ifdef UMBER_WGSL
    ndc.y = -ndc.y;
#endif
    o.position = float4(ndc, 0.0, 1.0);
    o.index = index;
    float4 t = instances[index].p2;
    float2 d = p - t.zw;
    o.turned = (instances[index].meta.w & TURNED) != 0 ? t.zw + float2(t.x * d.x + t.y * d.y, t.x * d.y - t.y * d.x) : p;
    return o;
}

float2 shape_pos(Instance i, Out input) {
    return (i.meta.w & TURNED) != 0 ? input.turned : input.position.xy;
}

// The share of [s - 1/2, s + 1/2] within [lo, hi].
float span_over(float s, float lo, float hi) {
    return max(0.0, min(s + 0.5, hi) - max(s - 0.5, lo));
}

// The coverage rule over a band WIDE pixels in from the outline of a shape THICK across.
float band_cover(float s, float thick, float wide) {
    s = min(s, thick * 0.5);
    float over = span_over(s, 0.0, thick);
    if (2.0 * wide < thick) {
        over -= span_over(s, wide, thick - wide);
    }
    return over;
}

#if defined(UMBER_WGSL) || defined(UMBER_VK_PAGED)
uint find_page(uint t) {
    for (uint k = 0; k < PAGE; k++) {
        if (frame.pages[k / 4][k % 4] == t) {
            return k;
        }
    }
    return PAGE;
}

float4 sample_page(uint k, float2 uv) {
#define PAGE_CASE(k) case k: return page_##k.SampleLevel(linear_sampler, uv, 0.0);
    switch (k) {
    PAGE_CASE(0) PAGE_CASE(1) PAGE_CASE(2) PAGE_CASE(3) PAGE_CASE(4) PAGE_CASE(5) PAGE_CASE(6) PAGE_CASE(7)
    PAGE_CASE(8) PAGE_CASE(9) PAGE_CASE(10) PAGE_CASE(11) PAGE_CASE(12) PAGE_CASE(13) PAGE_CASE(14) PAGE_CASE(15)
    default: return float4(0.0);
    }
}

// Texture slot T, from the binding of the draw's page that holds it; nothing where none does.
float4 sample_texture(uint t, float2 uv) {
    return sample_page(find_page(t), uv);
}

// Paged glyph draws place the atlas (slot 0) at binding 0 of set 1.
float4 sample_atlas(uint t, float2 uv) {
    return page_0.SampleLevel(linear_sampler, uv, 0.0);
}
#else
float4 sample_texture(uint t, float2 uv) {
    return textures[NonUniformResourceIndex(t)].SampleLevel(uv, 0.0);
}

float4 sample_atlas(uint t, float2 uv) {
    return sample_texture(t, uv);
}
#endif

float4 border_colour(float4 c0, float4 c1, float4 p0, float tail, float2 rel) {
    float t = clamp(dot(rel, p0.yz) + 0.5, 0.0, 1.0);
    float4 c;
    if (p0.w < 1.5) {
        c = lerp(c0, c1, t);
    } else {
        float lo = clamp(t / 0.38, 0.0, 1.0);
        float hi = clamp((t - 0.62) / 0.38, 0.0, 1.0);
        c = lerp(lerp(c0, c1, lo), lerp(c1, c0, tail), hi);
    }
    return c;
}

// Untextured flat primitives: FILL, GRADIENT, BORDER (flat/gradient/specular) and PUNCH.
[shader("fragment")]
float4 flat_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    float2 p = shape_pos(i, input);
    uint kind = i.meta.x;
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float thick = min(i.box.z, i.box.w);
    float4 colour = i.c0;
    float s = -rounded_box(p - centre, half_size, i.radii);
    float cover;
    if (kind == BORDER) {
        cover = band_cover(s, thick, i.p0.x);
        if (i.p0.w > 0.0) {
            colour = border_colour(i.c0, i.c1, i.p0, i.p1.x, p - centre);
        }
    } else {
        cover = span_over(min(s, thick * 0.5), 0.0, thick);
        if (kind == GRADIENT) {
            float t = clamp(dot(p - centre, i.p0.xy) + 0.5, 0.0, 1.0);
            colour = lerp(i.c0, i.c1, t);
        }
    }
    float a = colour.a * clamp(cover, 0.0, 1.0);
    return float4(colour.rgb * a, a);
}

#if defined(UMBER_WGSL) || defined(UMBER_VK_PAGED)
// Untextured analytic primitives: ARC and SHADOW.
[shader("fragment")]
float4 solid_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    float2 p = shape_pos(i, input);
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float cover;
    if (i.meta.x == ARC) {
        float radius = min(i.box.z, i.box.w) * 0.5;
        float2 d = p - centre;
        cover = band_cover(radius - length(d), 2.0 * radius, i.p0.x);
        if (i.p0.z < 1.0) {
            float turn = atan2(d.x, -d.y) / (2.0 * 3.14159265);
            float along = frac(turn - i.p0.y + 1.0);
            cover = along <= i.p0.z ? cover : 0.0;
        }
    } else {
        float d = rounded_box(p - centre, half_size, float4(i.p0.y));
        cover = 0.5 - 0.5 * erf_of(d / (i.p0.x * 0.5 * 1.41421356));
    }
    float a = i.c0.a * clamp(cover, 0.0, 1.0);
    return float4(i.c0.rgb * a, a);
}

// Textured primitives: IMAGE and GLYPH.
[shader("fragment")]
float4 textured_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    float2 p = shape_pos(i, input);
    float4 colour = i.c0;
    float cover = 1.0;
    if (i.meta.x == IMAGE) {
        float2 centre = i.box.xy + 0.5 * i.box.zw;
        float2 half_size = 0.5 * i.box.zw;
        float thick = min(i.box.z, i.box.w);
        cover = band_cover(-rounded_box(p - centre, half_size, i.radii), thick, 1e9);
        float2 uv = (p - i.box.xy) / i.box.zw;
        colour = i.c0 * sample_texture(i.meta.y, lerp(i.p1.xy, i.p1.zw, uv));
    } else {
        float2 origin = i.box.z > 0.0 ? i.box.xy : i.quad.xy;
        float2 extent = i.box.z > 0.0 ? i.box.zw : (i.quad.zw - i.quad.xy);
        float2 uv = (p - origin) / extent;
        float2 at = lerp(i.p1.xy, i.p1.zw, uv);
        float2 lo = i.p1.xy + 0.5 / 2048.0;
        float2 hi = i.p1.zw - 0.5 / 2048.0;
        float2 centre_uv = clamp(at, lo, hi);
        cover = sample_atlas(i.meta.y, centre_uv).r;
        if ((i.meta.w & COLOUR_GLYPH) != 0) {
            // Premultiplied RGBA in four planes, each one quarter of the atlas side.
            float green = sample_atlas(i.meta.y, centre_uv + float2(0.25, 0.0)).r;
            float blue = sample_atlas(i.meta.y, centre_uv + float2(0.0, 0.25)).r;
            float alpha = sample_atlas(i.meta.y, centre_uv + float2(0.25, 0.25)).r;
            return float4(cover, green, blue, alpha) * i.c0.a;
        }
        if (i.p0.x > 0.0) {
            // Take four samples over a minified pixel, staying in this glyph's padded rectangle.
            float2 d = 0.25 * (i.p1.zw - i.p1.xy) / extent;
            cover = 0.25 * (
                sample_atlas(i.meta.y, clamp(at - d, lo, hi)).r +
                sample_atlas(i.meta.y, clamp(at + float2(d.x, -d.y), lo, hi)).r +
                sample_atlas(i.meta.y, clamp(at + float2(-d.x, d.y), lo, hi)).r +
                sample_atlas(i.meta.y, clamp(at + d, lo, hi)).r);
        }
    }
    float a = colour.a * clamp(cover, 0.0, 1.0);
    return float4(colour.rgb * a, a);
}
#endif

// A lens's outline at P: its rounded box's distance, drawn in at its fold (c0: the fold's row, its
// waist and span) by WAIST (1 - t^2)^2, t the row's distance from the fold over the span.
float lens_outline(Instance i, float2 p) {
    float d = rounded_box(p - (i.box.xy + 0.5 * i.box.zw), 0.5 * i.box.zw, i.radii);
    float t = (p.y - i.c0.x) / i.c0.z;
    if (i.c0.y > 0.0 && abs(t) < 1.0) {
        float b = 1.0 - t * t;
        d += i.c0.y * b * b;
    }
    return d;
}

// A lens over its surface: the blurred backdrop, read where its rim bends it to and, where the rim
// scatters, averaged from there inward, drawn from its grey by the saturation, the tint over it,
// dithered to the 8-bit target, its edge antialiased, premultiplied.
float4 lens_composite(Instance i, float2 p) {
    float4 region = i.p1;
    float reach = i.p0.x, band = i.p0.y, opacity = i.p0.z, dither = i.p0.w;
    float vivid = i.p2.x, scatter = i.p2.y, rim_curve = i.p2.z;
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float d;
    float2 g = float2(0.0);
    float n = 0.0;
    bool rim_active = band > 0.0 && (reach != 0.0 || scatter != 0.0);
    if (i.c0.y > 0.0) {
        // a fold's outline is no distance: over its change across a pixel, it is one at the edge
        d = lens_outline(i, p);
        g = float2(lens_outline(i, p + float2(0.5, 0.0)) - lens_outline(i, p - float2(0.5, 0.0)),
                   lens_outline(i, p + float2(0.0, 0.5)) - lens_outline(i, p - float2(0.0, 0.5)));
        n = length(g);
        d = n > 0.0 ? d / n : d;
    } else {
        d = rounded_box(p - centre, half_size, i.radii);
        if (rim_active && -d < band) {
            g = float2(rounded_box(p + float2(0.5, 0.0) - centre, half_size, i.radii) - rounded_box(p - float2(0.5, 0.0) - centre, half_size, i.radii),
                       rounded_box(p + float2(0.0, 0.5) - centre, half_size, i.radii) - rounded_box(p - float2(0.0, 0.5) - centre, half_size, i.radii));
            n = length(g);
        }
    }
    float2 q = p;
    float2 smear = float2(0.0);
    if (rim_active && -d < band) {
        float k = clamp(1.0 - (-d) / band, 0.0, 1.0);
        if (n > 0.0 && k > 0.0) {
            if (rim_curve > 0.0) {
                float2 local = p - centre;
                float r_corner = local.x < 0.0 ? (local.y < 0.0 ? i.radii.x : i.radii.w)
                                               : (local.y < 0.0 ? i.radii.y : i.radii.z);
                r_corner = min(r_corner, min(half_size.x, half_size.y));
                float2 inner = max(half_size - r_corner, float2(0.0));
                float edge_pos = 0.0;
                if (inner.x >= inner.y) {
                    if (inner.x > 0.0 && abs(local.x) < inner.x) {
                        edge_pos = clamp(1.0 - abs(local.x) / max(inner.x, 1.0), 0.0, 1.0);
                    }
                } else if (inner.y > 0.0 && abs(local.y) < inner.y) {
                    edge_pos = clamp(1.0 - abs(local.y) / max(inner.y, 1.0), 0.0, 1.0);
                }
                float taper = 1.0 - 0.45 * rim_curve * (edge_pos * edge_pos * (3.0 - 2.0 * edge_pos));
                float bend_k = lerp(k * k, k * k * k, rim_curve) * taper;
                float scatter_k = lerp(k, k * k, 0.5 * rim_curve) * taper;
                q = p + g / n * reach * bend_k;
                smear = -g / n * scatter * scatter_k;
            } else {
                q = p + g / n * reach * k * k;
                smear = -g / n * scatter * k;
            }
        }
    }
#ifdef UMBER_VK_PAGED
    // Paged Vulkan binds the lens's blurred backdrop directly at binding 0 of set 1.
    float3 c = page_0.SampleLevel(linear_sampler, (q - region.xy) / region.zw, 0.0).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += page_0.SampleLevel(linear_sampler, (q + smear * (float(s) / 7.0) - region.xy) / region.zw, 0.0).rgb;
        }
        c /= 8.0;
    }
#elif defined(UMBER_WGSL)
    uint slot = find_page(i.meta.y + frame.lens_base);
    float3 c = sample_page(slot, (q - region.xy) / region.zw).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += sample_page(slot, (q + smear * (float(s) / 7.0) - region.xy) / region.zw).rgb;
        }
        c /= 8.0;
    }
#else
    uint t = i.meta.y + frame.lens_base;
    float3 c = sample_texture(t, (q - region.xy) / region.zw).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += sample_texture(t, (q + smear * (float(s) / 7.0) - region.xy) / region.zw).rgb;
        }
        c /= 8.0;
    }
#endif
    float grey = dot(c, float3(0.213, 0.715, 0.072));
    c = clamp(grey + (c - grey) * (1.0 + vivid), 0.0, 1.0);
    c = lerp(c, i.c1.rgb, i.c1.a);
    float noise = frac(52.9829189 * frac(dot(floor(p), float2(0.06711056, 0.00583715))));
    c += (noise - 0.5) * dither / 255.0;
    float coverage = clamp(0.5 - d, 0.0, 1.0) * opacity;
    return float4(c * coverage, coverage);
}

#if defined(UMBER_WGSL) || defined(UMBER_VK_PAGED)
// Glass lens composite primitive: LENS.
[shader("fragment")]
float4 lens_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    return lens_composite(i, input.position.xy);
}
#else
// Bindless primary shader: single-draw batching for standard shapes and lenses.
[shader("fragment")]
float4 fragment_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    float2 p = input.position.xy;
    if ((i.meta.w & TURNED) != 0) {
        // the pixel turned back about the turn's centre, into the shape's own frame
        p = input.turned;
    }
    uint kind = i.meta.x;
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float thick = min(i.box.z, i.box.w);
    float4 colour = i.c0;
    float cover = 1.0;
    if (kind == FILL || kind == GRADIENT || kind == IMAGE) {
        cover = band_cover(-rounded_box(p - centre, half_size, i.radii), thick, 1e9);
        if (kind == GRADIENT) {
            float t = clamp(dot(p - centre, i.p0.xy) + 0.5, 0.0, 1.0);
            colour = lerp(i.c0, i.c1, t);
        } else if (kind == IMAGE) {
            float2 uv = (p - i.box.xy) / i.box.zw;
            colour = i.c0 * sample_texture(i.meta.y, lerp(i.p1.xy, i.p1.zw, uv));
        }
    } else if (kind == BORDER) {
        cover = band_cover(-rounded_box(p - centre, half_size, i.radii), thick, i.p0.x);
    } else if (kind == ARC) {
        float radius = thick * 0.5;
        float2 d = p - centre;
        cover = band_cover(radius - length(d), 2.0 * radius, i.p0.x);
        if (i.p0.z < 1.0) {
            float turn = atan2(d.x, -d.y) / (2.0 * 3.14159265);
            float along = frac(turn - i.p0.y + 1.0);
            cover = along <= i.p0.z ? cover : 0.0;
        }
    } else if (kind == SHADOW) {
        float d = rounded_box(p - centre, half_size, float4(i.p0.y));
        cover = 0.5 - 0.5 * erf_of(d / (i.p0.x * 0.5 * 1.41421356));
    } else if (kind == GLYPH) {
        float2 origin = i.box.z > 0.0 ? i.box.xy : i.quad.xy;
        float2 extent = i.box.z > 0.0 ? i.box.zw : (i.quad.zw - i.quad.xy);
        float2 uv = (p - origin) / extent;
        float2 at = lerp(i.p1.xy, i.p1.zw, uv);
        float2 lo = i.p1.xy + 0.5 / 2048.0;
        float2 hi = i.p1.zw - 0.5 / 2048.0;
        float2 centre_uv = clamp(at, lo, hi);
        cover = sample_texture(i.meta.y, centre_uv).r;
        if ((i.meta.w & COLOUR_GLYPH) != 0) {
            // Premultiplied RGBA in four planes, each one quarter of the atlas side.
            float green = sample_texture(i.meta.y, centre_uv + float2(0.25, 0.0)).r;
            float blue = sample_texture(i.meta.y, centre_uv + float2(0.0, 0.25)).r;
            float alpha = sample_texture(i.meta.y, centre_uv + float2(0.25, 0.25)).r;
            return float4(cover, green, blue, alpha) * i.c0.a;
        }
        float2 step = (i.p1.zw - i.p1.xy) / extent;
        if (i.p0.x > 0.0) {
            // Take four samples over a minified pixel, staying in this glyph's padded rectangle.
            float2 d = 0.25 * step;
            cover = 0.25 * (
                sample_texture(i.meta.y, clamp(at - d, lo, hi)).r +
                sample_texture(i.meta.y, clamp(at + float2(d.x, -d.y), lo, hi)).r +
                sample_texture(i.meta.y, clamp(at + float2(-d.x, d.y), lo, hi)).r +
                sample_texture(i.meta.y, clamp(at + d, lo, hi)).r);
        }
    } else if (kind == LENS) {
        return lens_composite(i, p);
    }
    float a = colour.a * clamp(cover, 0.0, 1.0);
    return float4(colour.rgb * a, a);
}
#endif

// Analytic signed distance and outward unit gradient of a rounded box.
void rounded_box_grad(float2 local, float2 half_size, float4 radii, out float out_d, out float2 out_g) {
    float rho0 = max(min(half_size.x, half_size.y), 0.0);
    float r = local.x < 0.0 ? (local.y < 0.0 ? radii.x : radii.w) : (local.y < 0.0 ? radii.y : radii.z);
    r = clamp(r, 0.0, rho0);
    float2 s = float2(local.x < 0.0 ? -1.0 : 1.0, local.y < 0.0 ? -1.0 : 1.0);
    float2 q = abs(local) - half_size + r;
    if (q.x > 0.0 && q.y > 0.0) {
        float len = length(q);
        out_d = len - r;
        out_g = len > 1e-7 ? s * (q / len) : s * 0.70710678;
    } else if (q.x > q.y) {
        out_d = q.x - r;
        out_g = float2(s.x, 0.0);
    } else if (q.y > q.x) {
        out_d = q.y - r;
        out_g = float2(0.0, s.y);
    } else {
        out_d = q.x - r;
        out_g = s * 0.70710678;
    }
}

// Analytic folded outline distance and outward unit gradient.
void folded_outline_grad(float2 local, float py, float2 half_size, float4 radii, float4 fold_info,
                         out float out_d, out float2 out_unit, out float out_has_grad) {
    float d_box;
    float2 g;
    rounded_box_grad(local, half_size, radii, d_box, g);
    float d_fold = d_box;
    bool has_fold = fold_info.y > 0.0 && fold_info.z > 0.0;
    float dg_y = 0.0;
    if (has_fold) {
        float t = (py - fold_info.x) / fold_info.z;
        if (abs(t) < 1.0) {
            float omt2 = 1.0 - t * t;
            d_fold += fold_info.y * omt2 * omt2;
            dg_y = -4.0 * fold_info.y * t * omt2 / fold_info.z;
            g.y += dg_y;
        }
    }
    float d_norm = 0.0;
    out_unit = float2(0.0);
    out_has_grad = 0.0;
    if (abs(dg_y) > 1e18) {
        out_unit = float2(0.0, dg_y > 0.0 ? 1.0 : -1.0);
        out_has_grad = 1.0;
    } else {
        float n = length(g);
        d_norm = d_fold / max(n, 1.0);
        if (n > 1e-7) {
            out_unit = g / n;
            out_has_grad = 1.0;
        }
    }
    out_d = (has_fold && d_fold > 0.0) ? max(d_norm, d_box) : d_norm;
}

float smoothstep01(float x) {
    float t = clamp(x, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

float side_edge_pos(float coord, float lo, float hi) {
    float half_span = 0.5 * (hi - lo);
    if (!(half_span > 0.0) || coord <= lo || coord >= hi) {
        return 0.0;
    }
    float mid = 0.5 * (lo + hi);
    return clamp(1.0 - abs(coord - mid) / half_span, 0.0, 1.0);
}

// Continuous whole-side edge gain taper across all four sides between optical corner tangencies.
float continuous_edge_taper(float2 local, float2 half_size, float4 r, float2 n_unit, float gain) {
    float u_top = side_edge_pos(local.x, -half_size.x + r.x, half_size.x - r.y);
    float u_bot = side_edge_pos(local.x, -half_size.x + r.w, half_size.x - r.z);
    float u_left = side_edge_pos(local.y, -half_size.y + r.x, half_size.y - r.w);
    float u_right = side_edge_pos(local.y, -half_size.y + r.y, half_size.y - r.z);
    float w_top = max(-n_unit.y, 0.0);
    float w_bot = max(n_unit.y, 0.0);
    float w_left = max(-n_unit.x, 0.0);
    float w_right = max(n_unit.x, 0.0);
    float weight_pos = (w_top * w_top) * smoothstep01(u_top) + (w_bot * w_bot) * smoothstep01(u_bot) +
                       (w_left * w_left) * smoothstep01(u_left) + (w_right * w_right) * smoothstep01(u_right);
    return 1.0 - 0.45 * gain * clamp(weight_pos, 0.0, 1.0);
}

// C^1 squared-distance dome gradient (unfolded spine and folded waist).
float2 eval_dome_grad(float bulge, float2 local, float py, float2 half_size, float rho0, float4 fold_info) {
    if (bulge == 0.0 || !(rho0 > 0.0)) {
        return float2(0.0);
    }
    float2 d = local;
    if (half_size.x >= half_size.y) {
        float half_spine = half_size.x - half_size.y;
        d.x -= clamp(d.x, -half_spine, half_spine);
    } else {
        float half_spine = half_size.y - half_size.x;
        d.y -= clamp(d.y, -half_spine, half_spine);
    }
    float2 n = d / rho0;
    float u = dot(n, n);
    float2 du_r0 = 2.0 * n;
    if (fold_info.y > 0.0 && fold_info.z > 0.0) {
        float wr = clamp(fold_info.y / rho0, 0.0, 1.0);
        float alpha = wr * (2.0 - wr);
        float t = (py - fold_info.x) / fold_info.z;
        if (abs(t) < 1.0) {
            float omt2 = 1.0 - t * t;
            u += alpha * omt2 * omt2;
            du_r0.y += alpha * (-4.0 * t * omt2) * (rho0 / fold_info.z);
        }
    }
    float dm = max(1.0 - u, 0.0);
    if (dm <= 0.0) {
        return float2(0.0);
    }
    return (-2.0 * bulge * dm) * du_r0;
}

// Corrected rim displacement gradient and inward scatter vector on the raised optical outline.
void eval_material_rim(GpuMaterial m, float2 local, float py, float2 half_size, float rho0, float4 r_true,
                       float4 fold_info, out float2 disp_rim, out float2 smear) {
    disp_rim = float2(0.0);
    smear = float2(0.0);
    float band_eff = min(max(m.optics.z, 0.0), rho0);
    if (band_eff <= 1e-18) {
        return;
    }
    float4 r_opt = min(max(r_true, float4(band_eff)), float4(rho0));
    float d_rim;
    float2 n_unit;
    float has_grad;
    if (fold_info.y > 0.0 && fold_info.z > 0.0) {
        folded_outline_grad(local, py, half_size, r_opt, fold_info, d_rim, n_unit, has_grad);
    } else {
        float2 g_rim;
        rounded_box_grad(local, half_size, r_opt, d_rim, g_rim);
        float n_rim = length(g_rim);
        n_unit = n_rim > 1e-7 ? g_rim / n_rim : float2(0.0);
        has_grad = n_rim > 1e-7 ? 1.0 : 0.0;
    }
    float s_rim = -d_rim;
    if (s_rim >= band_eff || has_grad <= 0.0) {
        return;
    }
    float k = clamp(1.0 - s_rim / band_eff, 0.0, 1.0);
    if (k <= 0.0) {
        return;
    }
    float c = clamp(m.optics.w, 0.0, 1.0);
    float w = lerp(k * k, k * k * k, c);
    float gain = clamp(m.grade.x, 0.0, 1.0);
    float taper = gain > 0.0 ? continuous_edge_taper(local, half_size, r_opt, n_unit, gain) : 1.0;
    disp_rim = (-w * taper) * n_unit;
    float scatter_k = lerp(k, k * k, 0.5 * c) * taper;
    smear = -n_unit * m.grade.y * scatter_k;
}

// Dedicated opaque/fallback material entry point (zero backdrop bindings).
[shader("fragment")]
float4 material_opaque_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    GpuMaterial m = materials[i.meta.w >> 8];
    float2 p = shape_pos(i, input);
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float rho0 = min(half_size.x, half_size.y);
    if (!(rho0 > 0.0)) {
        return float4(0.0);
    }
    float4 r_true = clamp(i.radii, float4(0.0), float4(rho0));
    float cover;
    if (i.c0.y > 0.0 && i.c0.z > 0.0) {
        float d;
        if (m.meta.y != 0) {
            d = lens_outline(i, p);
            float2 g = float2(lens_outline(i, p + float2(0.5, 0.0)) - lens_outline(i, p - float2(0.5, 0.0)),
                              lens_outline(i, p + float2(0.0, 0.5)) - lens_outline(i, p - float2(0.0, 0.5)));
            float n = length(g);
            d = n > 0.0 ? d / n : d;
        } else {
            float2 dummy_u;
            float dummy_h;
            folded_outline_grad(p - centre, p.y, half_size, r_true, i.c0, d, dummy_u, dummy_h);
        }
        cover = clamp(0.5 - d, 0.0, 1.0);
    } else {
        float thick = min(i.box.z, i.box.w);
        float s = -rounded_box(p - centre, half_size, r_true);
        cover = clamp(span_over(min(s, thick * 0.5), 0.0, thick), 0.0, 1.0);
    }
    float4 col = (i.meta.w & INST_FORCE_FALLBACK) != 0 ? float4(m.fallback_tail.rgb, 1.0) : m.base_colour;
    float dither = studio.meta.x == 0xffffffffu ? 0.0 : i.p0.x;
    float noise = frac(52.9829189 * frac(dot(floor(input.position.xy), float2(0.06711056, 0.00583715))));
    float3 rgb = clamp(col.rgb + (noise - 0.5) * dither / 255.0, 0.0, 1.0);
    float a = clamp(col.a, 0.0, 1.0) * cover * clamp(i.c0.w, 0.0, 1.0);
    return float4(rgb * a, a);
}

// Dedicated transmissive material entry point (legacy compat or corrected rim/dome geometry).
[shader("fragment")]
float4 material_glass_main(Out input) : SV_Target {
    Instance i = instances[input.index];
    GpuMaterial m = materials[i.meta.w >> 8];
    float2 p = input.position.xy;
    float4 region = i.p1;
    float opacity = i.c0.w;
    float dither = studio.meta.x == 0xffffffffu ? 0.0 : i.p0.x;
    float vivid = m.grade.z;
    float2 centre = i.box.xy + 0.5 * i.box.zw;
    float2 half_size = 0.5 * i.box.zw;
    float rho0 = min(half_size.x, half_size.y);
    if (!(rho0 > 0.0)) {
        return float4(0.0);
    }
    float d;
    float2 q = p;
    float2 smear = float2(0.0);
    if (m.meta.y != 0) {
        float reach = -m.optics.y, band = m.optics.z, scatter = m.grade.y, rim_curve = m.optics.w;
        float2 g = float2(0.0);
        float n = 0.0;
        bool rim_active = band > 0.0 && (reach != 0.0 || scatter != 0.0);
        if (i.c0.y > 0.0) {
            d = lens_outline(i, p);
            g = float2(lens_outline(i, p + float2(0.5, 0.0)) - lens_outline(i, p - float2(0.5, 0.0)),
                       lens_outline(i, p + float2(0.0, 0.5)) - lens_outline(i, p - float2(0.0, 0.5)));
            n = length(g);
            d = n > 0.0 ? d / n : d;
        } else {
            d = rounded_box(p - centre, half_size, i.radii);
            if (rim_active && -d < band) {
                g = float2(rounded_box(p + float2(0.5, 0.0) - centre, half_size, i.radii) - rounded_box(p - float2(0.5, 0.0) - centre, half_size, i.radii),
                           rounded_box(p + float2(0.0, 0.5) - centre, half_size, i.radii) - rounded_box(p - float2(0.0, 0.5) - centre, half_size, i.radii));
                n = length(g);
            }
        }
        if (rim_active && -d < band) {
            float k = clamp(1.0 - (-d) / band, 0.0, 1.0);
            if (n > 0.0 && k > 0.0) {
                if (rim_curve > 0.0) {
                    float2 local = p - centre;
                    float r_corner = local.x < 0.0 ? (local.y < 0.0 ? i.radii.x : i.radii.w)
                                                   : (local.y < 0.0 ? i.radii.y : i.radii.z);
                    r_corner = min(r_corner, rho0);
                    float2 inner = max(half_size - r_corner, float2(0.0));
                    float edge_pos = 0.0;
                    if (inner.x >= inner.y) {
                        if (inner.x > 0.0 && abs(local.x) < inner.x) {
                            edge_pos = clamp(1.0 - abs(local.x) / max(inner.x, 1.0), 0.0, 1.0);
                        }
                    } else if (inner.y > 0.0 && abs(local.y) < inner.y) {
                        edge_pos = clamp(1.0 - abs(local.y) / max(inner.y, 1.0), 0.0, 1.0);
                    }
                    float taper = 1.0 - 0.45 * rim_curve * (edge_pos * edge_pos * (3.0 - 2.0 * edge_pos));
                    float bend_k = lerp(k * k, k * k * k, rim_curve) * taper;
                    float scatter_k = lerp(k, k * k, 0.5 * rim_curve) * taper;
                    q = p + g / n * reach * bend_k;
                    smear = -g / n * scatter * scatter_k;
                } else {
                    q = p + g / n * reach * k * k;
                    smear = -g / n * scatter * k;
                }
            }
        }
    } else {
        float2 local = p - centre;
        float4 r_true = clamp(i.radii, float4(0.0), float4(rho0));
        if (i.c0.y > 0.0 && i.c0.z > 0.0) {
            float2 dummy_u;
            float dummy_h;
            folded_outline_grad(local, p.y, half_size, r_true, i.c0, d, dummy_u, dummy_h);
        } else {
            d = rounded_box(local, half_size, r_true);
        }
        float2 disp_rim = float2(0.0);
        if (m.optics.y != 0.0 || m.grade.y > 0.0) {
            eval_material_rim(m, local, p.y, half_size, rho0, r_true, i.c0, disp_rim, smear);
        }
        float2 grad_dome = float2(0.0);
        if (m.optics.y != 0.0 && m.depth_rim.y != 0.0) {
            grad_dome = eval_dome_grad(m.depth_rim.y, local, p.y, half_size, rho0, i.c0);
        }
        q = p + m.optics.y * (disp_rim + grad_dome);
    }
#ifdef UMBER_VK_PAGED
    float3 c = page_0.SampleLevel(linear_sampler, (q - region.xy) / region.zw, 0.0).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += page_0.SampleLevel(linear_sampler, (q + smear * (float(s) / 7.0) - region.xy) / region.zw, 0.0).rgb;
        }
        c /= 8.0;
    }
#elif defined(UMBER_WGSL)
    uint slot = find_page(i.meta.y + frame.lens_base);
    float3 c = sample_page(slot, (q - region.xy) / region.zw).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += sample_page(slot, (q + smear * (float(s) / 7.0) - region.xy) / region.zw).rgb;
        }
        c /= 8.0;
    }
#else
    uint t = i.meta.y + frame.lens_base;
    float3 c = sample_texture(t, (q - region.xy) / region.zw).rgb;
    if (dot(smear, smear) > 0.0) {
        for (int s = 1; s < 8; s++) {
            c += sample_texture(t, (q + smear * (float(s) / 7.0) - region.xy) / region.zw).rgb;
        }
        c /= 8.0;
    }
#endif
    float grey = dot(c, float3(0.213, 0.715, 0.072));
    c = clamp(grey + (c - grey) * (1.0 + vivid), 0.0, 1.0);
    c = lerp(c, m.tint.rgb, m.tint.a);
    float noise = frac(52.9829189 * frac(dot(floor(p), float2(0.06711056, 0.00583715))));
    c += (noise - 0.5) * dither / 255.0;
    float coverage = clamp(0.5 - d, 0.0, 1.0) * opacity;
    return float4(c * coverage, coverage);
}
