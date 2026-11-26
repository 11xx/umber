// A lens's backdrop passes, each a triangle over its whole target: what lies behind it averaged
// down to a texel for every FACTOR pixels a side, then a separable Gaussian across and along.

struct Pass {
    float4 uv;      // the source's texture coordinates at the target's top left and bottom right
    float2 texel;   // one source pixel (down) or one texel along the pass (blur), in texture coordinates
    float factor;   // down: pixels to a texel, a side; blur: the deviation, in texels
    float radius;   // blur: taps each side, in texels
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

[shader("fragment")]
float4 down_main(Out input) : SV_Target {
    int f = int(pass.factor + 0.5);
    if (f <= 1) {
        return source.SampleLevel(input.uv, 0.0);
    }
    float4 sum = float4(0.0);
    float total = 0.0;
    for (int j = 0; j < f; j++) {
        float2 tj = tap(j, pass.factor);
        for (int i = 0; i < f; i++) {
            float2 ti = tap(i, pass.factor);
            sum += source.SampleLevel(input.uv + float2(ti.x, tj.x) * pass.texel, 0.0) * (ti.y * tj.y);
            total += ti.y * tj.y;
        }
    }
    float4 res = sum / total;
    float noise = frac(52.9829189 * frac(dot(floor(input.position.xy), float2(0.06711056, 0.00583715))));
    res.rgb = clamp(res.rgb + (noise - 0.5) / 1023.0, 0.0, 1.0);
    return res;
}

[shader("fragment")]
float4 blur_main(Out input) : SV_Target {
    float4 sum = source.SampleLevel(input.uv, 0.0);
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
        sum += (source.SampleLevel(input.uv + pass.texel * at, 0.0) + source.SampleLevel(input.uv - pass.texel * at, 0.0)) * ab;
        total += 2.0 * ab;
    }
    float4 res = sum / total;
    float noise = frac(52.9829189 * frac(dot(floor(input.position.xy), float2(0.06711056, 0.00583715))));
    res.rgb = clamp(res.rgb + (noise - 0.5) / 1023.0, 0.0, 1.0);
    return res;
}
