struct Frame_std140_0
{
    @align(16) viewport_0 : vec2<f32>,
    @align(8) first_0 : u32,
    @align(4) lens_base_0 : u32,
    @align(16) pages_0 : array<vec4<u32>, i32(4)>,
};

@binding(2) @group(0) var<uniform> frame_0 : Frame_std140_0;
struct Instance_std430_0
{
    @align(16) quad_0 : vec4<f32>,
    @align(16) box_0 : vec4<f32>,
    @align(16) radii_0 : vec4<f32>,
    @align(16) clip_0 : vec4<f32>,
    @align(16) c0_0 : vec4<f32>,
    @align(16) c1_0 : vec4<f32>,
    @align(16) p0_0 : vec4<f32>,
    @align(16) p1_0 : vec4<f32>,
    @align(16) p2_0 : vec4<f32>,
    @align(16) meta_0 : vec4<u32>,
};

@binding(0) @group(0) var<storage, read> instances_0 : array<Instance_std430_0>;

@binding(0) @group(1) var page_0_0 : texture_2d<f32>;

@binding(1) @group(0) var linear_sampler_0 : sampler;

@binding(1) @group(1) var page_1_0 : texture_2d<f32>;

@binding(2) @group(1) var page_2_0 : texture_2d<f32>;

@binding(3) @group(1) var page_3_0 : texture_2d<f32>;

@binding(4) @group(1) var page_4_0 : texture_2d<f32>;

@binding(5) @group(1) var page_5_0 : texture_2d<f32>;

@binding(6) @group(1) var page_6_0 : texture_2d<f32>;

@binding(7) @group(1) var page_7_0 : texture_2d<f32>;

@binding(8) @group(1) var page_8_0 : texture_2d<f32>;

@binding(9) @group(1) var page_9_0 : texture_2d<f32>;

@binding(10) @group(1) var page_10_0 : texture_2d<f32>;

@binding(11) @group(1) var page_11_0 : texture_2d<f32>;

@binding(12) @group(1) var page_12_0 : texture_2d<f32>;

@binding(13) @group(1) var page_13_0 : texture_2d<f32>;

@binding(14) @group(1) var page_14_0 : texture_2d<f32>;

@binding(15) @group(1) var page_15_0 : texture_2d<f32>;

struct Out_0
{
    @builtin(position) position_0 : vec4<f32>,
    @interpolate(flat) @location(0) index_0 : u32,
    @location(1) turned_0 : vec2<f32>,
};

@vertex
fn vertex_main(@builtin(vertex_index) vertex_0 : u32, @builtin(instance_index) instance_0 : u32) -> Out_0
{
    var index_1 : u32 = frame_0.first_0 + instance_0;
    var q_0 : vec4<f32> = instances_0[index_1].quad_0;
    var corner_0 : u32;
    if(vertex_0 == u32(3))
    {
        corner_0 = u32(2);
    }
    else
    {
        if(vertex_0 == u32(4))
        {
            corner_0 = u32(1);
        }
        else
        {
            if(vertex_0 == u32(5))
            {
                corner_0 = u32(3);
            }
            else
            {
                corner_0 = vertex_0;
            }
        }
    }
    var _S1 : f32;
    if(((corner_0 & (u32(1)))) != u32(0))
    {
        _S1 = q_0.z;
    }
    else
    {
        _S1 = q_0.x;
    }
    var _S2 : f32;
    if(((corner_0 & (u32(2)))) != u32(0))
    {
        _S2 = q_0.w;
    }
    else
    {
        _S2 = q_0.y;
    }
    var p_0 : vec2<f32> = vec2<f32>(_S1, _S2);
    var _S3 : vec2<f32> = p_0 / frame_0.viewport_0 * vec2<f32>(2.0f) - vec2<f32>(1.0f);
    var ndc_0 : vec2<f32> = _S3;
    ndc_0[i32(1)] = - _S3.y;
    var o_0 : Out_0;
    o_0.position_0 = vec4<f32>(ndc_0, 0.0f, 1.0f);
    o_0.index_0 = index_1;
    var t_0 : vec4<f32> = instances_0[index_1].p2_0;
    var _S4 : vec2<f32> = instances_0[index_1].p2_0.zw;
    var d_0 : vec2<f32> = p_0 - _S4;
    var _S5 : vec2<f32>;
    if((((instances_0[index_1].meta_0.w) & (u32(4)))) != u32(0))
    {
        var _S6 : f32 = t_0.x;
        var _S7 : f32 = d_0.x;
        var _S8 : f32 = t_0.y;
        var _S9 : f32 = d_0.y;
        _S5 = _S4 + vec2<f32>(_S6 * _S7 + _S8 * _S9, _S6 * _S9 - _S8 * _S7);
    }
    else
    {
        _S5 = p_0;
    }
    o_0.turned_0 = _S5;
    return o_0;
}

