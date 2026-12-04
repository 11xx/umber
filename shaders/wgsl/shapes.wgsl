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

struct GpuMaterial_std430_0
{
    @align(16) base_colour_0 : vec4<f32>,
    @align(16) emission_0 : vec4<f32>,
    @align(16) absorption_glow_0 : vec4<f32>,
    @align(16) tint_0 : vec4<f32>,
    @align(16) rim_light_colour_0 : vec4<f32>,
    @align(16) rim_light_colour2_0 : vec4<f32>,
    @align(16) fallback_tail_0 : vec4<f32>,
    @align(16) surface_0 : vec4<f32>,
    @align(16) optics_0 : vec4<f32>,
    @align(16) grade_0 : vec4<f32>,
    @align(16) depth_rim_0 : vec4<f32>,
    @align(16) meta_1 : vec4<u32>,
};

@binding(0) @group(2) var<storage, read> materials_0 : array<GpuMaterial_std430_0>;

struct GpuStudioLight_std140_0
{
    @align(16) dir_hx_0 : vec4<f32>,
    @align(16) right_hy_0 : vec4<f32>,
    @align(16) radiance_0 : vec4<f32>,
};

struct _Array_std140_GpuStudioLight4_0
{
    @align(16) data_0 : array<GpuStudioLight_std140_0, i32(4)>,
};

struct GpuStudio_std140_0
{
    @align(16) lights_0 : _Array_std140_GpuStudioLight4_0,
    @align(16) ambient_zenith_0 : vec4<f32>,
    @align(16) ambient_horizon_0 : vec4<f32>,
    @align(16) ambient_nadir_0 : vec4<f32>,
    @align(16) meta_2 : vec4<u32>,
};

@binding(1) @group(2) var<uniform> studio_0 : GpuStudio_std140_0;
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

