// A lens's backdrop passes, each a triangle over its whole target: what lies behind it averaged
// down to a texel for every FACTOR pixels a side, then a separable Gaussian across and along.

struct Pass {
    float4 uv;      // the source's texture coordinates at the target's top left and bottom right
    float2 texel;   // one source pixel (down) or one texel along the pass (blur), in texture coordinates
    float factor;   // down: pixels to a texel, a side; blur: the deviation, in texels
    float radius;   // down: > 0.5 decodes premultiplied sRGB to linear; blur: taps each side, in texels
};

#ifdef UMBER_WGSL
[[vk::binding(2, 0)]] ConstantBuffer<Pass> pass;
#else
[[vk::push_constant]] ConstantBuffer<Pass> pass;
#endif
[[vk::binding(0, 0)]] Sampler2D source;

struct Out {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
Out cover_main(uint vertex : SV_VertexID) {
    float2 t = float2((vertex << 1) & 2, vertex & 2);
    Out o;
    o.position = float4(t * 2.0 - 1.0, 0.0, 1.0);
#ifdef UMBER_WGSL
    o.position.y = -o.position.y;
#endif
    o.uv = lerp(pass.uv.xy, pass.uv.zw, t);
    return o;
}

// Tap K of an axis, pairs of pixels from the centre outward on both sides: its offset in pixels,
// between the two pixels it reads, and its weight, theirs together; a tent of half-width F.
float2 tap(int k, float f) {
    float a = 2.0 * float(k >> 1) + 0.5;
    float wa = 1.0 - a / f, wb = 1.0 - (a + 1.0) / f;
    float side = (k & 1) == 0 ? 1.0 : -1.0;
    return float2(side * (a + wb / (wa + wb)), wa + wb);
}

float srgb_to_linear_ch(float c) {
    float x = clamp(c, 0.0, 1.0);
    return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
}

float4 decode_premul_linear(float4 s) {
    if (s.a > 1e-6) {
        float3 st = clamp(s.rgb / s.a, 0.0, 1.0);
        return float4(srgb_to_linear_ch(st.r) * s.a, srgb_to_linear_ch(st.g) * s.a, srgb_to_linear_ch(st.b) * s.a, s.a);
    }
    return float4(0.0, 0.0, 0.0, s.a);
}

[shader("fragment")]
float4 down_main(Out input) : SV_Target {
    int f = int(pass.factor + 0.5);
    bool linear_light = pass.radius > 0.5;
    if (f <= 1) {
        float4 s = source.SampleLevel(input.uv, 0.0);
        return linear_light ? decode_premul_linear(s) : s;
    }
    float4 sum = float4(0.0);
    float total = 0.0;
    if (linear_light) {
        int taps = 2 * f;
        for (int j = 0; j < taps; j++) {
            float oy = float(j) - pass.factor + 0.5;
            float wy = 1.0 - abs(oy) / pass.factor;
            for (int i = 0; i < taps; i++) {
                float ox = float(i) - pass.factor + 0.5;
                float wx = 1.0 - abs(ox) / pass.factor;
                float w = wx * wy;
                sum += decode_premul_linear(source.SampleLevel(input.uv + float2(ox, oy) * pass.texel, 0.0)) * w;
                total += w;
            }
        }
        return sum / total;
    }
    for (int j = 0; j < f; j++) {
        float2 tj = tap(j, pass.factor);
        for (int i = 0; i < f; i++) {
            float2 ti = tap(i, pass.factor);
            sum += source.SampleLevel(input.uv + float2(ti.x, tj.x) * pass.texel, 0.0) * (ti.y * tj.y);
            total += ti.y * tj.y;
        }
    }
    return sum / total;
}

[shader("fragment")]
float4 blur_main(Out input) : SV_Target {
#ifdef UMBER_WGSL
    float2 half_step = 0.5 * abs(pass.texel);
    float2 uv_lo = pass.uv.xy + half_step;
    float2 uv_hi = pass.uv.zw - half_step;
    float4 sum = source.SampleLevel(clamp(input.uv, uv_lo, uv_hi), 0.0);
#else
    float4 sum = source.SampleLevel(input.uv, 0.0);
#endif
    float total = 1.0;
    int r = int(pass.radius + 0.5);
    float k = -0.5 / (pass.factor * pass.factor);
    float step = exp(k);
    float step2 = step * step;
    float w = step;
    float d = step * step2;
    for (int i = 1; i <= r; i += 2) {
        float a = w;
        w *= d;
        d *= step2;
        float b = i + 1 <= r ? w : 0.0;
        w *= d;
        d *= step2;
        float ab = a + b;
        float at = float(i) + b / ab;
#ifdef UMBER_WGSL
        float2 u0 = clamp(input.uv + pass.texel * at, uv_lo, uv_hi);
        float2 u1 = clamp(input.uv - pass.texel * at, uv_lo, uv_hi);
        sum += (source.SampleLevel(u0, 0.0) + source.SampleLevel(u1, 0.0)) * ab;
#else
        sum += (source.SampleLevel(input.uv + pass.texel * at, 0.0) + source.SampleLevel(input.uv - pass.texel * at, 0.0)) * ab;
#endif
        total += 2.0 * ab;
    }
    return sum / total;
}