fn rounded_box_0( p_1 : vec2<f32>,  half_size_0 : vec2<f32>,  radii_1 : vec4<f32>) -> f32
{
    var r_0 : f32;
    if(((p_1.x) < 0.0f))
    {
        if(((p_1.y) < 0.0f))
        {
            r_0 = radii_1.x;
        }
        else
        {
            r_0 = radii_1.w;
        }
    }
    else
    {
        if(((p_1.y) < 0.0f))
        {
            r_0 = radii_1.y;
        }
        else
        {
            r_0 = radii_1.z;
        }
    }
    var _S10 : f32 = min(r_0, min(half_size_0.x, half_size_0.y));
    var q_1 : vec2<f32> = abs(p_1) - half_size_0 + vec2<f32>(_S10);
    return length(max(q_1, vec2<f32>(0.0f))) + min(max(q_1.x, q_1.y), 0.0f) - _S10;
}

fn span_over_0( s_0 : f32,  lo_0 : f32,  hi_0 : f32) -> f32
{
    return max(0.0f, min(s_0 + 0.5f, hi_0) - max(s_0 - 0.5f, lo_0));
}

fn band_cover_0( s_1 : f32,  thick_0 : f32,  wide_0 : f32) -> f32
{
    var _S11 : f32 = min(s_1, thick_0 * 0.5f);
    var over_0 : f32 = span_over_0(_S11, 0.0f, thick_0);
    var over_1 : f32;
    if(((2.0f * wide_0) < thick_0))
    {
        over_1 = over_0 - span_over_0(_S11, wide_0, thick_0 - wide_0);
    }
    else
    {
        over_1 = over_0;
    }
    return over_1;
}