fn border_colour_0( c0_1 : vec4<f32>,  c1_1 : vec4<f32>,  p0_1 : vec4<f32>,  tail_0 : f32,  rel_0 : vec2<f32>) -> vec4<f32>
{
    var t_1 : f32 = clamp(dot(rel_0, p0_1.yz) + 0.5f, 0.0f, 1.0f);
    var c_0 : vec4<f32>;
    if(((p0_1.w) < 1.5f))
    {
        c_0 = mix(c0_1, c1_1, vec4<f32>(t_1));
    }
    else
    {
        c_0 = mix(mix(c0_1, c1_1, vec4<f32>(clamp(t_1 / 0.37999999523162842f, 0.0f, 1.0f))), mix(c1_1, c0_1, vec4<f32>(tail_0)), vec4<f32>(clamp((t_1 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    }
    return c_0;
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

fn shape_pos_0( _S12 : u32,  _S13 : Out_0) -> vec2<f32>
{
    var _S14 : vec2<f32>;
    if((((instances_0[_S12].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S14 = _S13.turned_0;
    }
    else
    {
        _S14 = _S13.position_0.xy;
    }
    return _S14;
}

@fragment
fn flat_main( _S15 : pixelInput_0, @builtin(position) position_1 : vec4<f32>) -> pixelOutput_0
{
    var _S16 : Out_0 = Out_0( position_1, _S15.index_2, _S15.turned_1 );
    var _S17 : u32 = _S15.index_2;
    var kind_0 : u32 = instances_0[_S17].meta_0.x;
    var _S18 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S17].box_0.zw;
    var _S19 : f32 = min(instances_0[_S17].box_0.z, instances_0[_S17].box_0.w);
    var _S20 : vec4<f32> = instances_0[_S17].c0_0;
    var _S21 : vec2<f32> = shape_pos_0(_S15.index_2, _S16) - (instances_0[_S17].box_0.xy + _S18);
    var s_2 : f32 = - rounded_box_0(_S21, _S18, instances_0[_S17].radii_0);
    var colour_0 : vec4<f32>;
    var cover_0 : f32;
    if(kind_0 == u32(3))
    {
        var _S22 : vec4<f32> = instances_0[_S17].p0_0;
        var _S23 : f32 = band_cover_0(s_2, _S19, instances_0[_S17].p0_0.x);
        if(((instances_0[_S17].p0_0.w) > 0.0f))
        {
            colour_0 = border_colour_0(_S20, instances_0[_S17].c1_0, _S22, instances_0[_S17].p1_0.x, _S21);
        }
        else
        {
            colour_0 = _S20;
        }
        cover_0 = _S23;
    }
    else
    {
        var _S24 : f32 = span_over_0(min(s_2, _S19 * 0.5f), 0.0f, _S19);
        if(kind_0 == u32(2))
        {
            colour_0 = mix(_S20, instances_0[_S17].c1_0, vec4<f32>(clamp(dot(_S21, instances_0[_S17].p0_0.xy) + 0.5f, 0.0f, 1.0f)));
        }
        else
        {
            colour_0 = _S20;
        }
        cover_0 = _S24;
    }
    var a_0 : f32 = colour_0.w * clamp(cover_0, 0.0f, 1.0f);
    var _S25 : pixelOutput_0 = pixelOutput_0( vec4<f32>(colour_0.xyz * vec3<f32>(a_0), a_0) );
    return _S25;
}

fn erf_of_0( x_0 : f32) -> f32
{
    var t_2 : f32 = 1.0f / (1.0f + 0.32759109139442444f * abs(x_0));
    var y_0 : f32 = 1.0f - ((((1.0614054203033447f * t_2 - 1.453152060508728f) * t_2 + 1.421413779258728f) * t_2 - 0.2844967246055603f) * t_2 + 0.25482958555221558f) * t_2 * exp(- x_0 * x_0);
    var _S26 : f32;
    if((x_0 < 0.0f))
    {
        _S26 = - y_0;
    }
    else
    {
        _S26 = y_0;
    }
    return _S26;
}

struct pixelOutput_1
{
    @location(0) output_1 : vec4<f32>,
};

struct pixelInput_1
{
    @interpolate(flat) @location(0) index_3 : u32,
    @location(1) turned_2 : vec2<f32>,
};

@fragment
fn solid_main( _S27 : pixelInput_1, @builtin(position) position_2 : vec4<f32>) -> pixelOutput_1
{
    var _S28 : Out_0 = Out_0( position_2, _S27.index_3, _S27.turned_2 );
    var _S29 : u32 = _S27.index_3;
    var _S30 : vec2<f32> = shape_pos_0(_S27.index_3, _S28);
    var _S31 : vec4<f32> = instances_0[_S29].box_0;
    var _S32 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S29].box_0.zw;
    var centre_0 : vec2<f32> = instances_0[_S29].box_0.xy + _S32;
    var cover_1 : f32;
    if((instances_0[_S29].meta_0.x) == u32(4))
    {
        var radius_0 : f32 = min(_S31.z, _S31.w) * 0.5f;
        var d_1 : vec2<f32> = _S30 - centre_0;
        var _S33 : vec4<f32> = instances_0[_S29].p0_0;
        var cover_2 : f32 = band_cover_0(radius_0 - length(d_1), 2.0f * radius_0, instances_0[_S29].p0_0.x);
        var _S34 : f32 = instances_0[_S29].p0_0.z;
        if((_S34 < 1.0f))
        {
            if(((fract(atan2(d_1.x, - d_1.y) / 6.2831854820251465f - _S33.y + 1.0f)) <= _S34))
            {
                cover_1 = cover_2;
            }
            else
            {
                cover_1 = 0.0f;
            }
        }
        else
        {
            cover_1 = cover_2;
        }
    }
    else
    {
        cover_1 = 0.5f - 0.5f * erf_of_0(rounded_box_0(_S30 - centre_0, _S32, vec4<f32>(instances_0[_S29].p0_0.y)) / (instances_0[_S29].p0_0.x * 0.5f * 1.4142135381698608f));
    }
    var a_1 : f32 = instances_0[_S29].c0_0.w * clamp(cover_1, 0.0f, 1.0f);
    var _S35 : pixelOutput_1 = pixelOutput_1( vec4<f32>(instances_0[_S29].c0_0.xyz * vec3<f32>(a_1), a_1) );
    return _S35;
}

fn find_page_0( t_3 : u32) -> u32
{
    var k_0 : u32 = u32(0);
    loop
    {
        if((k_0 < u32(16)))
        {
        }
        else
        {
            break;
        }
        if((frame_0.pages_0[k_0 / u32(4)][k_0 % u32(4)]) == t_3)
        {
            return k_0;
        }
        k_0 = k_0 + u32(1);
    }
    return u32(16);
}

fn sample_page_0( k_1 : u32,  uv_0 : vec2<f32>) -> vec4<f32>
{
    switch(k_1)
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

fn sample_texture_0( t_4 : u32,  uv_1 : vec2<f32>) -> vec4<f32>
{
    return sample_page_0(find_page_0(t_4), uv_1);
}

fn sample_atlas_0( t_5 : u32,  uv_2 : vec2<f32>) -> vec4<f32>
{
    return (textureSampleLevel((page_0_0), (linear_sampler_0), (uv_2), (0.0f)));
}

struct pixelOutput_2
{
    @location(0) output_2 : vec4<f32>,
};

struct pixelInput_2
{
    @interpolate(flat) @location(0) index_4 : u32,
    @location(1) turned_3 : vec2<f32>,
};

@fragment
fn textured_main( _S36 : pixelInput_2, @builtin(position) position_3 : vec4<f32>) -> pixelOutput_2
{
    var _S37 : Out_0 = Out_0( position_3, _S36.index_4, _S36.turned_3 );
    var _S38 : u32 = _S36.index_4;
    var _S39 : vec2<f32> = shape_pos_0(_S36.index_4, _S37);
    var _S40 : vec4<f32> = instances_0[_S38].c0_0;
    var _S41 : vec4<u32> = instances_0[_S38].meta_0;
    var cover_3 : f32;
    var colour_1 : vec4<f32>;
    if((instances_0[_S38].meta_0.x) == u32(6))
    {
        var _S42 : vec2<f32> = instances_0[_S38].box_0.xy;
        var _S43 : vec2<f32> = instances_0[_S38].box_0.zw;
        var _S44 : vec2<f32> = vec2<f32>(0.5f) * _S43;
        var _S45 : f32 = band_cover_0(- rounded_box_0(_S39 - (_S42 + _S44), _S44, instances_0[_S38].radii_0), min(instances_0[_S38].box_0.z, instances_0[_S38].box_0.w), 1.0e+09f);
        colour_1 = _S40 * sample_texture_0(_S41.y, mix(instances_0[_S38].p1_0.xy, instances_0[_S38].p1_0.zw, (_S39 - _S42) / _S43));
        cover_3 = _S45;
    }
    else
    {
        var _S46 : vec4<f32> = instances_0[_S38].box_0;
        var _S47 : bool = ((instances_0[_S38].box_0.z) > 0.0f);
        var origin_0 : vec2<f32>;
        if(_S47)
        {
            origin_0 = _S46.xy;
        }
        else
        {
            origin_0 = instances_0[_S38].quad_0.xy;
        }
        var extent_0 : vec2<f32>;
        if(_S47)
        {
            extent_0 = _S46.zw;
        }
        else
        {
            extent_0 = instances_0[_S38].quad_0.zw - instances_0[_S38].quad_0.xy;
        }
        var _S48 : vec2<f32> = instances_0[_S38].p1_0.xy;
        var _S49 : vec2<f32> = instances_0[_S38].p1_0.zw;
        var at_0 : vec2<f32> = mix(_S48, _S49, (_S39 - origin_0) / extent_0);
        var _S50 : vec2<f32> = vec2<f32>(0.000244140625f);
        var lo_1 : vec2<f32> = _S48 + _S50;
        var hi_1 : vec2<f32> = _S49 - _S50;
        var centre_uv_0 : vec2<f32> = clamp(at_0, lo_1, hi_1);
        var _S51 : u32 = _S41.y;
        var cover_4 : f32 = sample_atlas_0(_S51, centre_uv_0).x;
        if((((_S41.w) & (u32(1)))) != u32(0))
        {
            var _S52 : pixelOutput_2 = pixelOutput_2( vec4<f32>(cover_4, sample_atlas_0(_S51, centre_uv_0 + vec2<f32>(0.25f, 0.0f)).x, sample_atlas_0(_S51, centre_uv_0 + vec2<f32>(0.0f, 0.25f)).x, sample_atlas_0(_S51, centre_uv_0 + vec2<f32>(0.25f, 0.25f)).x) * vec4<f32>(_S40.w) );
            return _S52;
        }
        if(((instances_0[_S38].p0_0.x) > 0.0f))
        {
            var d_2 : vec2<f32> = vec2<f32>(0.25f) * (_S49 - _S48) / extent_0;
            var _S53 : f32 = d_2.x;
            var _S54 : f32 = d_2.y;
            cover_3 = 0.25f * (sample_atlas_0(_S51, clamp(at_0 - d_2, lo_1, hi_1)).x + sample_atlas_0(_S51, clamp(at_0 + vec2<f32>(_S53, - _S54), lo_1, hi_1)).x + sample_atlas_0(_S51, clamp(at_0 + vec2<f32>(- _S53, _S54), lo_1, hi_1)).x + sample_atlas_0(_S51, clamp(at_0 + d_2, lo_1, hi_1)).x);
        }
        else
        {
            cover_3 = cover_4;
        }
        colour_1 = _S40;
    }
    var a_2 : f32 = colour_1.w * clamp(cover_3, 0.0f, 1.0f);
    var _S55 : pixelOutput_2 = pixelOutput_2( vec4<f32>(colour_1.xyz * vec3<f32>(a_2), a_2) );
    return _S55;
}

struct pixelOutput_3
{
    @location(0) output_3 : vec4<f32>,
};

struct pixelInput_3
{
    @interpolate(flat) @location(0) index_5 : u32,
    @location(1) turned_4 : vec2<f32>,
};

fn lens_outline_0( _S56 : u32,  _S57 : vec2<f32>) -> f32
{
    var _S58 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S56].box_0.zw;
    var d_3 : f32 = rounded_box_0(_S57 - (instances_0[_S56].box_0.xy + _S58), _S58, instances_0[_S56].radii_0);
    var t_6 : f32 = (_S57.y - instances_0[_S56].c0_0.x) / instances_0[_S56].c0_0.z;
    var _S59 : f32 = instances_0[_S56].c0_0.y;
    var _S60 : bool;
    if((_S59 > 0.0f))
    {
        _S60 = ((abs(t_6)) < 1.0f);
    }
    else
    {
        _S60 = false;
    }
    var d_4 : f32;
    if(_S60)
    {
        var b_0 : f32 = 1.0f - t_6 * t_6;
        d_4 = d_3 + _S59 * b_0 * b_0;
    }
    else
    {
        d_4 = d_3;
    }
    return d_4;
}

fn lens_composite_0( _S61 : u32,  _S62 : vec2<f32>) -> vec4<f32>
{
    var region_0 : vec4<f32> = instances_0[_S61].p1_0;
    var reach_0 : f32 = instances_0[_S61].p0_0.x;
    var band_0 : f32 = instances_0[_S61].p0_0.y;
    var opacity_0 : f32 = instances_0[_S61].p0_0.z;
    var dither_0 : f32 = instances_0[_S61].p0_0.w;
    var vivid_0 : f32 = instances_0[_S61].p2_0.x;
    var scatter_0 : f32 = instances_0[_S61].p2_0.y;
    var rim_curve_0 : f32 = instances_0[_S61].p2_0.z;
    var _S63 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S61].box_0.zw;
    var centre_1 : vec2<f32> = instances_0[_S61].box_0.xy + _S63;
    var _S64 : vec2<f32> = vec2<f32>(0.0f);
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
    var d_5 : f32;
    var n_0 : f32;
    var g_0 : vec2<f32>;
    if(((instances_0[_S61].c0_0.y) > 0.0f))
    {
        var _S65 : f32 = lens_outline_0(_S61, _S62);
        const _S66 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
        const _S67 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
        var g_1 : vec2<f32> = vec2<f32>(lens_outline_0(_S61, _S62 + _S66) - lens_outline_0(_S61, _S62 - _S66), lens_outline_0(_S61, _S62 + _S67) - lens_outline_0(_S61, _S62 - _S67));
        var n_1 : f32 = length(g_1);
        if((n_1 > 0.0f))
        {
            d_5 = _S65 / n_1;
        }
        else
        {
            d_5 = _S65;
        }
        n_0 = n_1;
        g_0 = g_1;
    }
    else
    {
        var _S68 : vec4<f32> = instances_0[_S61].radii_0;
        var d_6 : f32 = rounded_box_0(_S62 - centre_1, _S63, instances_0[_S61].radii_0);
        var _S69 : bool;
        if(rim_active_0)
        {
            _S69 = ((- d_6) < band_0);
        }
        else
        {
            _S69 = false;
        }
        if(_S69)
        {
            const _S70 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S71 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_2 : vec2<f32> = vec2<f32>(rounded_box_0(_S62 + _S70 - centre_1, _S63, _S68) - rounded_box_0(_S62 - _S70 - centre_1, _S63, _S68), rounded_box_0(_S62 + _S71 - centre_1, _S63, _S68) - rounded_box_0(_S62 - _S71 - centre_1, _S63, _S68));
            d_5 = length(g_2);
            g_0 = g_2;
        }
        else
        {
            d_5 = 0.0f;
            g_0 = _S64;
        }
        var _S72 : f32 = d_5;
        d_5 = d_6;
        n_0 = _S72;
    }
    if(rim_active_0)
    {
        rim_active_0 = ((- d_5) < band_0);
    }
    else
    {
        rim_active_0 = false;
    }
    var q_2 : vec2<f32>;
    var smear_0 : vec2<f32>;
    if(rim_active_0)
    {
        var k_2 : f32 = clamp(1.0f - - d_5 / band_0, 0.0f, 1.0f);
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
            if((rim_curve_0 > 0.0f))
            {
                var local_0 : vec2<f32> = _S62 - centre_1;
                var _S73 : f32 = local_0.x;
                var r_corner_0 : f32;
                if((_S73 < 0.0f))
                {
                    if(((local_0.y) < 0.0f))
                    {
                        r_corner_0 = instances_0[_S61].radii_0.x;
                    }
                    else
                    {
                        r_corner_0 = instances_0[_S61].radii_0.w;
                    }
                }
                else
                {
                    if(((local_0.y) < 0.0f))
                    {
                        r_corner_0 = instances_0[_S61].radii_0.y;
                    }
                    else
                    {
                        r_corner_0 = instances_0[_S61].radii_0.z;
                    }
                }
                var _S74 : vec2<f32> = max(_S63 - vec2<f32>(min(r_corner_0, min(_S63.x, _S63.y))), _S64);
                var _S75 : f32 = _S74.x;
                var _S76 : f32 = _S74.y;
                var edge_pos_0 : f32;
                if((_S75 >= _S76))
                {
                    if((_S75 > 0.0f))
                    {
                        rim_active_0 = ((abs(_S73)) < _S75);
                    }
                    else
                    {
                        rim_active_0 = false;
                    }
                    if(rim_active_0)
                    {
                        edge_pos_0 = clamp(1.0f - abs(_S73) / max(_S75, 1.0f), 0.0f, 1.0f);
                    }
                    else
                    {
                        edge_pos_0 = 0.0f;
                    }
                }
                else
                {
                    if((_S76 > 0.0f))
                    {
                        rim_active_0 = ((abs(local_0.y)) < _S76);
                    }
                    else
                    {
                        rim_active_0 = false;
                    }
                    if(rim_active_0)
                    {
                        edge_pos_0 = clamp(1.0f - abs(local_0.y) / max(_S76, 1.0f), 0.0f, 1.0f);
                    }
                    else
                    {
                        edge_pos_0 = 0.0f;
                    }
                }
                var taper_0 : f32 = 1.0f - 0.44999998807907104f * rim_curve_0 * (edge_pos_0 * edge_pos_0 * (3.0f - 2.0f * edge_pos_0));
                var _S77 : f32 = k_2 * k_2;
                var _S78 : vec2<f32> = (vec2<f32>(0) - g_0) / vec2<f32>(n_0) * vec2<f32>(scatter_0) * vec2<f32>((mix(k_2, _S77, 0.5f * rim_curve_0) * taper_0));
                q_2 = _S62 + g_0 / vec2<f32>(n_0) * vec2<f32>(reach_0) * vec2<f32>((mix(_S77, _S77 * k_2, rim_curve_0) * taper_0));
                smear_0 = _S78;
            }
            else
            {
                var _S79 : vec2<f32> = vec2<f32>(k_2);
                var _S80 : vec2<f32> = (vec2<f32>(0) - g_0) / vec2<f32>(n_0) * vec2<f32>(scatter_0) * _S79;
                q_2 = _S62 + g_0 / vec2<f32>(n_0) * vec2<f32>(reach_0) * _S79 * _S79;
                smear_0 = _S80;
            }
        }
        else
        {
            q_2 = _S62;
            smear_0 = _S64;
        }
    }
    else
    {
        q_2 = _S62;
        smear_0 = _S64;
    }
    var slot_0 : u32 = find_page_0(instances_0[_S61].meta_0.y + frame_0.lens_base_0);
    var _S81 : vec2<f32> = region_0.xy;
    var _S82 : vec2<f32> = region_0.zw;
    var _S83 : vec3<f32> = sample_page_0(slot_0, (q_2 - _S81) / _S82).xyz;
    var c_1 : vec3<f32>;
    if(((dot(smear_0, smear_0)) > 0.0f))
    {
        var s_3 : i32 = i32(1);
        c_1 = _S83;
        loop
        {
            if((s_3 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_2 : vec3<f32> = c_1 + sample_page_0(slot_0, (q_2 + smear_0 * vec2<f32>((f32(s_3) / 7.0f)) - _S81) / _S82).xyz;
            s_3 = s_3 + i32(1);
            c_1 = c_2;
        }
        c_1 = c_1 / vec3<f32>(8.0f);
    }
    else
    {
        c_1 = _S83;
    }
    var _S84 : vec3<f32> = vec3<f32>(dot(c_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
    var coverage_0 : f32 = clamp(0.5f - d_5, 0.0f, 1.0f) * opacity_0;
    return vec4<f32>((mix(clamp(_S84 + (c_1 - _S84) * vec3<f32>((1.0f + vivid_0)), vec3<f32>(0.0f), vec3<f32>(1.0f)), instances_0[_S61].c1_0.xyz, vec3<f32>(instances_0[_S61].c1_0.w)) + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(_S62), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_0 / 255.0f))) * vec3<f32>(coverage_0), coverage_0);
}

@fragment
fn lens_main( _S85 : pixelInput_3, @builtin(position) position_4 : vec4<f32>) -> pixelOutput_3
{
    var _S86 : pixelOutput_3 = pixelOutput_3( lens_composite_0(_S85.index_5, position_4.xy) );
    return _S86;
}

fn rounded_box_grad_0( local_1 : vec2<f32>,  half_size_1 : vec2<f32>,  radii_2 : vec4<f32>,  out_d_0 : ptr<function, f32>,  out_g_0 : ptr<function, vec2<f32>>)
{
    var _S87 : f32 = max(min(half_size_1.x, half_size_1.y), 0.0f);
    var _S88 : bool = ((local_1.x) < 0.0f);
    var r_1 : f32;
    if(_S88)
    {
        if(((local_1.y) < 0.0f))
        {
            r_1 = radii_2.x;
        }
        else
        {
            r_1 = radii_2.w;
        }
    }
    else
    {
        if(((local_1.y) < 0.0f))
        {
            r_1 = radii_2.y;
        }
        else
        {
            r_1 = radii_2.z;
        }
    }
    var r_2 : f32 = clamp(r_1, 0.0f, _S87);
    if(_S88)
    {
        r_1 = -1.0f;
    }
    else
    {
        r_1 = 1.0f;
    }
    var _S89 : f32;
    if(((local_1.y) < 0.0f))
    {
        _S89 = -1.0f;
    }
    else
    {
        _S89 = 1.0f;
    }
    var s_4 : vec2<f32> = vec2<f32>(r_1, _S89);
    var q_3 : vec2<f32> = abs(local_1) - half_size_1 + vec2<f32>(r_2);
    var _S90 : f32 = q_3.x;
    var _S91 : bool;
    if((_S90 > 0.0f))
    {
        _S91 = ((q_3.y) > 0.0f);
    }
    else
    {
        _S91 = false;
    }
    if(_S91)
    {
        var len_0 : f32 = length(q_3);
        (*out_d_0) = len_0 - r_2;
        var _S92 : vec2<f32>;
        if((len_0 > 1.00000001168609742e-07f))
        {
            _S92 = s_4 * (q_3 / vec2<f32>(len_0));
        }
        else
        {
            _S92 = s_4 * vec2<f32>(0.70710676908493042f);
        }
        (*out_g_0) = _S92;
    }
    else
    {
        var _S93 : f32 = q_3.y;
        if((_S90 > _S93))
        {
            (*out_d_0) = _S90 - r_2;
            (*out_g_0) = vec2<f32>(r_1, 0.0f);
        }
        else
        {
            if((_S93 > _S90))
            {
                (*out_d_0) = _S93 - r_2;
                (*out_g_0) = vec2<f32>(0.0f, _S89);
            }
            else
            {
                (*out_d_0) = _S90 - r_2;
                (*out_g_0) = s_4 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn dd_fold_safe_0( y_1 : f32,  fold_info_0 : vec4<f32>) -> bool
{
    var _S94 : f32 = fold_info_0.z;
    var _S95 : bool;
    if(((max(max(abs(y_1), abs(fold_info_0.x)), max(fold_info_0.y, _S94))) < 9.99999961690316245e+35f))
    {
        _S95 = (_S94 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S95 = false;
    }
    return _S95;
}

fn dd_from_0( a_3 : f32) -> vec2<f32>
{
    return vec2<f32>(a_3, 0.0f);
}

fn dd_two_sum_0( a_4 : f32,  b_1 : f32) -> vec2<f32>
{
    var s_5 : f32 = a_4 + b_1;
    var bb_0 : f32 = s_5 - a_4;
    return vec2<f32>(s_5, a_4 - (s_5 - bb_0) + (b_1 - bb_0));
}

fn dd_quick_two_sum_0( a_5 : f32,  b_2 : f32) -> vec2<f32>
{
    var s_6 : f32 = a_5 + b_2;
    return vec2<f32>(s_6, b_2 - (s_6 - a_5));
}

fn dd_add_0( a_6 : vec2<f32>,  b_3 : vec2<f32>) -> vec2<f32>
{
    var s_7 : vec2<f32> = dd_two_sum_0(a_6.x, b_3.x);
    var t_7 : vec2<f32> = dd_two_sum_0(a_6.y, b_3.y);
    var v_0 : vec2<f32> = dd_quick_two_sum_0(s_7.x, s_7.y + t_7.x);
    return dd_quick_two_sum_0(v_0.x, t_7.y + v_0.y);
}

fn dd_sub_0( a_7 : vec2<f32>,  b_4 : vec2<f32>) -> vec2<f32>
{
    return dd_add_0(a_7, vec2<f32>(- b_4.x, - b_4.y));
}

fn dd_gt_zero_0( a_8 : vec2<f32>) -> bool
{
    var _S96 : f32 = a_8.x;
    var _S97 : bool;
    if((_S96 > 0.0f))
    {
        _S97 = true;
    }
    else
    {
        if(_S96 == 0.0f)
        {
            _S97 = ((a_8.y) > 0.0f);
        }
        else
        {
            _S97 = false;
        }
    }
    return _S97;
}

fn dd_two_prod_0( a_9 : f32,  b_5 : f32) -> vec2<f32>
{
    var p_2 : f32 = a_9 * b_5;
    return vec2<f32>(p_2, fma(a_9, b_5, - p_2));
}

fn dd_mul_0( a_10 : vec2<f32>,  b_6 : vec2<f32>) -> vec2<f32>
{
    var _S98 : f32 = a_10.x;
    var _S99 : f32 = b_6.x;
    var p_3 : vec2<f32> = dd_two_prod_0(_S98, _S99);
    return dd_quick_two_sum_0(p_3.x, p_3.y + fma(_S98, b_6.y, a_10.y * _S99));
}

fn dd_div_0( a_11 : vec2<f32>,  b_7 : vec2<f32>) -> vec2<f32>
{
    var _S100 : f32 = b_7.x;
    var q1_0 : f32 = a_11.x / _S100;
    var r_3 : vec2<f32> = dd_sub_0(a_11, dd_mul_0(dd_from_0(q1_0), b_7));
    var q2_0 : f32 = r_3.x / _S100;
    return dd_add_0(dd_quick_two_sum_0(q1_0, q2_0), dd_from_0(dd_sub_0(r_3, dd_mul_0(dd_from_0(q2_0), b_7)).x / _S100));
}

fn dd_fold_eval_0( y_2 : f32,  fold_info_1 : vec4<f32>,  out_w_0 : ptr<function, vec2<f32>>,  out_w1_0 : ptr<function, vec2<f32>>,  out_omt2_0 : ptr<function, vec2<f32>>,  out_abs_t_0 : ptr<function, f32>,  out_sgn_0 : ptr<function, f32>) -> bool
{
    var _S101 : vec2<f32> = vec2<f32>(0.0f);
    (*out_w_0) = _S101;
    (*out_w1_0) = _S101;
    (*out_omt2_0) = _S101;
    (*out_abs_t_0) = 0.0f;
    (*out_sgn_0) = 1.0f;
    var df_0 : vec2<f32> = dd_sub_0(dd_from_0(y_2), dd_from_0(fold_info_1.x));
    var _S102 : f32 = df_0.x;
    var neg_0 : bool;
    if((_S102 < 0.0f))
    {
        neg_0 = true;
    }
    else
    {
        if(_S102 == 0.0f)
        {
            neg_0 = ((df_0.y) < 0.0f);
        }
        else
        {
            neg_0 = false;
        }
    }
    var adf_0 : vec2<f32>;
    if(neg_0)
    {
        adf_0 = vec2<f32>(- _S102, - df_0.y);
    }
    else
    {
        adf_0 = df_0;
    }
    var _S103 : f32 = fold_info_1.z;
    var _S104 : vec2<f32> = dd_from_0(_S103);
    var rem_0 : vec2<f32> = dd_sub_0(_S104, adf_0);
    if(!dd_gt_zero_0(rem_0))
    {
        return false;
    }
    var om_t_0 : vec2<f32> = dd_div_0(rem_0, _S104);
    var _S105 : vec2<f32> = dd_mul_0(om_t_0, dd_sub_0(dd_from_0(2.0f), om_t_0));
    (*out_omt2_0) = _S105;
    var _S106 : vec2<f32> = dd_mul_0(dd_from_0(fold_info_1.y), _S105);
    (*out_w1_0) = _S106;
    (*out_w_0) = dd_mul_0(_S106, (*out_omt2_0));
    (*out_abs_t_0) = clamp(adf_0.x / _S103, 0.0f, 1.0f);
    var _S107 : f32;
    if(neg_0)
    {
        _S107 = -1.0f;
    }
    else
    {
        _S107 = 1.0f;
    }
    (*out_sgn_0) = _S107;
    return true;
}

fn folded_peak_s_dd_0( span_0 : f32,  waist_0 : f32) -> vec2<f32>
{
    const s_max_0 : vec2<f32> = vec2<f32>(0.42264974117279053f, -1.03624167024918279e-08f);
    const g_max_0 : vec2<f32> = vec2<f32>(0.38490018248558044f, -3.02582980893362219e-09f);
    var _S108 : bool;
    if(((max(span_0, waist_0)) < 9.99999961690316245e+35f))
    {
        _S108 = ((min(span_0, waist_0)) >= 1.00000000317107685e-30f);
    }
    else
    {
        _S108 = false;
    }
    var i_0 : i32;
    if(!_S108)
    {
        var target_0 : f32 = 0.25f * span_0 / waist_0;
        if((target_0 > 0.0f))
        {
            _S108 = (target_0 < 0.38490018248558044f);
        }
        else
        {
            _S108 = false;
        }
        if(!_S108)
        {
            return dd_from_0(0.0f);
        }
        var _S109 : f32 = min(1.125f * target_0, 0.42264974117279053f);
        var lo_2 : f32 = 0.5f * target_0;
        var hi_2 : f32 = _S109;
        i_0 = i32(0);
        loop
        {
            if((i_0 < i32(24)))
            {
            }
            else
            {
                break;
            }
            var mid_0 : f32 = 0.5f * (lo_2 + hi_2);
            if(((mid_0 * (1.0f - mid_0) * (2.0f - mid_0)) < target_0))
            {
                lo_2 = mid_0;
            }
            else
            {
                hi_2 = mid_0;
            }
            i_0 = i_0 + i32(1);
        }
        return dd_from_0(0.5f * (lo_2 + hi_2));
    }
    if(!((0.25f * span_0) < (0.38490018248558044f * waist_0)))
    {
        return dd_from_0(0.0f);
    }
    var target_1 : vec2<f32> = dd_div_0(dd_mul_0(dd_from_0(0.25f), dd_from_0(span_0)), dd_from_0(waist_0));
    if(!dd_gt_zero_0(target_1))
    {
        _S108 = true;
    }
    else
    {
        _S108 = !dd_gt_zero_0(dd_sub_0(g_max_0, target_1));
    }
    if(_S108)
    {
        return dd_from_0(0.0f);
    }
    var _S110 : vec2<f32> = vec2<f32>(0.5f);
    var _S111 : vec2<f32> = _S110 * target_1;
    var hi_3 : vec2<f32> = dd_mul_0(dd_from_0(1.125f), target_1);
    var hi_4 : vec2<f32>;
    if(dd_gt_zero_0(dd_sub_0(hi_3, s_max_0)))
    {
        hi_4 = s_max_0;
    }
    else
    {
        hi_4 = hi_3;
    }
    var lo_3 : vec2<f32> = _S111;
    i_0 = i32(0);
    loop
    {
        if((i_0 < i32(40)))
        {
        }
        else
        {
            break;
        }
        var mid_1 : vec2<f32> = _S110 * dd_add_0(lo_3, hi_4);
        if(dd_gt_zero_0(dd_sub_0(target_1, dd_mul_0(mid_1, dd_mul_0(dd_sub_0(dd_from_0(1.0f), mid_1), dd_sub_0(dd_from_0(2.0f), mid_1))))))
        {
            lo_3 = mid_1;
        }
        else
        {
            hi_4 = mid_1;
        }
        i_0 = i_0 + i32(1);
    }
    return _S110 * dd_add_0(lo_3, hi_4);
}

fn folded_build_crit_0( p_4 : vec2<f32>,  lo_4 : f32,  hi_5 : f32,  centre_2 : vec2<f32>,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  fold_info_2 : vec4<f32>,  crit_0 : ptr<function, array<f32, i32(21)>>)
{
    var _S112 : f32 = half_size_2.x;
    var _S113 : f32 = half_size_2.y;
    var r_4 : vec4<f32> = clamp(radii_3, vec4<f32>(0.0f), vec4<f32>(min(_S112, _S113)));
    var _S114 : f32 = fold_info_2.z;
    var _S115 : f32 = fold_info_2.y;
    var s_peak_0 : vec2<f32> = folded_peak_s_dd_0(_S114, _S115);
    var _S116 : bool;
    if((_S115 > _S112))
    {
        _S116 = (_S112 >= 0.0f);
    }
    else
    {
        _S116 = false;
    }
    var s_width_0 : f32;
    if(_S116)
    {
        var u_0 : f32 = sqrt(_S112 / _S115);
        s_width_0 = u_0 / (1.0f + sqrt(max(1.0f - u_0, 0.0f)));
    }
    else
    {
        s_width_0 = 0.0f;
    }
    var rem_x_0 : f32 = _S112 - abs(p_4.x - centre_2.x);
    if((rem_x_0 > 0.0f))
    {
        _S116 = (rem_x_0 < _S115);
    }
    else
    {
        _S116 = false;
    }
    var s_dx0_0 : f32;
    if(_S116)
    {
        var u_1 : f32 = sqrt(rem_x_0 / _S115);
        s_dx0_0 = u_1 / (1.0f + sqrt(max(1.0f - u_1, 0.0f)));
    }
    else
    {
        s_dx0_0 = 0.0f;
    }
    var _S117 : f32 = fold_info_2.x;
    var edge_lo_f_0 : f32 = _S117 - _S114;
    var edge_hi_f_0 : f32 = _S117 + _S114;
    var _S118 : f32 = _S114 * s_peak_0.x;
    var _S119 : f32 = edge_lo_f_0 + _S118;
    var _S120 : f32 = edge_hi_f_0 - _S118;
    var _S121 : f32 = _S114 * s_width_0;
    var _S122 : f32 = edge_lo_f_0 + _S121;
    var _S123 : f32 = edge_hi_f_0 - _S121;
    var _S124 : f32 = _S114 * s_dx0_0;
    var _S125 : f32 = edge_lo_f_0 + _S124;
    var _S126 : f32 = edge_hi_f_0 - _S124;
    if(((max(abs(_S117), _S114)) < 9.99999961690316245e+35f))
    {
        _S116 = (_S114 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S116 = false;
    }
    var edge_lo_f_1 : f32;
    var edge_hi_f_1 : f32;
    var peak_lo_0 : f32;
    var peak_hi_0 : f32;
    var width_lo_0 : f32;
    var width_hi_0 : f32;
    var dx0_lo_0 : f32;
    var dx0_hi_0 : f32;
    if(_S116)
    {
        var _S127 : vec2<f32> = dd_from_0(_S117);
        var _S128 : vec2<f32> = dd_from_0(_S114);
        var edge_lo_0 : vec2<f32> = dd_sub_0(_S127, _S128);
        var edge_hi_0 : vec2<f32> = dd_add_0(_S127, _S128);
        var d_peak_0 : vec2<f32> = dd_mul_0(_S128, s_peak_0);
        var d_width_0 : vec2<f32> = dd_mul_0(_S128, dd_from_0(s_width_0));
        var d_dx0_0 : vec2<f32> = dd_mul_0(_S128, dd_from_0(s_dx0_0));
        var _S129 : f32 = edge_hi_0.x;
        var _S130 : f32 = dd_add_0(edge_lo_0, d_peak_0).x;
        var _S131 : f32 = dd_sub_0(edge_hi_0, d_peak_0).x;
        var _S132 : f32 = dd_add_0(edge_lo_0, d_width_0).x;
        var _S133 : f32 = dd_sub_0(edge_hi_0, d_width_0).x;
        var _S134 : f32 = dd_add_0(edge_lo_0, d_dx0_0).x;
        var _S135 : f32 = dd_sub_0(edge_hi_0, d_dx0_0).x;
        edge_lo_f_1 = edge_lo_0.x;
        edge_hi_f_1 = _S129;
        peak_lo_0 = _S130;
        peak_hi_0 = _S131;
        width_lo_0 = _S132;
        width_hi_0 = _S133;
        dx0_lo_0 = _S134;
        dx0_hi_0 = _S135;
    }
    else
    {
        edge_lo_f_1 = edge_lo_f_0;
        edge_hi_f_1 = edge_hi_f_0;
        peak_lo_0 = _S119;
        peak_hi_0 = _S120;
        width_lo_0 = _S122;
        width_hi_0 = _S123;
        dx0_lo_0 = _S125;
        dx0_hi_0 = _S126;
    }
    var sh_y_0 : f32;
    if((_S113 > _S112))
    {
        sh_y_0 = _S113 - _S112;
    }
    else
    {
        sh_y_0 = 0.0f;
    }
    (*crit_0)[i32(0)] = p_4.y;
    var _S136 : f32 = centre_2.y;
    (*crit_0)[i32(1)] = _S136;
    (*crit_0)[i32(2)] = _S136 - sh_y_0;
    (*crit_0)[i32(3)] = _S136 + sh_y_0;
    (*crit_0)[i32(4)] = _S117;
    (*crit_0)[i32(5)] = edge_lo_f_1;
    (*crit_0)[i32(6)] = edge_hi_f_1;
    var _S137 : f32 = _S114 * 0.57735025882720947f;
    (*crit_0)[i32(7)] = _S117 - _S137;
    (*crit_0)[i32(8)] = _S117 + _S137;
    (*crit_0)[i32(9)] = peak_lo_0;
    (*crit_0)[i32(10)] = peak_hi_0;
    (*crit_0)[i32(11)] = width_lo_0;
    (*crit_0)[i32(12)] = width_hi_0;
    (*crit_0)[i32(13)] = dx0_lo_0;
    (*crit_0)[i32(14)] = dx0_hi_0;
    (*crit_0)[i32(15)] = _S136 - (_S113 - r_4.x);
    (*crit_0)[i32(16)] = _S136 - (_S113 - r_4.y);
    (*crit_0)[i32(17)] = _S136 + (_S113 - r_4.z);
    (*crit_0)[i32(18)] = _S136 + (_S113 - r_4.w);
    (*crit_0)[i32(19)] = lo_4;
    (*crit_0)[i32(20)] = hi_5;
    return;
}

fn dd_ge_zero_0( a_12 : vec2<f32>) -> bool
{
    var _S138 : f32 = a_12.x;
    var _S139 : bool;
    if((_S138 > 0.0f))
    {
        _S139 = true;
    }
    else
    {
        if(_S138 == 0.0f)
        {
            _S139 = ((a_12.y) >= 0.0f);
        }
        else
        {
            _S139 = false;
        }
    }
    return _S139;
}

fn folded_side_ext_dd_0( ay_dd_0 : vec2<f32>,  half_x_0 : f32,  half_y_0 : f32,  r_s_0 : f32,  w_dd_0 : vec2<f32>) -> f32
{
    var _S140 : vec2<f32> = dd_from_0(r_s_0);
    var qy_dd_0 : vec2<f32> = dd_sub_0(ay_dd_0, dd_sub_0(dd_from_0(half_y_0), _S140));
    if(!dd_gt_zero_0(qy_dd_0))
    {
        var slack_0 : vec2<f32> = dd_sub_0(dd_from_0(half_x_0), w_dd_0);
        var _S141 : f32;
        if(dd_ge_zero_0(slack_0))
        {
            _S141 = max(slack_0.x, 0.0f);
        }
        else
        {
            _S141 = -1.0f;
        }
        return _S141;
    }
    var rw_dd_0 : vec2<f32> = dd_sub_0(_S140, w_dd_0);
    var slack_1 : vec2<f32> = dd_sub_0(rw_dd_0, qy_dd_0);
    if(!dd_ge_zero_0(slack_1))
    {
        return -1.0f;
    }
    return half_x_0 - r_s_0 + sqrt(max(slack_1.x, 0.0f) * max(dd_add_0(rw_dd_0, qy_dd_0).x, 0.0f));
}

fn folded_row_dist_0( px_0 : f32,  py_0 : f32,  y_3 : f32,  centre_3 : vec2<f32>,  half_size_3 : vec2<f32>,  radii_4 : vec4<f32>,  fold_info_3 : vec4<f32>) -> f32
{
    var _S142 : f32 = half_size_3.x;
    var _S143 : f32 = half_size_3.y;
    var _S144 : f32 = min(_S142, _S143);
    var use_dd_0 : bool;
    if(dd_fold_safe_0(y_3, fold_info_3))
    {
        use_dd_0 = ((max(max(abs(centre_3.y), _S143), _S142)) <= 9.99999986991104e+14f);
    }
    else
    {
        use_dd_0 = false;
    }
    var dx_0 : f32;
    var ext_l_0 : f32;
    var ext_r_0 : f32;
    if(use_dd_0)
    {
        var w_dd_1 : vec2<f32>;
        var dummy_w1_0 : vec2<f32>;
        var dummy_omt2_0 : vec2<f32>;
        var dummy_abs_t_0 : f32;
        var dummy_sgn_0 : f32;
        var _S145 : bool = dd_fold_eval_0(y_3, fold_info_3, &(w_dd_1), &(dummy_w1_0), &(dummy_omt2_0), &(dummy_abs_t_0), &(dummy_sgn_0));
        var ly_dd_0 : vec2<f32> = dd_sub_0(dd_from_0(y_3), dd_from_0(centre_3.y));
        var _S146 : f32 = ly_dd_0.x;
        var neg_ly_0 : bool;
        if((_S146 < 0.0f))
        {
            neg_ly_0 = true;
        }
        else
        {
            if(_S146 == 0.0f)
            {
                use_dd_0 = ((ly_dd_0.y) < 0.0f);
            }
            else
            {
                use_dd_0 = false;
            }
            neg_ly_0 = use_dd_0;
        }
        var ay_dd_1 : vec2<f32>;
        if(neg_ly_0)
        {
            ay_dd_1 = vec2<f32>(- _S146, - ly_dd_0.y);
        }
        else
        {
            ay_dd_1 = ly_dd_0;
        }
        if(!dd_ge_zero_0(dd_sub_0(dd_sub_0(dd_from_0(_S143), ay_dd_1), w_dd_1)))
        {
            return 1.0e+09f;
        }
        if(neg_ly_0)
        {
            dx_0 = radii_4.x;
        }
        else
        {
            dx_0 = radii_4.w;
        }
        var r_l_0 : f32 = clamp(dx_0, 0.0f, _S144);
        if(neg_ly_0)
        {
            dx_0 = radii_4.y;
        }
        else
        {
            dx_0 = radii_4.z;
        }
        var _S147 : f32 = folded_side_ext_dd_0(ay_dd_1, _S142, _S143, clamp(dx_0, 0.0f, _S144), w_dd_1);
        ext_l_0 = folded_side_ext_dd_0(ay_dd_1, _S142, _S143, r_l_0, w_dd_1);
        ext_r_0 = _S147;
    }
    else
    {
        var df_1 : f32 = y_3 - fold_info_3.x;
        var _S148 : f32 = fold_info_3.z;
        if(((abs(df_1)) < _S148))
        {
            var dt_0 : f32 = df_1 / _S148;
            var omt2_0 : f32 = 1.0f - dt_0 * dt_0;
            dx_0 = fold_info_3.y * omt2_0 * omt2_0;
        }
        else
        {
            dx_0 = 0.0f;
        }
        var ly_0 : f32 = y_3 - centre_3.y;
        var ay_0 : f32 = abs(ly_0);
        if((ay_0 > (_S143 - dx_0)))
        {
            return 1.0e+09f;
        }
        var _S149 : bool = (ly_0 < 0.0f);
        if(_S149)
        {
            ext_l_0 = radii_4.x;
        }
        else
        {
            ext_l_0 = radii_4.w;
        }
        var r_l_1 : f32 = clamp(ext_l_0, 0.0f, _S144);
        if(_S149)
        {
            ext_l_0 = radii_4.y;
        }
        else
        {
            ext_l_0 = radii_4.z;
        }
        var r_r_0 : f32 = clamp(ext_l_0, 0.0f, _S144);
        var _S150 : f32 = _S143 - r_l_1;
        if((ay_0 <= _S150))
        {
            if((_S142 >= dx_0))
            {
                ext_l_0 = _S142 - dx_0;
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        else
        {
            var qy_0 : f32 = ay_0 - _S150;
            var rw_0 : f32 = r_l_1 - dx_0;
            if((rw_0 >= qy_0))
            {
                ext_l_0 = _S142 - r_l_1 + sqrt(max((rw_0 - qy_0) * (rw_0 + qy_0), 0.0f));
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        var _S151 : f32 = _S143 - r_r_0;
        if((ay_0 <= _S151))
        {
            if((_S142 >= dx_0))
            {
                ext_r_0 = _S142 - dx_0;
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
        else
        {
            var qy_1 : f32 = ay_0 - _S151;
            var rw_1 : f32 = r_r_0 - dx_0;
            if((rw_1 >= qy_1))
            {
                ext_r_0 = _S142 - r_r_0 + sqrt(max((rw_1 - qy_1) * (rw_1 + qy_1), 0.0f));
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
    }
    var lx_0 : f32 = px_0 - centre_3.x;
    if((ext_l_0 >= 0.0f))
    {
        var _S152 : f32 = - ext_l_0;
        if((lx_0 < _S152))
        {
            dx_0 = _S152 - lx_0;
        }
        else
        {
            if((lx_0 > 0.0f))
            {
                dx_0 = lx_0;
            }
            else
            {
                dx_0 = 0.0f;
            }
        }
        dx_0 = min(1.0e+09f, dx_0);
    }
    else
    {
        dx_0 = 1.0e+09f;
    }
    if((ext_r_0 >= 0.0f))
    {
        var dxr_0 : f32;
        if((lx_0 < 0.0f))
        {
            dxr_0 = - lx_0;
        }
        else
        {
            if((lx_0 > ext_r_0))
            {
                ext_l_0 = lx_0 - ext_r_0;
            }
            else
            {
                ext_l_0 = 0.0f;
            }
            dxr_0 = ext_l_0;
        }
        dx_0 = min(dx_0, dxr_0);
    }
    if((dx_0 >= 1.0e+08f))
    {
        dx_0 = 1.0e+09f;
    }
    else
    {
        dx_0 = length(vec2<f32>(dx_0, y_3 - py_0));
    }
    return dx_0;
}

fn folded_refine_bracket_0( a_13 : f32,  b_8 : f32,  fa_0 : f32,  fb_0 : f32,  px_1 : f32,  py_1 : f32,  centre_4 : vec2<f32>,  half_size_4 : vec2<f32>,  radii_5 : vec4<f32>,  fold_info_4 : vec4<f32>) -> f32
{
    var _S153 : f32 = b_8 - a_13;
    if((_S153 <= 9.99999997475242708e-07f))
    {
        return min(fa_0, fb_0);
    }
    var _S154 : f32 = 0.6180340051651001f * _S153;
    var c_3 : f32 = b_8 - _S154;
    var d_7 : f32 = a_13 + _S154;
    var fc_0 : f32 = folded_row_dist_0(px_1, py_1, c_3, centre_4, half_size_4, radii_5, fold_info_4);
    var fd_0 : f32 = folded_row_dist_0(px_1, py_1, d_7, centre_4, half_size_4, radii_5, fold_info_4);
    var _S155 : f32 = min(min(fa_0, fb_0), min(fc_0, fd_0));
    var fc_1 : f32 = fc_0;
    var fd_1 : f32 = fd_0;
    var _S156 : f32 = fa_0;
    var _S157 : f32 = fb_0;
    var d_8 : f32 = d_7;
    var c_4 : f32 = c_3;
    var _S158 : f32 = a_13;
    var _S159 : f32 = b_8;
    var best_0 : f32 = _S155;
    var it_0 : i32 = i32(0);
    loop
    {
        if((it_0 < i32(16)))
        {
        }
        else
        {
            break;
        }
        var go_left_0 : bool;
        if((fc_1 < fd_1))
        {
            go_left_0 = true;
        }
        else
        {
            if((fc_1 >= 1.0e+08f))
            {
                go_left_0 = (fd_1 >= 1.0e+08f);
            }
            else
            {
                go_left_0 = false;
            }
            var _S160 : bool;
            if(go_left_0)
            {
                _S160 = (_S156 < _S157);
            }
            else
            {
                _S160 = false;
            }
            go_left_0 = _S160;
        }
        var y_next_0 : f32;
        var fc_2 : f32;
        if(go_left_0)
        {
            var c_5 : f32 = d_8 - 0.6180340051651001f * (d_8 - _S158);
            var _S161 : f32 = d_8;
            y_next_0 = c_5;
            fc_2 = fc_1;
            _S157 = fd_1;
            d_8 = c_4;
            c_4 = c_5;
            _S159 = _S161;
        }
        else
        {
            var d_9 : f32 = c_4 + 0.6180340051651001f * (_S159 - c_4);
            var _S162 : f32 = d_8;
            var _S163 : f32 = c_4;
            y_next_0 = d_9;
            fc_2 = fd_1;
            _S156 = fc_1;
            d_8 = d_9;
            c_4 = _S162;
            _S158 = _S163;
        }
        var f_next_0 : f32 = folded_row_dist_0(px_1, py_1, y_next_0, centre_4, half_size_4, radii_5, fold_info_4);
        if(go_left_0)
        {
            fc_1 = f_next_0;
            fd_1 = fc_2;
        }
        else
        {
            fc_1 = fc_2;
            fd_1 = f_next_0;
        }
        var _S164 : f32 = min(best_0, f_next_0);
        var _S165 : i32 = it_0 + i32(1);
        best_0 = _S164;
        it_0 = _S165;
    }
    return best_0;
}

fn folded_refine_around_0( best_y_0 : f32,  best_d_0 : f32,  left_y_0 : f32,  right_y_0 : f32,  p_5 : vec2<f32>,  centre_5 : vec2<f32>,  half_size_5 : vec2<f32>,  radii_6 : vec4<f32>,  fold_info_5 : vec4<f32>) -> f32
{
    var best_1 : f32 = best_d_0;
    var side_0 : i32 = i32(0);
    loop
    {
        if((side_0 < i32(2)))
        {
        }
        else
        {
            break;
        }
        var _S166 : bool = side_0 == i32(0);
        var ya_0 : f32;
        if(_S166)
        {
            ya_0 = left_y_0;
        }
        else
        {
            ya_0 = best_y_0;
        }
        var yb_0 : f32;
        if(_S166)
        {
            yb_0 = best_y_0;
        }
        else
        {
            yb_0 = right_y_0;
        }
        if((ya_0 < yb_0))
        {
            var y_end_0 : f32;
            if(_S166)
            {
                y_end_0 = left_y_0;
            }
            else
            {
                y_end_0 = right_y_0;
            }
            var _S167 : f32 = p_5.x;
            var _S168 : f32 = p_5.y;
            var f_end_0 : f32 = folded_row_dist_0(_S167, _S168, y_end_0, centre_5, half_size_5, radii_6, fold_info_5);
            var fa_1 : f32;
            if(_S166)
            {
                fa_1 = f_end_0;
            }
            else
            {
                fa_1 = best_d_0;
            }
            var fb_1 : f32;
            if(_S166)
            {
                fb_1 = best_d_0;
            }
            else
            {
                fb_1 = f_end_0;
            }
            best_1 = min(best_1, folded_refine_bracket_0(ya_0, yb_0, fa_1, fb_1, _S167, _S168, centre_5, half_size_5, radii_6, fold_info_5));
        }
        side_0 = side_0 + i32(1);
    }
    return best_1;
}

fn folded_exterior_dist_aa_0( p_6 : vec2<f32>,  centre_6 : vec2<f32>,  half_size_6 : vec2<f32>,  radii_7 : vec4<f32>,  fold_info_6 : vec4<f32>) -> f32
{
    var best_lo_d_0 : f32;
    var best_lo_y_0 : f32;
    var best_hi_d_0 : f32;
    var best_hi_y_0 : f32;
    var y_4 : f32;
    var run_s_0 : bool;
    var _S169 : bool;
    var _S170 : bool;
    var bd_0 : f32;
    var ly_1 : f32;
    var ry_0 : f32;
    var _S171 : f32 = centre_6.y;
    var _S172 : f32 = half_size_6.y;
    var _S173 : f32 = p_6.y;
    var _S174 : f32 = max(_S171 - _S172, _S173 - 0.5f);
    var _S175 : f32 = min(_S171 + _S172, _S173 + 0.5f);
    if((_S175 < _S174))
    {
        return 1.0e+09f;
    }
    var crit_1 : array<f32, i32(21)>;
    folded_build_crit_0(p_6, _S174, _S175, centre_6, half_size_6, radii_7, fold_info_6, &(crit_1));
    var best_lo_d_1 : f32 = 1.0e+09f;
    var best_hi_d_1 : f32 = 1.0e+09f;
    var best_lo_y_1 : f32 = _S174;
    var best_hi_y_1 : f32 = _S175;
    var k_3 : i32 = i32(0);
    loop
    {
        if((k_3 < i32(38)))
        {
        }
        else
        {
            break;
        }
        if((k_3 <= i32(16)))
        {
            y_4 = _S174 + (_S175 - _S174) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S174))
        {
            run_s_0 = (y_4 <= _S175);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            var d_10 : f32 = folded_row_dist_0(p_6.x, _S173, y_4, centre_6, half_size_6, radii_7, fold_info_6);
            var _S176 : f32 = fold_info_6.x;
            if((y_4 <= _S176))
            {
                _S169 = (d_10 < best_lo_d_1);
            }
            else
            {
                _S169 = false;
            }
            if(_S169)
            {
                best_lo_d_0 = d_10;
                best_lo_y_0 = y_4;
            }
            else
            {
                best_lo_d_0 = best_lo_d_1;
                best_lo_y_0 = best_lo_y_1;
            }
            if((y_4 >= _S176))
            {
                _S170 = (d_10 < best_hi_d_1);
            }
            else
            {
                _S170 = false;
            }
            if(_S170)
            {
                best_hi_d_0 = d_10;
                best_hi_y_0 = y_4;
            }
            else
            {
                best_hi_d_0 = best_hi_d_1;
                best_hi_y_0 = best_hi_y_1;
            }
            best_lo_d_1 = best_lo_d_0;
            best_hi_d_1 = best_hi_d_0;
            best_lo_y_1 = best_lo_y_0;
            best_hi_y_1 = best_hi_y_0;
        }
        k_3 = k_3 + i32(1);
    }
    var _S177 : f32 = min(best_lo_d_1, best_hi_d_1);
    var _S178 : f32 = fold_info_6.z;
    if((_S178 < 1.00000000362749373e-15f))
    {
        run_s_0 = (_S172 > _S178);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((abs(_S173 - fold_info_6.x)) < _S178);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) >= _S174);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) <= _S175);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        var _S179 : f32 = fold_info_6.x;
        var dx_1 : f32 = folded_row_dist_0(p_6.x, _S179, _S179, centre_6, half_size_6, radii_7, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_1 < 1.0e+08f))
        {
            best_lo_d_0 = min(_S177, length(vec2<f32>(dx_1, _S178 - abs(_S173 - _S179))));
        }
        else
        {
            best_lo_d_0 = _S177;
        }
    }
    else
    {
        best_lo_d_0 = _S177;
    }
    best_lo_y_0 = _S174;
    best_hi_d_0 = _S175;
    best_hi_y_0 = _S174;
    var right_hi_0 : f32 = _S175;
    k_3 = i32(0);
    loop
    {
        if((k_3 < i32(38)))
        {
        }
        else
        {
            break;
        }
        if((k_3 <= i32(16)))
        {
            y_4 = _S174 + (_S175 - _S174) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S174))
        {
            run_s_0 = (y_4 <= _S175);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            if((y_4 < best_lo_y_1))
            {
                _S169 = (y_4 > best_lo_y_0);
            }
            else
            {
                _S169 = false;
            }
            if(_S169)
            {
                bd_0 = y_4;
            }
            else
            {
                bd_0 = best_lo_y_0;
            }
            if((y_4 > best_lo_y_1))
            {
                _S170 = (y_4 < best_hi_d_0);
            }
            else
            {
                _S170 = false;
            }
            if(_S170)
            {
                ly_1 = y_4;
            }
            else
            {
                ly_1 = best_hi_d_0;
            }
            var _S180 : bool;
            if((y_4 < best_hi_y_1))
            {
                _S180 = (y_4 > best_hi_y_0);
            }
            else
            {
                _S180 = false;
            }
            if(_S180)
            {
                ry_0 = y_4;
            }
            else
            {
                ry_0 = best_hi_y_0;
            }
            var _S181 : bool;
            if((y_4 > best_hi_y_1))
            {
                _S181 = (y_4 < right_hi_0);
            }
            else
            {
                _S181 = false;
            }
            var _S182 : f32;
            if(_S181)
            {
                _S182 = y_4;
            }
            else
            {
                _S182 = right_hi_0;
            }
            best_lo_y_0 = bd_0;
            best_hi_d_0 = ly_1;
            best_hi_y_0 = ry_0;
            right_hi_0 = _S182;
        }
        k_3 = k_3 + i32(1);
    }
    var s_8 : i32 = i32(0);
    loop
    {
        if((s_8 < i32(2)))
        {
        }
        else
        {
            break;
        }
        var _S183 : bool = s_8 == i32(0);
        if(_S183)
        {
            run_s_0 = (best_lo_d_1 < 1.0e+08f);
        }
        else
        {
            if((best_hi_d_1 < 1.0e+08f))
            {
                run_s_0 = best_hi_y_1 != best_lo_y_1;
            }
            else
            {
                run_s_0 = false;
            }
        }
        if(run_s_0)
        {
            if(_S183)
            {
                y_4 = best_lo_y_1;
            }
            else
            {
                y_4 = best_hi_y_1;
            }
            if(_S183)
            {
                bd_0 = best_lo_d_1;
            }
            else
            {
                bd_0 = best_hi_d_1;
            }
            if(_S183)
            {
                ly_1 = best_lo_y_0;
            }
            else
            {
                ly_1 = best_hi_y_0;
            }
            if(_S183)
            {
                ry_0 = best_hi_d_0;
            }
            else
            {
                ry_0 = right_hi_0;
            }
            best_lo_d_0 = min(best_lo_d_0, folded_refine_around_0(y_4, bd_0, ly_1, ry_0, p_6, centre_6, half_size_6, radii_7, fold_info_6));
        }
        s_8 = s_8 + i32(1);
    }
    return best_lo_d_0;
}

fn folded_outline_grad_0( local_2 : vec2<f32>,  centre_7 : vec2<f32>,  p_7 : vec2<f32>,  half_size_7 : vec2<f32>,  radii_8 : vec4<f32>,  fold_info_7 : vec4<f32>,  exact_exterior_0 : bool,  fold_empty_0 : bool,  out_d_1 : ptr<function, f32>,  out_unit_0 : ptr<function, vec2<f32>>,  out_has_grad_0 : ptr<function, f32>)
{
    var d_box_0 : f32;
    var g_3 : vec2<f32>;
    rounded_box_grad_0(local_2, half_size_7, radii_8, &(d_box_0), &(g_3));
    var d_fold_0 : f32 = d_box_0;
    var _S184 : bool = (d_box_0 > 0.0f);
    var _S185 : f32 = fold_info_7.y;
    var has_fold_0 : bool;
    if((_S185 > 0.0f))
    {
        has_fold_0 = ((fold_info_7.z) > 0.0f);
    }
    else
    {
        has_fold_0 = false;
    }
    var huge_gy_0 : bool;
    var d_fold_pos_0 : bool;
    var huge_sign_0 : f32;
    var d_fold_1 : f32;
    if(has_fold_0)
    {
        var _S186 : f32 = p_7.y;
        if(dd_fold_safe_0(_S186, fold_info_7))
        {
            var w_0 : vec2<f32>;
            var w1_0 : vec2<f32>;
            var omt2_1 : vec2<f32>;
            var abs_t_0 : f32;
            var sgn_0 : f32;
            var _S187 : bool = dd_fold_eval_0(_S186, fold_info_7, &(w_0), &(w1_0), &(omt2_1), &(abs_t_0), &(sgn_0));
            if(_S187)
            {
                if(((abs(d_box_0)) < 9.99999961690316245e+35f))
                {
                    var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), w_0);
                    var _S188 : f32 = d_fold_dd_0.x;
                    d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                    d_fold_1 = _S188;
                }
                else
                {
                    var d_fold_2 : f32 = d_fold_0 + w_0.x;
                    d_fold_pos_0 = (d_fold_2 > 0.0f);
                    d_fold_1 = d_fold_2;
                }
                if((abs_t_0 > 0.0f))
                {
                    huge_gy_0 = ((w1_0.x) > 0.0f);
                }
                else
                {
                    huge_gy_0 = false;
                }
                if(huge_gy_0)
                {
                    var q_4 : f32 = w1_0.x / fold_info_7.z * (4.0f * abs_t_0);
                    var _S189 : bool = !(q_4 < 9.9999998430674944e+17f);
                    if(_S189)
                    {
                        huge_sign_0 = - sgn_0;
                    }
                    else
                    {
                        g_3[i32(1)] = g_3[i32(1)] + - sgn_0 * q_4;
                        huge_sign_0 = 0.0f;
                    }
                    huge_gy_0 = _S189;
                }
                else
                {
                    huge_gy_0 = false;
                    huge_sign_0 = 0.0f;
                }
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S184;
                d_fold_1 = d_fold_0;
            }
        }
        else
        {
            var df_2 : f32 = _S186 - fold_info_7.x;
            var _S190 : f32 = fold_info_7.z;
            if(((abs(df_2)) < _S190))
            {
                var t_8 : f32 = df_2 / _S190;
                var omt2_2 : f32 = 1.0f - t_8 * t_8;
                var w1_1 : f32 = _S185 * omt2_2;
                var d_fold_3 : f32 = d_fold_0 + w1_1 * omt2_2;
                var _S191 : bool = (d_fold_3 > 0.0f);
                if(t_8 != 0.0f)
                {
                    huge_gy_0 = (w1_1 > 0.0f);
                }
                else
                {
                    huge_gy_0 = false;
                }
                if(huge_gy_0)
                {
                    var q_5 : f32 = w1_1 / _S190 * (4.0f * abs(t_8));
                    if(!(q_5 < 9.9999998430674944e+17f))
                    {
                        if((t_8 > 0.0f))
                        {
                            huge_sign_0 = -1.0f;
                        }
                        else
                        {
                            huge_sign_0 = 1.0f;
                        }
                        huge_gy_0 = true;
                    }
                    else
                    {
                        if((t_8 > 0.0f))
                        {
                            huge_sign_0 = -1.0f;
                        }
                        else
                        {
                            huge_sign_0 = 1.0f;
                        }
                        g_3[i32(1)] = g_3[i32(1)] + huge_sign_0 * q_5;
                        huge_gy_0 = false;
                        huge_sign_0 = 0.0f;
                    }
                }
                else
                {
                    huge_gy_0 = false;
                    huge_sign_0 = 0.0f;
                }
                d_fold_pos_0 = _S191;
                d_fold_1 = d_fold_3;
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S184;
                d_fold_1 = d_fold_0;
            }
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S184;
        d_fold_1 = d_fold_0;
    }
    (*out_unit_0) = vec2<f32>(0.0f);
    (*out_has_grad_0) = 0.0f;
    var d_norm_0 : f32;
    if(huge_gy_0)
    {
        (*out_unit_0) = vec2<f32>(0.0f, huge_sign_0);
        (*out_has_grad_0) = 1.0f;
        d_norm_0 = 0.0f;
    }
    else
    {
        var n_2 : f32 = length(g_3);
        var _S192 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S192;
    }
    if(has_fold_0)
    {
        has_fold_0 = d_fold_pos_0;
    }
    else
    {
        has_fold_0 = false;
    }
    if(has_fold_0)
    {
        if(!exact_exterior_0)
        {
            has_fold_0 = true;
        }
        else
        {
            has_fold_0 = (d_box_0 >= 0.5f);
        }
        if(has_fold_0)
        {
            has_fold_0 = true;
        }
        else
        {
            has_fold_0 = fold_empty_0;
        }
        if(has_fold_0)
        {
            (*out_d_1) = max(d_norm_0, d_box_0);
        }
        else
        {
            var d_ext_0 : f32 = folded_exterior_dist_aa_0(p_7, centre_7, half_size_7, radii_8, fold_info_7);
            if((d_ext_0 < 1.0e+08f))
            {
                huge_sign_0 = d_ext_0;
            }
            else
            {
                huge_sign_0 = 1.0f;
            }
            (*out_d_1) = huge_sign_0;
        }
    }
    else
    {
        (*out_d_1) = d_norm_0;
    }
    return;
}

fn ig_dither_noise_0( p_8 : vec2<f32>) -> f32
{
    return fract(52.982917785644531f * fract(dot(floor(p_8), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f))));
}

fn side_edge_pos_0( coord_0 : f32,  lo_5 : f32,  hi_6 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_6 - lo_5);
    var _S193 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S193 = true;
    }
    else
    {
        _S193 = (coord_0 <= lo_5);
    }
    if(_S193)
    {
        _S193 = true;
    }
    else
    {
        _S193 = (coord_0 >= hi_6);
    }
    if(_S193)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_5 + hi_6)) / half_span_0, 0.0f, 1.0f);
}

fn smoothstep01_0( x_1 : f32) -> f32
{
    var t_9 : f32 = clamp(x_1, 0.0f, 1.0f);
    return t_9 * t_9 * (3.0f - 2.0f * t_9);
}

fn continuous_edge_taper_0( local_3 : vec2<f32>,  half_size_8 : vec2<f32>,  r_5 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S194 : f32 = local_3.x;
    var _S195 : f32 = half_size_8.x;
    var _S196 : f32 = - _S195;
    var _S197 : f32 = r_5.x;
    var _S198 : f32 = r_5.y;
    var _S199 : f32 = r_5.w;
    var _S200 : f32 = r_5.z;
    var _S201 : f32 = local_3.y;
    var _S202 : f32 = half_size_8.y;
    var _S203 : f32 = - _S202;
    var _S204 : f32 = n_unit_0.y;
    var _S205 : f32 = max(- _S204, 0.0f);
    var _S206 : f32 = max(_S204, 0.0f);
    var _S207 : f32 = n_unit_0.x;
    var _S208 : f32 = max(- _S207, 0.0f);
    var _S209 : f32 = max(_S207, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S205 * _S205 * smoothstep01_0(side_edge_pos_0(_S194, _S196 + _S197, _S195 - _S198)) + _S206 * _S206 * smoothstep01_0(side_edge_pos_0(_S194, _S196 + _S199, _S195 - _S200)) + _S208 * _S208 * smoothstep01_0(side_edge_pos_0(_S201, _S203 + _S197, _S202 - _S199)) + _S209 * _S209 * smoothstep01_0(side_edge_pos_0(_S201, _S203 + _S198, _S202 - _S200)), 0.0f, 1.0f);
}

fn eval_dome_disp_0( rb_0 : f32,  local_4 : vec2<f32>,  py_2 : f32,  half_size_9 : vec2<f32>,  rho0_0 : f32,  fold_info_8 : vec4<f32>) -> vec2<f32>
{
    var has_fold_t_0 : bool;
    if(rb_0 == 0.0f)
    {
        has_fold_t_0 = true;
    }
    else
    {
        has_fold_t_0 = !(rho0_0 > 0.0f);
    }
    if(has_fold_t_0)
    {
        return vec2<f32>(0.0f);
    }
    var d_11 : vec2<f32> = local_4;
    var _S210 : f32 = half_size_9.x;
    var _S211 : f32 = half_size_9.y;
    if((_S210 >= _S211))
    {
        var half_spine_0 : f32 = _S210 - _S211;
        d_11[i32(0)] = d_11[i32(0)] - clamp(d_11.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S211 - _S210;
        d_11[i32(1)] = d_11[i32(1)] - clamp(d_11.y, - half_spine_1, half_spine_1);
    }
    var n_3 : vec2<f32> = d_11 / vec2<f32>(rho0_0);
    var u_2 : f32 = dot(n_3, n_3);
    var _S212 : f32 = fold_info_8.y;
    if((_S212 > 0.0f))
    {
        has_fold_t_0 = ((fold_info_8.z) > 0.0f);
    }
    else
    {
        has_fold_t_0 = false;
    }
    var fold_num_0 : f32;
    var u_3 : f32;
    if(has_fold_t_0)
    {
        var wr_0 : f32 = clamp(_S212 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_2, fold_info_8))
        {
            var w_1 : vec2<f32>;
            var w1_2 : vec2<f32>;
            var omt2_3 : vec2<f32>;
            var abs_t_1 : f32;
            var sgn_1 : f32;
            var _S213 : bool = dd_fold_eval_0(py_2, fold_info_8, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
            if(_S213)
            {
                var u_4 : f32 = u_2 + alpha_0 * (omt2_3.x * omt2_3.x);
                fold_num_0 = alpha_0 * (-4.0f * sgn_1 * abs_t_1 * omt2_3.x);
                u_3 = u_4;
            }
            else
            {
                fold_num_0 = 0.0f;
                u_3 = u_2;
            }
            has_fold_t_0 = _S213;
        }
        else
        {
            var df_3 : f32 = py_2 - fold_info_8.x;
            var _S214 : f32 = fold_info_8.z;
            var _S215 : bool = ((abs(df_3)) < _S214);
            if(_S215)
            {
                var t_10 : f32 = df_3 / _S214;
                var omt2_4 : f32 = 1.0f - t_10 * t_10;
                var u_5 : f32 = u_2 + alpha_0 * omt2_4 * omt2_4;
                fold_num_0 = alpha_0 * (-4.0f * t_10 * omt2_4);
                u_3 = u_5;
            }
            else
            {
                fold_num_0 = 0.0f;
                u_3 = u_2;
            }
            has_fold_t_0 = _S215;
        }
    }
    else
    {
        has_fold_t_0 = false;
        fold_num_0 = 0.0f;
        u_3 = u_2;
    }
    var _S216 : f32 = max(1.0f - u_3, 0.0f);
    if((_S216 <= 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var s_9 : f32 = -2.0f * rb_0 * _S216;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_9)) * n_3;
    if(has_fold_t_0)
    {
        has_fold_t_0 = fold_num_0 != 0.0f;
    }
    else
    {
        has_fold_t_0 = false;
    }
    if(has_fold_t_0)
    {
        disp_dome_0[i32(1)] = disp_dome_0[i32(1)] + s_9 * rho0_0 * fold_num_0 / fold_info_8.z;
    }
    if(!((abs(disp_dome_0.x)) < 1.00000001504746622e+30f))
    {
        disp_dome_0[i32(0)] = 0.0f;
    }
    if(!((abs(disp_dome_0.y)) < 1.00000001504746622e+30f))
    {
        disp_dome_0[i32(1)] = 0.0f;
    }
    return disp_dome_0;
}

fn mat_srgb_to_linear_ch_0( c_6 : f32) -> f32
{
    var x_2 : f32 = clamp(c_6, 0.0f, 1.0f);
    var _S217 : f32;
    if((x_2 <= 0.040449999272823334f))
    {
        _S217 = x_2 / 12.920000076293945f;
    }
    else
    {
        _S217 = pow((x_2 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S217;
}

fn mat_srgb_to_linear_0( c_7 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_7.x), mat_srgb_to_linear_ch_0(c_7.y), mat_srgb_to_linear_ch_0(c_7.z));
}

fn mat_norm3_0( v_1 : vec3<f32>) -> vec3<f32>
{
    var _S218 : f32 = max(max(abs(v_1.x), abs(v_1.y)), abs(v_1.z));
    var _S219 : vec3<f32>;
    if((_S218 > 9.99999986991104e+14f))
    {
        _S219 = v_1 / vec3<f32>(_S218);
    }
    else
    {
        _S219 = v_1;
    }
    var len_1 : f32 = length(_S219);
    if((len_1 > 1.00000001168609742e-07f))
    {
        _S219 = _S219 / vec3<f32>(len_1);
    }
    else
    {
        _S219 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S219;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    if((studio_gain_0 <= 0.0f))
    {
        return vec3<f32>(1.0f);
    }
    var _S220 : vec3<f32> = vec3<f32>(0.5f) * (studio_0.ambient_zenith_0.xyz + studio_0.ambient_horizon_0.xyz);
    var _S221 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_4 : u32 = u32(0);
    var out_rgb_0 : vec3<f32> = _S220;
    loop
    {
        if((k_4 < _S221))
        {
        }
        else
        {
            break;
        }
        var out_rgb_1 : vec3<f32> = out_rgb_0 + studio_0.lights_0.data_0[k_4].radiance_0.xyz * vec3<f32>((max(mat_norm3_0(studio_0.lights_0.data_0[k_4].dir_hx_0.xyz).z, 0.0f) * clamp(4.0f * studio_0.lights_0.data_0[k_4].dir_hx_0.w * studio_0.lights_0.data_0[k_4].right_hy_0.w / 3.1415927410125732f, 0.0f, 1.0f)));
        k_4 = k_4 + u32(1);
        out_rgb_0 = out_rgb_1;
    }
    return out_rgb_0 * vec3<f32>(studio_gain_0);
}

fn duff_onb_0( n_4 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S222 : f32 = n_4.z;
    var s_10 : f32;
    if((_S222 >= 0.0f))
    {
        s_10 = 1.0f;
    }
    else
    {
        s_10 = -1.0f;
    }
    var a_14 : f32 = -1.0f / (s_10 + _S222);
    var _S223 : f32 = n_4.x;
    var _S224 : f32 = n_4.y;
    var b_9 : f32 = _S223 * _S224 * a_14;
    (*right_0) = vec3<f32>(1.0f + s_10 * _S223 * _S223 * a_14, s_10 * b_9, - s_10 * _S223);
    (*up_0) = vec3<f32>(b_9, s_10 + _S224 * _S224 * a_14, - _S224);
    return;
}

fn smoothstep_range_0( e0_0 : f32,  e1_0 : f32,  x_3 : f32) -> f32
{
    var denom_0 : f32 = e1_0 - e0_0;
    if(((abs(denom_0)) < 1.00000001168609742e-07f))
    {
        var _S225 : f32;
        if((x_3 < e0_0))
        {
            _S225 = 0.0f;
        }
        else
        {
            _S225 = 1.0f;
        }
        return _S225;
    }
    return smoothstep01_0((x_3 - e0_0) / denom_0);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  roughness_0 : f32) -> f32
{
    var _S226 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S227 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var rh_len_0 : f32 = length(rh_0);
    if(!(rh_len_0 > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var u_6 : vec3<f32> = rh_0 / vec3<f32>(rh_len_0);
        var orth_0 : vec3<f32> = u_6 - vec3<f32>(dot(u_6, ldir_0)) * ldir_0;
        var olen_0 : f32 = length(orth_0);
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S228 : vec3<f32> = orth_0 / vec3<f32>(olen_0);
            lright_0 = _S228;
            lup_0 = cross(ldir_0, _S228);
        }
    }
    var hx_0 : f32 = clamp(_S226.w, 0.0099999997764825821f, 1.5393804311752319f);
    var hy_0 : f32 = clamp(_S227.w, 0.0099999997764825821f, 1.5393804311752319f);
    var cx_0 : f32 = cos(hx_0);
    var cy_0 : f32 = cos(hy_0);
    var r_dot_d_0 : f32 = dot(R_0, ldir_0);
    var r_dot_r_0 : f32 = dot(R_0, lright_0);
    var r_dot_u_0 : f32 = dot(R_0, lup_0);
    var _S229 : f32 = sin(hx_0) * r_dot_d_0;
    var _S230 : f32 = sin(hy_0) * r_dot_d_0;
    var rough2_0 : f32 = roughness_0 * roughness_0;
    var soft_0 : f32 = 0.019999999552965164f + 0.55000001192092896f * rough2_0;
    var _S231 : f32 = - soft_0;
    return smoothstep_range_0(soft_0, _S231, max(cx_0 * r_dot_r_0 - _S229, - cx_0 * r_dot_r_0 - _S229)) * smoothstep_range_0(soft_0, _S231, max(cy_0 * r_dot_u_0 - _S230, - cy_0 * r_dot_u_0 - _S230)) / (1.0f + 2.5f * rough2_0);
}

fn mat_linear_to_srgb_ch_0( c_8 : f32) -> f32
{
    var x_4 : f32 = clamp(c_8, 0.0f, 1.0f);
    var _S232 : f32;
    if((x_4 <= 0.0031308000907301903f))
    {
        _S232 = x_4 * 12.920000076293945f;
    }
    else
    {
        _S232 = 1.0549999475479126f * pow(x_4, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S232;
}

fn mat_linear_to_srgb_0( c_9 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_linear_to_srgb_ch_0(c_9.x), mat_linear_to_srgb_ch_0(c_9.y), mat_linear_to_srgb_ch_0(c_9.z));
}

struct pixelOutput_4
{
    @location(0) output_4 : vec4<f32>,
};

struct pixelInput_4
{
    @interpolate(flat) @location(0) index_6 : u32,
    @location(1) turned_5 : vec2<f32>,
};

fn eval_material_rim_0( _S233 : u32,  _S234 : vec2<f32>,  _S235 : vec2<f32>,  _S236 : vec2<f32>,  _S237 : vec2<f32>,  _S238 : f32,  _S239 : vec4<f32>,  _S240 : vec4<f32>,  _S241 : ptr<function, vec2<f32>>,  _S242 : ptr<function, vec2<f32>>,  _S243 : ptr<function, vec2<f32>>)
{
    var _S244 : vec2<f32> = vec2<f32>(0.0f);
    (*_S241) = _S244;
    (*_S242) = _S244;
    (*_S243) = _S244;
    var _S245 : vec4<f32> = materials_0[_S233].optics_0;
    var _S246 : f32 = min(max(materials_0[_S233].optics_0.z, 0.0f), _S238);
    if((_S246 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S247 : vec4<f32> = min(max(_S239, vec4<f32>(_S246)), vec4<f32>(_S238));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    var _S248 : bool;
    if(((_S240.y) > 0.0f))
    {
        _S248 = ((_S240.z) > 0.0f);
    }
    else
    {
        _S248 = false;
    }
    var taper_1 : f32;
    if(_S248)
    {
        folded_outline_grad_0(_S234, _S235, _S236, _S237, _S247, _S240, false, false, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        var g_rim_0 : vec2<f32>;
        rounded_box_grad_0(_S234, _S237, _S247, &(d_rim_0), &(g_rim_0));
        var n_rim_0 : f32 = length(g_rim_0);
        var _S249 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S250 : vec2<f32>;
        if(_S249)
        {
            _S250 = g_rim_0 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S250 = _S244;
        }
        n_unit_1 = _S250;
        if(_S249)
        {
            taper_1 = 1.0f;
        }
        else
        {
            taper_1 = 0.0f;
        }
        has_grad_0 = taper_1;
    }
    var s_rim_0 : f32 = - d_rim_0;
    if((s_rim_0 >= _S246))
    {
        _S248 = true;
    }
    else
    {
        _S248 = (has_grad_0 <= 0.0f);
    }
    if(_S248)
    {
        return;
    }
    var k_5 : f32 = clamp(1.0f - s_rim_0 / _S246, 0.0f, 1.0f);
    if((k_5 <= 0.0f))
    {
        return;
    }
    var c_10 : f32 = clamp(_S245.w, 0.0f, 1.0f);
    var _S251 : f32 = k_5 * k_5;
    (*_S241) = vec2<f32>(- mix(_S251, _S251 * k_5, c_10)) * n_unit_1;
    var _S252 : vec4<f32> = materials_0[_S233].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S233].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S234, _S237, _S247, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S242) = (*_S241) * vec2<f32>(taper_1);
    (*_S243) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S252.y) * vec2<f32>((mix(k_5, _S251, 0.5f * c_10) * taper_1));
    return;
}

fn eval_studio_0( _S253 : u32,  _S254 : u32,  _S255 : Out_0,  _S256 : vec2<f32>,  _S257 : vec2<f32>,  _S258 : vec2<f32>) -> vec3<f32>
{
    var _S259 : f32 = materials_0[_S253].grade_0.w;
    if((_S259 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var elem_anchor_0 : bool = (((materials_0[_S253].meta_1.x) & (u32(2)))) != u32(0);
    var _S260 : bool;
    if((((instances_0[_S254].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S260 = !elem_anchor_0;
    }
    else
    {
        _S260 = false;
    }
    var g_4 : vec2<f32>;
    if(_S260)
    {
        var _S261 : f32 = instances_0[_S254].p2_0.x;
        var _S262 : f32 = _S258.x;
        var _S263 : f32 = instances_0[_S254].p2_0.y;
        var _S264 : f32 = _S258.y;
        g_4 = vec2<f32>(_S261 * _S262 - _S263 * _S264, _S263 * _S262 + _S261 * _S264);
    }
    else
    {
        g_4 = _S258;
    }
    var _S265 : f32 = g_4.x;
    var _S266 : f32 = g_4.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S265), abs(_S266))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_4, g_4);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S265 * inv_0, -2.0f * _S266 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S267 : f32 = clamp(2.0f * (_S256.y - _S257.y) / max(instances_0[_S254].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S256.x - _S257.x) / max(instances_0[_S254].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S267;
    }
    else
    {
        var _S268 : f32 = clamp(2.0f * _S255.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S255.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S268;
    }
    var _S269 : f32 = R_1.z;
    var out_rgb_2 : vec3<f32>;
    if((_S269 >= 0.0f))
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S269));
    }
    else
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S269));
    }
    var _S270 : f32 = clamp(materials_0[_S253].surface_0.y, 0.0f, 1.0f);
    var _S271 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_6 : u32 = u32(0);
    loop
    {
        if((k_6 < _S271))
        {
        }
        else
        {
            break;
        }
        var _S272 : u32 = k_6;
        var _S273 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S272];
        var _S274 : f32 = eval_softbox_vis_0(R_1, &(_S273), ax_1, ay_2, _S270);
        var out_rgb_3 : vec3<f32> = out_rgb_2 + vec3<f32>(_S274) * studio_0.lights_0.data_0[_S272].radiance_0.xyz;
        k_6 = k_6 + u32(1);
        out_rgb_2 = out_rgb_3;
    }
    return out_rgb_2 * vec3<f32>(_S259);
}

fn shade_studio_dielectric_0( _S275 : u32,  _S276 : u32,  _S277 : Out_0,  _S278 : vec2<f32>,  _S279 : vec2<f32>,  _S280 : vec2<f32>,  _S281 : vec3<f32>,  _S282 : f32,  _S283 : f32) -> vec4<f32>
{
    var cos_th_0 : f32;
    if(((max(abs(_S280.x), abs(_S280.y))) <= 9.99999986991104e+14f))
    {
        cos_th_0 = 1.0f / sqrt(1.0f + dot(_S280, _S280));
    }
    else
    {
        cos_th_0 = 0.0f;
    }
    var one_m_0 : f32 = 1.0f - cos_th_0;
    var one_m2_0 : f32 = one_m_0 * one_m_0;
    var _S284 : f32 = max(materials_0[_S275].surface_0.w, 1.0f);
    var f0_r_0 : f32 = (_S284 - 1.0f) / (_S284 + 1.0f);
    var f0_0 : f32 = f0_r_0 * f0_r_0;
    var f_d_0 : f32 = f0_0 + (1.0f - f0_0) * (one_m2_0 * one_m2_0 * one_m_0);
    var out_lin_0 : vec3<f32> = _S281 * vec3<f32>((1.0f - f_d_0)) + vec3<f32>(f_d_0) * eval_studio_0(_S275, _S276, _S277, _S278, _S279, _S280);
    var sa_0 : f32 = clamp(_S282 + (1.0f - _S282) * clamp(f_d_0, 0.0f, 1.0f), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S285 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S285) * _S285;
    }
    else
    {
        enc_0 = vec3<f32>(0.0f);
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S283 * sa_0)), vec3<f32>(0.0f), vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S286 : u32,  _S287 : u32,  _S288 : Out_0,  _S289 : vec2<f32>,  _S290 : vec2<f32>,  _S291 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S287].c0_0.w, 0.0f, 1.0f);
    var _S292 : vec4<u32> = materials_0[_S286].meta_1;
    var _S293 : bool;
    if((materials_0[_S286].meta_1.y) != u32(0))
    {
        _S293 = true;
    }
    else
    {
        _S293 = ((materials_0[_S286].depth_rim_0.z) <= 0.0f);
    }
    if(_S293)
    {
        _S293 = true;
    }
    else
    {
        _S293 = (op_0 <= 0.0f);
    }
    if(_S293)
    {
        _S293 = true;
    }
    else
    {
        if(((materials_0[_S286].rim_light_colour_0.w) <= 0.0f))
        {
            _S293 = ((materials_0[_S286].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S293 = false;
        }
    }
    if(_S293)
    {
        return vec4<f32>(0.0f);
    }
    var _S294 : vec4<f32> = instances_0[_S287].box_0;
    var _S295 : vec4<f32> = materials_0[_S286].depth_rim_0;
    var cov_0 : f32 = clamp(band_cover_0(- _S291, min(instances_0[_S287].box_0.z, instances_0[_S287].box_0.w), materials_0[_S286].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_0 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = (((_S292.x) & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S294.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S290;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S289;
    }
    else
    {
        d_dir_0 = _S288.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S295.w * 0.01745329238474369f;
    var _S296 : f32 = cos(rad_0);
    var _S297 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S296, _S297);
    var len_2 : f32 = abs(ref_size_0.x * _S296) + abs(ref_size_0.y * _S297);
    if((len_2 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_2);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_11 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S286].rim_light_colour_0, materials_0[_S286].rim_light_colour2_0, vec4<f32>(clamp(t_11 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S286].rim_light_colour2_0, materials_0[_S286].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S286].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_11 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_0 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S298 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S299 : Out_0 = Out_0( position_5, _S298.index_6, _S298.turned_5 );
    var _S300 : u32 = _S298.index_6;
    var _S301 : u32 = instances_0[_S300].meta_0.w;
    var _S302 : u32 = (_S301 >> (u32(8)));
    var _S303 : vec2<f32> = shape_pos_0(_S298.index_6, _S299);
    var _S304 : vec4<f32> = instances_0[_S300].box_0;
    var _S305 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S300].box_0.zw;
    var centre_8 : vec2<f32> = instances_0[_S300].box_0.xy + _S305;
    var _S306 : f32 = min(_S305.x, _S305.y);
    if(!(_S306 > 0.0f))
    {
        var _S307 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S307;
    }
    var r_true_0 : vec4<f32> = clamp(instances_0[_S300].radii_0, vec4<f32>(0.0f), vec4<f32>(_S306));
    var d_true_0 : f32;
    var _S308 : vec4<f32> = instances_0[_S300].c0_0;
    var _S309 : bool;
    if(((instances_0[_S300].c0_0.y) > 0.0f))
    {
        _S309 = ((_S308.z) > 0.0f);
    }
    else
    {
        _S309 = false;
    }
    var cover_5 : f32;
    if(_S309)
    {
        if((materials_0[_S302].meta_1.y) != u32(0))
        {
            d_true_0 = lens_outline_0(_S298.index_6, _S303);
            const _S310 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S311 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_5 : f32 = length(vec2<f32>(lens_outline_0(_S298.index_6, _S303 + _S310) - lens_outline_0(_S298.index_6, _S303 - _S310), lens_outline_0(_S298.index_6, _S303 + _S311) - lens_outline_0(_S298.index_6, _S303 - _S311)));
            if((n_5 > 0.0f))
            {
                cover_5 = d_true_0 / n_5;
            }
            else
            {
                cover_5 = d_true_0;
            }
            d_true_0 = cover_5;
        }
        else
        {
            var dummy_u_0 : vec2<f32>;
            var dummy_h_0 : f32;
            folded_outline_grad_0(_S303 - centre_8, centre_8, _S303, _S305, r_true_0, _S308, true, ((_S301 & (u32(32)))) != u32(0), &(d_true_0), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S312 : f32 = min(_S304.z, _S304.w);
        var _S313 : f32 = rounded_box_0(_S303 - centre_8, _S305, r_true_0);
        d_true_0 = _S313;
        cover_5 = clamp(span_over_0(min(- _S313, _S312 * 0.5f), 0.0f, _S312), 0.0f, 1.0f);
    }
    var cov_1 : f32 = cover_5 * clamp(_S308.w, 0.0f, 1.0f);
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S300].p0_0.x / 255.0f;
    var _S314 : f32 = materials_0[_S302].grade_0.w;
    if((_S314 > 0.0f))
    {
        _S309 = (materials_0[_S302].meta_1.y) == u32(0);
    }
    else
    {
        _S309 = false;
    }
    var surface_premul_0 : vec4<f32>;
    if(_S309)
    {
        var local_5 : vec2<f32> = _S303 - centre_8;
        var grad_rim_0 : vec2<f32> = vec2<f32>(0.0f);
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        if(((materials_0[_S302].optics_0.z) > 0.0f))
        {
            eval_material_rim_0(_S302, local_5, centre_8, _S303, _S305, _S306, r_true_0, _S308, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0));
        }
        var grad_normal_0 : vec2<f32> = grad_rim_0 + eval_dome_disp_0(materials_0[_S302].depth_rim_0.y, local_5, _S303.y, _S305, _S306, _S308);
        var _S315 : vec3<f32> = vec3<f32>(0.0f);
        var _S316 : vec3<f32> = vec3<f32>(1.0f);
        var base_lin_0 : vec3<f32> = mat_srgb_to_linear_0(clamp(materials_0[_S302].base_colour_0.xyz, _S315, _S316));
        var base_a_0 : f32 = clamp(materials_0[_S302].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32> = studio_diffuse_env_0(_S314);
        var body_a_0 : f32;
        var body_lin_0 : vec3<f32>;
        if(((_S301 & (u32(8)))) != u32(0))
        {
            var f_a_0 : f32 = (1.0f - clamp(materials_0[_S302].surface_0.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * mat_srgb_to_linear_0(clamp(materials_0[_S302].fallback_tail_0.xyz, _S315, _S316));
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_studio_dielectric_0(_S302, _S298.index_6, _S299, _S303, centre_8, grad_normal_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_1);
    }
    else
    {
        if(((_S301 & (u32(8)))) != u32(0))
        {
            surface_premul_0 = vec4<f32>(materials_0[_S302].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S302].base_colour_0;
        }
        var a_15 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_1;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_15), a_15);
    }
    var _S317 : vec4<f32> = eval_rim_light_0(_S302, _S298.index_6, _S299, _S303, centre_8, d_true_0);
    var _S318 : pixelOutput_4 = pixelOutput_4( _S317 + vec4<f32>((1.0f - _S317.w)) * surface_premul_0 );
    return _S318;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S319 : u32 = input_0.index_0;
    var _S320 : u32 = instances_0[_S319].meta_0.w;
    var _S321 : u32 = (_S320 >> (u32(8)));
    var p_9 : vec2<f32> = input_0.position_0.xy;
    var _S322 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S319].box_0.zw;
    var centre_9 : vec2<f32> = instances_0[_S319].box_0.xy + _S322;
    var _S323 : f32 = min(_S322.x, _S322.y);
    if(!(_S323 > 0.0f))
    {
        return 0.0f;
    }
    var d_12 : f32;
    if((materials_0[_S321].meta_1.y) != u32(0))
    {
        var _S324 : vec4<f32> = instances_0[_S319].c0_0;
        if(((instances_0[_S319].c0_0.y) > 0.0f))
        {
            d_12 = lens_outline_0(input_0.index_0, p_9);
            const _S325 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S326 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_6 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, p_9 + _S325) - lens_outline_0(input_0.index_0, p_9 - _S325), lens_outline_0(input_0.index_0, p_9 + _S326) - lens_outline_0(input_0.index_0, p_9 - _S326)));
            var _S327 : f32;
            if((n_6 > 0.0f))
            {
                _S327 = d_12 / n_6;
            }
            else
            {
                _S327 = d_12;
            }
            d_12 = _S327;
        }
        else
        {
            d_12 = rounded_box_0(p_9 - centre_9, _S322, instances_0[_S319].radii_0);
        }
        return clamp(0.5f - d_12, 0.0f, 1.0f) * _S324.w;
    }
    var local_6 : vec2<f32> = p_9 - centre_9;
    var r_true_1 : vec4<f32> = clamp(instances_0[_S319].radii_0, vec4<f32>(0.0f), vec4<f32>(_S323));
    var _S328 : vec4<f32> = instances_0[_S319].c0_0;
    var _S329 : bool;
    if(((instances_0[_S319].c0_0.y) > 0.0f))
    {
        _S329 = ((_S328.z) > 0.0f);
    }
    else
    {
        _S329 = false;
    }
    if(_S329)
    {
        var dummy_u_1 : vec2<f32>;
        var dummy_h_1 : f32;
        folded_outline_grad_0(local_6, centre_9, p_9, _S322, r_true_1, _S328, true, ((_S320 & (u32(32)))) != u32(0), &(d_12), &(dummy_u_1), &(dummy_h_1));
    }
    else
    {
        d_12 = rounded_box_0(local_6, _S322, r_true_1);
    }
    var cover_6 : f32 = clamp(0.5f - d_12, 0.0f, 1.0f) * clamp(_S328.w, 0.0f, 1.0f);
    var rim_a_1 : f32 = eval_rim_light_0(_S321, input_0.index_0, input_0, p_9, centre_9, d_12).w;
    return cover_6 + rim_a_1 - cover_6 * rim_a_1;
}

struct pixelOutput_5
{
    @location(0) output_5 : vec4<f32>,
};

struct pixelInput_5
{
    @interpolate(flat) @location(0) index_7 : u32,
    @location(1) turned_6 : vec2<f32>,
};

@fragment
fn material_glass_punch_main( _S330 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S331 : Out_0 = Out_0( position_6, _S330.index_7, _S330.turned_6 );
    var _S332 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S331)) );
    return _S332;
}

fn sample_material_backdrop_0( _S333 : u32,  _S334 : vec2<f32>,  _S335 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S333].meta_0.y + frame_0.lens_base_0);
    var _S336 : vec2<f32> = instances_0[_S333].p1_0.xy;
    var _S337 : vec2<f32> = instances_0[_S333].p1_0.zw;
    var _S338 : vec4<f32> = sample_page_0(slot_1, (_S334 - _S336) / _S337);
    var c_11 : vec4<f32>;
    if(((dot(_S335, _S335)) > 0.0f))
    {
        var s_11 : i32 = i32(1);
        c_11 = _S338;
        loop
        {
            if((s_11 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_12 : vec4<f32> = c_11 + sample_page_0(slot_1, (_S334 + _S335 * vec2<f32>((f32(s_11) / 7.0f)) - _S336) / _S337);
            s_11 = s_11 + i32(1);
            c_11 = c_12;
        }
        c_11 = c_11 / vec4<f32>(8.0f);
    }
    else
    {
        c_11 = _S338;
    }
    return c_11;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S339 : u32 = input_1.index_0;
    var _S340 : u32 = instances_0[_S339].meta_0.w;
    var _S341 : u32 = (_S340 >> (u32(8)));
    var p_10 : vec2<f32> = input_1.position_0.xy;
    var _S342 : vec4<f32> = instances_0[_S339].c0_0;
    var opacity_1 : f32 = instances_0[_S339].c0_0.w;
    var dither_1 : f32 = instances_0[_S339].p0_0.x;
    var _S343 : vec4<f32> = materials_0[_S341].grade_0;
    var vivid_1 : f32 = materials_0[_S341].grade_0.z;
    var _S344 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S339].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S339].box_0.xy + _S344;
    var _S345 : f32 = min(_S344.x, _S344.y);
    if(!(_S345 > 0.0f))
    {
        (*out_premul_0) = vec4<f32>(0.0f);
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S346 : vec4<u32> = materials_0[_S341].meta_1;
    var rim_active_1 : bool;
    var d_13 : f32;
    if((materials_0[_S341].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S341].optics_0.y;
        var band_1 : f32 = materials_0[_S341].optics_0.z;
        var scatter_1 : f32 = _S343.y;
        var rim_curve_1 : f32 = materials_0[_S341].optics_0.w;
        var _S347 : vec2<f32> = vec2<f32>(0.0f);
        if((band_1 > 0.0f))
        {
            if(reach_1 != 0.0f)
            {
                rim_active_1 = true;
            }
            else
            {
                rim_active_1 = scatter_1 != 0.0f;
            }
        }
        else
        {
            rim_active_1 = false;
        }
        var n_7 : f32;
        var g_5 : vec2<f32>;
        if(((_S342.y) > 0.0f))
        {
            var _S348 : f32 = lens_outline_0(input_1.index_0, p_10);
            const _S349 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S350 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_6 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, p_10 + _S349) - lens_outline_0(input_1.index_0, p_10 - _S349), lens_outline_0(input_1.index_0, p_10 + _S350) - lens_outline_0(input_1.index_0, p_10 - _S350));
            var n_8 : f32 = length(g_6);
            if((n_8 > 0.0f))
            {
                d_13 = _S348 / n_8;
            }
            else
            {
                d_13 = _S348;
            }
            n_7 = n_8;
            g_5 = g_6;
        }
        else
        {
            var _S351 : vec4<f32> = instances_0[_S339].radii_0;
            var d_14 : f32 = rounded_box_0(p_10 - centre_10, _S344, instances_0[_S339].radii_0);
            var _S352 : bool;
            if(rim_active_1)
            {
                _S352 = ((- d_14) < band_1);
            }
            else
            {
                _S352 = false;
            }
            if(_S352)
            {
                const _S353 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S354 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_7 : vec2<f32> = vec2<f32>(rounded_box_0(p_10 + _S353 - centre_10, _S344, _S351) - rounded_box_0(p_10 - _S353 - centre_10, _S344, _S351), rounded_box_0(p_10 + _S354 - centre_10, _S344, _S351) - rounded_box_0(p_10 - _S354 - centre_10, _S344, _S351));
                d_13 = length(g_7);
                g_5 = g_7;
            }
            else
            {
                d_13 = 0.0f;
                g_5 = _S347;
            }
            var _S355 : f32 = d_13;
            d_13 = d_14;
            n_7 = _S355;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_13) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        var q_6 : vec2<f32>;
        var smear_1 : vec2<f32>;
        if(rim_active_1)
        {
            var k_7 : f32 = clamp(1.0f - - d_13 / band_1, 0.0f, 1.0f);
            if((n_7 > 0.0f))
            {
                rim_active_1 = (k_7 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_7 : vec2<f32> = p_10 - centre_10;
                    var _S356 : f32 = local_7.x;
                    var r_corner_1 : f32;
                    if((_S356 < 0.0f))
                    {
                        if(((local_7.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S339].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S339].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_7.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S339].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S339].radii_0.z;
                        }
                    }
                    var _S357 : vec2<f32> = max(_S344 - vec2<f32>(min(r_corner_1, _S345)), _S347);
                    var _S358 : f32 = _S357.x;
                    var _S359 : f32 = _S357.y;
                    var edge_pos_1 : f32;
                    if((_S358 >= _S359))
                    {
                        if((_S358 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S356)) < _S358);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S356) / max(_S358, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S359 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_7.y)) < _S359);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_7.y) / max(_S359, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S360 : f32 = k_7 * k_7;
                    var _S361 : vec2<f32> = (vec2<f32>(0) - g_5) / vec2<f32>(n_7) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_7, _S360, 0.5f * rim_curve_1) * taper_2));
                    q_6 = p_10 + g_5 / vec2<f32>(n_7) * vec2<f32>(reach_1) * vec2<f32>((mix(_S360, _S360 * k_7, rim_curve_1) * taper_2));
                    smear_1 = _S361;
                }
                else
                {
                    var _S362 : vec2<f32> = vec2<f32>(k_7);
                    var _S363 : vec2<f32> = (vec2<f32>(0) - g_5) / vec2<f32>(n_7) * vec2<f32>(scatter_1) * _S362;
                    q_6 = p_10 + g_5 / vec2<f32>(n_7) * vec2<f32>(reach_1) * _S362 * _S362;
                    smear_1 = _S363;
                }
            }
            else
            {
                q_6 = p_10;
                smear_1 = _S347;
            }
        }
        else
        {
            q_6 = p_10;
            smear_1 = _S347;
        }
        var c_13 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_6, smear_1).xyz;
        var _S364 : vec3<f32> = vec3<f32>(dot(c_13, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_14 : vec3<f32> = mix(clamp(_S364 + (c_13 - _S364) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S341].tint_0.xyz, vec3<f32>(materials_0[_S341].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(p_10) - 0.5f) * dither_1 / 255.0f));
        var coverage_1 : f32 = clamp(0.5f - d_13, 0.0f, 1.0f) * opacity_1;
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_14 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_8 : vec2<f32> = p_10 - centre_10;
    var _S365 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S339].radii_0, _S365, vec4<f32>(_S345));
    var d_15 : f32;
    if(((_S342.y) > 0.0f))
    {
        rim_active_1 = ((_S342.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(local_8, centre_10, p_10, _S344, r_true_2, _S342, true, ((_S340 & (u32(32)))) != u32(0), &(d_15), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_15 = rounded_box_0(local_8, _S344, r_true_2);
    }
    var _S366 : f32 = _S343.w;
    var has_studio_0 : bool = (_S366 > 0.0f);
    var _S367 : vec2<f32> = vec2<f32>(0.0f);
    var grad_rim_1 : vec2<f32> = _S367;
    var disp_rim_0 : vec2<f32> = _S367;
    var smear_2 : vec2<f32> = _S367;
    var _S368 : f32 = materials_0[_S341].optics_0.y;
    if(_S368 != 0.0f)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = ((_S343.y) > 0.0f);
    }
    if(rim_active_1)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = has_studio_0;
    }
    if(rim_active_1)
    {
        eval_material_rim_0(_S341, local_8, centre_10, p_10, _S344, _S345, r_true_2, _S342, &(grad_rim_1), &(disp_rim_0), &(smear_2));
    }
    var _S369 : f32 = p_10.y;
    var cover_7 : f32 = clamp(0.5f - d_15, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    var _S370 : vec4<f32> = sample_material_backdrop_0(input_1.index_0, p_10 + vec2<f32>(_S368) * disp_rim_0 + eval_dome_disp_0((bitcast<f32>((_S346.z))), local_8, _S369, _S344, _S345, _S342), smear_2);
    var tra_0 : f32 = clamp(_S370.w, 0.0f, 1.0f);
    var tint_1 : vec4<f32> = clamp(materials_0[_S341].tint_0, _S365, vec4<f32>(1.0f));
    var ta_0 : f32 = tint_1.w;
    var is_exact_0 : bool = (((_S346.x) & (u32(1)))) != u32(0);
    var _S371 : vec4<f32> = materials_0[_S341].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(materials_0[_S341].surface_0.z, 0.0f, 1.0f)) * clamp(materials_0[_S341].base_colour_0.w, 0.0f, 1.0f);
    var noise_1 : f32 = (ig_dither_noise_0(p_10) - 0.5f) * dither_1 / 255.0f;
    if(is_exact_0)
    {
        rim_active_1 = !has_studio_0;
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        rim_active_1 = (f_a_1 <= 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    var srgb_0 : vec3<f32>;
    var surface_premul_1 : vec4<f32>;
    if(rim_active_1)
    {
        var _S372 : vec3<f32> = vec3<f32>(0.0f);
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S373 : vec3<f32> = vec3<f32>(tra_0);
            var _S374 : vec3<f32> = vec3<f32>(1.0f);
            var st_0 : vec3<f32> = clamp(_S370.xyz / _S373, _S372, _S374);
            var _S375 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S375 + (st_0 - _S375) * vec3<f32>((1.0f + vivid_1)), _S372, _S374) * _S373;
        }
        else
        {
            srgb_0 = _S372;
        }
        var _S376 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S376, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S376) + vec3<f32>((noise_1 * tra_1)), _S372, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
    }
    else
    {
        if(is_exact_0)
        {
            var _S377 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S378 : vec3<f32> = vec3<f32>(tra_0);
                var _S379 : vec3<f32> = vec3<f32>(1.0f);
                var st_1 : vec3<f32> = clamp(_S370.xyz / _S378, _S377, _S379);
                var _S380 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S380 + (st_1 - _S380) * vec3<f32>((1.0f + vivid_1)), _S377, _S379) * _S378;
            }
            else
            {
                srgb_0 = _S377;
            }
            var _S381 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S381);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S381, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S382 : vec3<f32> = vec3<f32>(tra_2);
                srgb_0 = mat_srgb_to_linear_0(srgb_1 / _S382) * _S382;
            }
            else
            {
                srgb_0 = _S377;
            }
            d_13 = tra_2;
        }
        else
        {
            var _S383 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S384 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = _S370.xyz / _S384;
                var _S385 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S385 + (st_2 - _S385) * vec3<f32>((1.0f + vivid_1)), _S383) * _S384;
            }
            else
            {
                srgb_0 = _S383;
            }
            var _S386 : f32 = 1.0f - ta_0;
            var _S387 : f32 = clamp(ta_0 + tra_0 * _S386, 0.0f, 1.0f);
            srgb_0 = mat_srgb_to_linear_0(tint_1.xyz) * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S386);
            d_13 = _S387;
        }
        var diff_env_1 : vec3<f32>;
        if(has_studio_0)
        {
            diff_env_1 = studio_diffuse_env_0(_S366);
        }
        else
        {
            diff_env_1 = vec3<f32>(1.0f);
        }
        if((f_a_1 > 0.0f))
        {
            diff_env_1 = mat_srgb_to_linear_0(clamp(_S371.xyz, vec3<f32>(0.0f), vec3<f32>(1.0f))) * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            diff_env_1 = vec3<f32>(0.0f);
        }
        var _S388 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = diff_env_1 + vec3<f32>(_S388) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S388 * d_13, 0.0f, 1.0f);
        if(has_studio_0)
        {
            surface_premul_1 = shade_studio_dielectric_0(_S341, input_1.index_0, input_1, p_10, centre_10, grad_rim_1 + eval_dome_disp_0(materials_0[_S341].depth_rim_0.y, local_8, _S369, _S344, _S345, _S342), body_lin_1, body_a_1, noise_1) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S389 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S389) * _S389;
            }
            else
            {
                enc_1 = vec3<f32>(0.0f);
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_1 * body_a_1)), vec3<f32>(0.0f), vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S390 : vec4<f32> = eval_rim_light_0(_S341, input_1.index_0, input_1, p_10, centre_10, d_15);
    var _S391 : f32 = _S390.w;
    (*out_premul_0) = _S390 + vec4<f32>((1.0f - _S391)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S391 - cover_7 * _S391;
    return;
}

struct pixelOutput_6
{
    @location(0) output_6 : vec4<f32>,
};

struct pixelInput_6
{
    @interpolate(flat) @location(0) index_8 : u32,
    @location(1) turned_7 : vec2<f32>,
};

@fragment
fn material_glass_main( _S392 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S393 : Out_0 = Out_0( position_7, _S392.index_8, _S392.turned_7 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S393, &(premul_0), &(cover_8));
    var _S394 : pixelOutput_6 = pixelOutput_6( premul_0 );
    return _S394;
}