fn sample_page_0( k_0 : u32,  uv_0 : vec2<f32>) -> vec4<f32>
{
    switch(k_0)
    {
    case u32(0):
        {
            return (textureSampleLevel((page_0_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(1):
        {
            return (textureSampleLevel((page_1_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(2):
        {
            return (textureSampleLevel((page_2_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(3):
        {
            return (textureSampleLevel((page_3_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(4):
        {
            return (textureSampleLevel((page_4_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(5):
        {
            return (textureSampleLevel((page_5_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(6):
        {
            return (textureSampleLevel((page_6_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(7):
        {
            return (textureSampleLevel((page_7_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(8):
        {
            return (textureSampleLevel((page_8_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(9):
        {
            return (textureSampleLevel((page_9_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(10):
        {
            return (textureSampleLevel((page_10_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(11):
        {
            return (textureSampleLevel((page_11_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(12):
        {
            return (textureSampleLevel((page_12_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(13):
        {
            return (textureSampleLevel((page_13_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(14):
        {
            return (textureSampleLevel((page_14_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    case u32(15):
        {
            return (textureSampleLevel((page_15_0), (linear_sampler_0), (uv_0), (0.0f)));
        }
    default :
        {
            return vec4<f32>(0.0f);
        }
    }
}

fn sample_texture_0( t_1 : u32,  uv_1 : vec2<f32>) -> vec4<f32>
{
    var k_1 : u32 = u32(0);
    loop
    {
        if((k_1 < u32(16)))
        {
        }
        else
        {
            break;
        }
        if((frame_0.pages_0[k_1 / u32(4)][k_1 % u32(4)]) == t_1)
        {
            return sample_page_0(k_1, uv_1);
        }
        k_1 = k_1 + u32(1);
    }
    return vec4<f32>(0.0f);
}

fn erf_of_0( x_0 : f32) -> f32
{
    var t_2 : f32 = 1.0f / (1.0f + 0.32759109139442444f * abs(x_0));
    var y_0 : f32 = 1.0f - ((((1.0614054203033447f * t_2 - 1.453152060508728f) * t_2 + 1.421413779258728f) * t_2 - 0.2844967246055603f) * t_2 + 0.25482958555221558f) * t_2 * exp(- x_0 * x_0);
    var _S12 : f32;
    if((x_0 < 0.0f))
    {
        _S12 = - y_0;
    }
    else
    {
        _S12 = y_0;
    }
    return _S12;
}

struct pixelOutput_0
{
    @location(0) output_0 : vec4<f32>,
};

struct pixelInput_0
{
    @interpolate(flat) @location(0) index_2 : u32,
    @location(1) turned_1 : vec2<f32>,
};

fn lens_outline_0( _S13 : u32,  _S14 : vec2<f32>) -> f32
{
    var _S15 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S13].box_0.zw;
    var d_1 : f32 = rounded_box_0(_S14 - (instances_0[_S13].box_0.xy + _S15), _S15, instances_0[_S13].radii_0);
    var t_3 : f32 = (_S14.y - instances_0[_S13].c0_0.x) / instances_0[_S13].c0_0.z;
    var _S16 : f32 = instances_0[_S13].c0_0.y;
    var _S17 : bool;
    if((_S16 > 0.0f))
    {
        _S17 = ((abs(t_3)) < 1.0f);
    }
    else
    {
        _S17 = false;
    }
    var d_2 : f32;
    if(_S17)
    {
        var b_0 : f32 = 1.0f - t_3 * t_3;
        d_2 = d_1 + _S16 * b_0 * b_0;
    }
    else
    {
        d_2 = d_1;
    }
    return d_2;
}

fn lens_composite_0( _S18 : u32,  _S19 : vec2<f32>) -> vec4<f32>
{
    var region_0 : vec4<f32> = instances_0[_S18].p1_0;
    var reach_0 : f32 = instances_0[_S18].p0_0.x;
    var band_0 : f32 = instances_0[_S18].p0_0.y;
    var opacity_0 : f32 = instances_0[_S18].p0_0.z;
    var dither_0 : f32 = instances_0[_S18].p0_0.w;
    var vivid_0 : f32 = instances_0[_S18].p2_0.x;
    var scatter_0 : f32 = instances_0[_S18].p2_0.y;
    var t_4 : u32 = instances_0[_S18].meta_0.y + frame_0.lens_base_0;
    var _S20 : vec2<f32> = vec2<f32>(0.0f);
    var rim_active_0 : bool;
    if((band_0 > 0.0f))
    {
        if(reach_0 != 0.0f)
        {
            rim_active_0 = true;
        }
        else
        {
            rim_active_0 = scatter_0 != 0.0f;
        }
    }
    else
    {
        rim_active_0 = false;
    }
    var d_3 : f32;
    var n_0 : f32;
    var g_0 : vec2<f32>;
    if(((instances_0[_S18].c0_0.y) > 0.0f))
    {
        var _S21 : f32 = lens_outline_0(_S18, _S19);
        const _S22 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
        const _S23 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
        var g_1 : vec2<f32> = vec2<f32>(lens_outline_0(_S18, _S19 + _S22) - lens_outline_0(_S18, _S19 - _S22), lens_outline_0(_S18, _S19 + _S23) - lens_outline_0(_S18, _S19 - _S23));
        var n_1 : f32 = length(g_1);
        if((n_1 > 0.0f))
        {
            d_3 = _S21 / n_1;
        }
        else
        {
            d_3 = _S21;
        }
        n_0 = n_1;
        g_0 = g_1;
    }
    else
    {
        var _S24 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S18].box_0.zw;
        var centre_0 : vec2<f32> = instances_0[_S18].box_0.xy + _S24;
        var _S25 : vec4<f32> = instances_0[_S18].radii_0;
        var d_4 : f32 = rounded_box_0(_S19 - centre_0, _S24, instances_0[_S18].radii_0);
        var _S26 : bool;
        if(rim_active_0)
        {
            _S26 = ((- d_4) < band_0);
        }
        else
        {
            _S26 = false;
        }
        if(_S26)
        {
            const _S27 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S28 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_2 : vec2<f32> = vec2<f32>(rounded_box_0(_S19 + _S27 - centre_0, _S24, _S25) - rounded_box_0(_S19 - _S27 - centre_0, _S24, _S25), rounded_box_0(_S19 + _S28 - centre_0, _S24, _S25) - rounded_box_0(_S19 - _S28 - centre_0, _S24, _S25));
            d_3 = length(g_2);
            g_0 = g_2;
        }
        else
        {
            d_3 = 0.0f;
            g_0 = _S20;
        }
        var _S29 : f32 = d_3;
        d_3 = d_4;
        n_0 = _S29;
    }
    if(rim_active_0)
    {
        rim_active_0 = ((- d_3) < band_0);
    }
    else
    {
        rim_active_0 = false;
    }
    var q_2 : vec2<f32>;
    var smear_0 : vec2<f32>;
    if(rim_active_0)
    {
        var k_2 : f32 = clamp(1.0f - - d_3 / band_0, 0.0f, 1.0f);
        if((n_0 > 0.0f))
        {
            rim_active_0 = (k_2 > 0.0f);
        }
        else
        {
            rim_active_0 = false;
        }
        if(rim_active_0)
        {
            var _S30 : vec2<f32> = vec2<f32>(k_2);
            var _S31 : vec2<f32> = (vec2<f32>(0) - g_0) / vec2<f32>(n_0) * vec2<f32>(scatter_0) * _S30;
            q_2 = _S19 + g_0 / vec2<f32>(n_0) * vec2<f32>(reach_0) * _S30 * _S30;
            smear_0 = _S31;
        }
        else
        {
            q_2 = _S19;
            smear_0 = _S20;
        }
    }
    else
    {
        q_2 = _S19;
        smear_0 = _S20;
    }
    var _S32 : vec2<f32> = region_0.xy;
    var _S33 : vec2<f32> = region_0.zw;
    var _S34 : vec3<f32> = sample_texture_0(t_4, (q_2 - _S32) / _S33).xyz;
    var c_0 : vec3<f32>;
    if(((dot(smear_0, smear_0)) > 0.0f))
    {
        var s_2 : i32 = i32(1);
        c_0 = _S34;
        loop
        {
            if((s_2 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_1 : vec3<f32> = c_0 + sample_texture_0(t_4, (q_2 + smear_0 * vec2<f32>((f32(s_2) / 7.0f)) - _S32) / _S33).xyz;
            s_2 = s_2 + i32(1);
            c_0 = c_1;
        }
        c_0 = c_0 / vec3<f32>(8.0f);
    }
    else
    {
        c_0 = _S34;
    }
    var _S35 : vec3<f32> = vec3<f32>(dot(c_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
    var coverage_0 : f32 = clamp(0.5f - d_3, 0.0f, 1.0f) * opacity_0;
    return vec4<f32>((mix(clamp(_S35 + (c_0 - _S35) * vec3<f32>((1.0f + vivid_0)), vec3<f32>(0.0f), vec3<f32>(1.0f)), instances_0[_S18].c1_0.xyz, vec3<f32>(instances_0[_S18].c1_0.w)) + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(_S19), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_0 / 255.0f))) * vec3<f32>(coverage_0), coverage_0);
}

@fragment
fn fragment_main( _S36 : pixelInput_0, @builtin(position) position_1 : vec4<f32>) -> pixelOutput_0
{
    var _S37 : u32 = _S36.index_2;
    var _S38 : vec2<f32> = position_1.xy;
    var _S39 : vec4<u32> = instances_0[_S37].meta_0;
    var _S40 : u32 = instances_0[_S37].meta_0.w;
    var p_2 : vec2<f32>;
    if(((_S40 & (u32(4)))) != u32(0))
    {
        p_2 = _S36.turned_1;
    }
    else
    {
        p_2 = _S38;
    }
    var kind_0 : u32 = _S39.x;
    var _S41 : vec2<f32> = instances_0[_S37].box_0.xy;
    var _S42 : vec2<f32> = instances_0[_S37].box_0.zw;
    var _S43 : vec2<f32> = vec2<f32>(0.5f) * _S42;
    var centre_1 : vec2<f32> = _S41 + _S43;
    var _S44 : f32 = instances_0[_S37].box_0.z;
    var _S45 : f32 = min(_S44, instances_0[_S37].box_0.w);
    var _S46 : vec4<f32> = instances_0[_S37].c0_0;
    var _S47 : bool;
    if(kind_0 == u32(1))
    {
        _S47 = true;
    }
    else
    {
        _S47 = kind_0 == u32(2);
    }
    if(_S47)
    {
        _S47 = true;
    }
    else
    {
        _S47 = kind_0 == u32(6);
    }
    var cover_0 : f32;
    var colour_0 : vec4<f32>;
    if(_S47)
    {
        var _S48 : vec2<f32> = p_2 - centre_1;
        var _S49 : f32 = band_cover_0(- rounded_box_0(_S48, _S43, instances_0[_S37].radii_0), _S45, 1.0e+09f);
        if(kind_0 == u32(2))
        {
            colour_0 = mix(_S46, instances_0[_S37].c1_0, vec4<f32>(clamp(dot(_S48, instances_0[_S37].p0_0.xy) + 0.5f, 0.0f, 1.0f)));
        }
        else
        {
            if(kind_0 == u32(6))
            {
                colour_0 = _S46 * sample_texture_0(_S39.y, mix(instances_0[_S37].p1_0.xy, instances_0[_S37].p1_0.zw, (p_2 - _S41) / _S42));
            }
            else
            {
                colour_0 = _S46;
            }
        }
        cover_0 = _S49;
    }
    else
    {
        if(kind_0 == u32(3))
        {
            cover_0 = band_cover_0(- rounded_box_0(p_2 - centre_1, _S43, instances_0[_S37].radii_0), _S45, instances_0[_S37].p0_0.x);
        }
        else
        {
            if(kind_0 == u32(4))
            {
                var radius_0 : f32 = _S45 * 0.5f;
                var d_5 : vec2<f32> = p_2 - centre_1;
                var _S50 : vec4<f32> = instances_0[_S37].p0_0;
                var cover_1 : f32 = band_cover_0(radius_0 - length(d_5), 2.0f * radius_0, instances_0[_S37].p0_0.x);
                var _S51 : f32 = instances_0[_S37].p0_0.z;
                if((_S51 < 1.0f))
                {
                    if(((fract(atan2(d_5.x, - d_5.y) / 6.2831854820251465f - _S50.y + 1.0f)) <= _S51))
                    {
                        cover_0 = cover_1;
                    }
                    else
                    {
                        cover_0 = 0.0f;
                    }
                }
                else
                {
                    cover_0 = cover_1;
                }
            }
            else
            {
                if(kind_0 == u32(5))
                {
                    cover_0 = 0.5f - 0.5f * erf_of_0(rounded_box_0(p_2 - centre_1, _S43, vec4<f32>(instances_0[_S37].p0_0.y)) / (instances_0[_S37].p0_0.x * 0.5f * 1.4142135381698608f));
                }
                else
                {
                    if(kind_0 == u32(7))
                    {
                        var _S52 : bool = (_S44 > 0.0f);
                        var origin_0 : vec2<f32>;
                        if(_S52)
                        {
                            origin_0 = _S41;
                        }
                        else
                        {
                            origin_0 = instances_0[_S37].quad_0.xy;
                        }
                        var extent_0 : vec2<f32>;
                        if(_S52)
                        {
                            extent_0 = _S42;
                        }
                        else
                        {
                            extent_0 = instances_0[_S37].quad_0.zw - instances_0[_S37].quad_0.xy;
                        }
                        var _S53 : vec2<f32> = instances_0[_S37].p1_0.xy;
                        var _S54 : vec2<f32> = instances_0[_S37].p1_0.zw;
                        var at_0 : vec2<f32> = mix(_S53, _S54, (p_2 - origin_0) / extent_0);
                        var _S55 : vec2<f32> = vec2<f32>(0.000244140625f);
                        var lo_1 : vec2<f32> = _S53 + _S55;
                        var hi_1 : vec2<f32> = _S54 - _S55;
                        var centre_uv_0 : vec2<f32> = clamp(at_0, lo_1, hi_1);
                        var _S56 : u32 = _S39.y;
                        var cover_2 : f32 = sample_texture_0(_S56, centre_uv_0).x;
                        if(((_S40 & (u32(1)))) != u32(0))
                        {
                            var _S57 : pixelOutput_0 = pixelOutput_0( vec4<f32>(cover_2, sample_texture_0(_S56, centre_uv_0 + vec2<f32>(0.25f, 0.0f)).x, sample_texture_0(_S56, centre_uv_0 + vec2<f32>(0.0f, 0.25f)).x, sample_texture_0(_S56, centre_uv_0 + vec2<f32>(0.25f, 0.25f)).x) * vec4<f32>(_S46.w) );
                            return _S57;
                        }
                        var step_0 : vec2<f32> = (_S54 - _S53) / extent_0;
                        if(((instances_0[_S37].p0_0.x) > 0.0f))
                        {
                            var d_6 : vec2<f32> = vec2<f32>(0.25f) * step_0;
                            var _S58 : f32 = d_6.x;
                            var _S59 : f32 = d_6.y;
                            cover_0 = 0.25f * (sample_texture_0(_S56, clamp(at_0 - d_6, lo_1, hi_1)).x + sample_texture_0(_S56, clamp(at_0 + vec2<f32>(_S58, - _S59), lo_1, hi_1)).x + sample_texture_0(_S56, clamp(at_0 + vec2<f32>(- _S58, _S59), lo_1, hi_1)).x + sample_texture_0(_S56, clamp(at_0 + d_6, lo_1, hi_1)).x);
                        }
                        else
                        {
                            cover_0 = cover_2;
                        }
                    }
                    else
                    {
                        if(kind_0 == u32(8))
                        {
                            var _S60 : pixelOutput_0 = pixelOutput_0( lens_composite_0(_S36.index_2, p_2) );
                            return _S60;
                        }
                        cover_0 = 1.0f;
                    }
                }
            }
        }
        colour_0 = _S46;
    }
    var a_0 : f32 = colour_0.w * clamp(cover_0, 0.0f, 1.0f);
    var _S61 : pixelOutput_0 = pixelOutput_0( vec4<f32>(colour_0.xyz * vec3<f32>(a_0), a_0) );
    return _S61;
}
