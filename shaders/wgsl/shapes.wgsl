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

fn folded_exterior_dist_glow_0( p_7 : vec2<f32>,  centre_7 : vec2<f32>,  half_size_7 : vec2<f32>,  radii_8 : vec4<f32>,  fold_info_7 : vec4<f32>) -> f32
{
    var run_s_1 : bool;
    var best_lo_d_2 : f32;
    var best_lo_y_2 : f32;
    var best_hi_d_2 : f32;
    var best_hi_y_2 : f32;
    var y_5 : f32;
    var _S184 : bool;
    var _S185 : bool;
    var bd_1 : f32;
    var ly_2 : f32;
    var ry_1 : f32;
    var _S186 : f32 = centre_7.y;
    var _S187 : f32 = half_size_7.y;
    var y_min_0 : f32 = _S186 - _S187;
    var y_max_0 : f32 = _S186 + _S187;
    if((y_max_0 < y_min_0))
    {
        return 1.0e+09f;
    }
    var crit_2 : array<f32, i32(21)>;
    folded_build_crit_0(p_7, y_min_0, y_max_0, centre_7, half_size_7, radii_8, fold_info_7, &(crit_2));
    var bound_0 : f32 = 1.0e+09f;
    var k_4 : i32 = i32(0);
    loop
    {
        if((k_4 < i32(21)))
        {
        }
        else
        {
            break;
        }
        var y_6 : f32 = crit_2[k_4];
        if(((crit_2[k_4]) >= y_min_0))
        {
            run_s_1 = (y_6 <= y_max_0);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            bound_0 = min(bound_0, folded_row_dist_0(p_7.x, p_7.y, y_6, centre_7, half_size_7, radii_8, fold_info_7));
        }
        k_4 = k_4 + i32(1);
    }
    var _S188 : bool = (bound_0 < 1.0e+08f);
    var lo_5 : f32;
    if(_S188)
    {
        lo_5 = max(y_min_0, p_7.y - bound_0);
    }
    else
    {
        lo_5 = y_min_0;
    }
    var hi_6 : f32;
    if(_S188)
    {
        hi_6 = min(y_max_0, p_7.y + bound_0);
    }
    else
    {
        hi_6 = y_max_0;
    }
    if((hi_6 < lo_5))
    {
        return bound_0;
    }
    var best_lo_d_3 : f32 = 1.0e+09f;
    var best_hi_d_3 : f32 = 1.0e+09f;
    var best_lo_y_3 : f32 = lo_5;
    var best_hi_y_3 : f32 = hi_6;
    k_4 = i32(0);
    loop
    {
        if((k_4 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_4 <= i32(24)))
        {
            y_5 = lo_5 + (hi_6 - lo_5) * (f32(k_4) / 24.0f);
        }
        else
        {
            y_5 = crit_2[k_4 - i32(25)];
        }
        if((y_5 >= lo_5))
        {
            run_s_1 = (y_5 <= hi_6);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            var d_11 : f32 = folded_row_dist_0(p_7.x, p_7.y, y_5, centre_7, half_size_7, radii_8, fold_info_7);
            var _S189 : f32 = fold_info_7.x;
            if((y_5 <= _S189))
            {
                _S184 = (d_11 < best_lo_d_3);
            }
            else
            {
                _S184 = false;
            }
            if(_S184)
            {
                best_lo_d_2 = d_11;
                best_lo_y_2 = y_5;
            }
            else
            {
                best_lo_d_2 = best_lo_d_3;
                best_lo_y_2 = best_lo_y_3;
            }
            if((y_5 >= _S189))
            {
                _S185 = (d_11 < best_hi_d_3);
            }
            else
            {
                _S185 = false;
            }
            if(_S185)
            {
                best_hi_d_2 = d_11;
                best_hi_y_2 = y_5;
            }
            else
            {
                best_hi_d_2 = best_hi_d_3;
                best_hi_y_2 = best_hi_y_3;
            }
            best_lo_d_3 = best_lo_d_2;
            best_hi_d_3 = best_hi_d_2;
            best_lo_y_3 = best_lo_y_2;
            best_hi_y_3 = best_hi_y_2;
        }
        k_4 = k_4 + i32(1);
    }
    var _S190 : f32 = min(bound_0, min(best_lo_d_3, best_hi_d_3));
    var _S191 : f32 = fold_info_7.z;
    if((_S191 < 1.00000000362749373e-15f))
    {
        run_s_1 = (_S187 > _S191);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((abs(p_7.y - fold_info_7.x)) < _S191);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((fold_info_7.x) >= lo_5);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((fold_info_7.x) <= hi_6);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        var _S192 : f32 = fold_info_7.x;
        var dx_2 : f32 = folded_row_dist_0(p_7.x, _S192, _S192, centre_7, half_size_7, radii_8, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_2 < 1.0e+08f))
        {
            best_lo_d_2 = min(_S190, length(vec2<f32>(dx_2, _S191 - abs(p_7.y - _S192))));
        }
        else
        {
            best_lo_d_2 = _S190;
        }
    }
    else
    {
        best_lo_d_2 = _S190;
    }
    best_lo_y_2 = lo_5;
    best_hi_d_2 = hi_6;
    best_hi_y_2 = lo_5;
    var right_hi_1 : f32 = hi_6;
    k_4 = i32(0);
    loop
    {
        if((k_4 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_4 <= i32(24)))
        {
            y_5 = lo_5 + (hi_6 - lo_5) * (f32(k_4) / 24.0f);
        }
        else
        {
            y_5 = crit_2[k_4 - i32(25)];
        }
        if((y_5 >= lo_5))
        {
            run_s_1 = (y_5 <= hi_6);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            if((y_5 < best_lo_y_3))
            {
                _S184 = (y_5 > best_lo_y_2);
            }
            else
            {
                _S184 = false;
            }
            if(_S184)
            {
                bound_0 = y_5;
            }
            else
            {
                bound_0 = best_lo_y_2;
            }
            if((y_5 > best_lo_y_3))
            {
                _S185 = (y_5 < best_hi_d_2);
            }
            else
            {
                _S185 = false;
            }
            if(_S185)
            {
                bd_1 = y_5;
            }
            else
            {
                bd_1 = best_hi_d_2;
            }
            var _S193 : bool;
            if((y_5 < best_hi_y_3))
            {
                _S193 = (y_5 > best_hi_y_2);
            }
            else
            {
                _S193 = false;
            }
            if(_S193)
            {
                ly_2 = y_5;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            var _S194 : bool;
            if((y_5 > best_hi_y_3))
            {
                _S194 = (y_5 < right_hi_1);
            }
            else
            {
                _S194 = false;
            }
            if(_S194)
            {
                ry_1 = y_5;
            }
            else
            {
                ry_1 = right_hi_1;
            }
            best_lo_y_2 = bound_0;
            best_hi_d_2 = bd_1;
            best_hi_y_2 = ly_2;
            right_hi_1 = ry_1;
        }
        k_4 = k_4 + i32(1);
    }
    var s_9 : i32 = i32(0);
    loop
    {
        if((s_9 < i32(2)))
        {
        }
        else
        {
            break;
        }
        var _S195 : bool = s_9 == i32(0);
        if(_S195)
        {
            run_s_1 = (best_lo_d_3 < 1.0e+08f);
        }
        else
        {
            if((best_hi_d_3 < 1.0e+08f))
            {
                run_s_1 = best_hi_y_3 != best_lo_y_3;
            }
            else
            {
                run_s_1 = false;
            }
        }
        if(run_s_1)
        {
            if(_S195)
            {
                y_5 = best_lo_y_3;
            }
            else
            {
                y_5 = best_hi_y_3;
            }
            if(_S195)
            {
                bd_1 = best_lo_d_3;
            }
            else
            {
                bd_1 = best_hi_d_3;
            }
            if(_S195)
            {
                ly_2 = best_lo_y_2;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            if(_S195)
            {
                ry_1 = best_hi_d_2;
            }
            else
            {
                ry_1 = right_hi_1;
            }
            best_lo_d_2 = min(best_lo_d_2, folded_refine_around_0(y_5, bd_1, ly_2, ry_1, p_7, centre_7, half_size_7, radii_8, fold_info_7));
        }
        s_9 = s_9 + i32(1);
    }
    return best_lo_d_2;
}

fn folded_outline_grad_0( local_2 : vec2<f32>,  centre_8 : vec2<f32>,  p_8 : vec2<f32>,  half_size_8 : vec2<f32>,  radii_9 : vec4<f32>,  fold_info_8 : vec4<f32>,  exterior_mode_0 : i32,  fold_empty_0 : bool,  out_d_1 : ptr<function, f32>,  out_unit_0 : ptr<function, vec2<f32>>,  out_has_grad_0 : ptr<function, f32>)
{
    var d_box_0 : f32;
    var g_3 : vec2<f32>;
    rounded_box_grad_0(local_2, half_size_8, radii_9, &(d_box_0), &(g_3));
    var d_fold_0 : f32 = d_box_0;
    var _S196 : bool = (d_box_0 > 0.0f);
    var _S197 : f32 = fold_info_8.y;
    var has_fold_0 : bool;
    if((_S197 > 0.0f))
    {
        has_fold_0 = ((fold_info_8.z) > 0.0f);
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
        var _S198 : f32 = p_8.y;
        if(dd_fold_safe_0(_S198, fold_info_8))
        {
            var w_0 : vec2<f32>;
            var w1_0 : vec2<f32>;
            var omt2_1 : vec2<f32>;
            var abs_t_0 : f32;
            var sgn_0 : f32;
            var _S199 : bool = dd_fold_eval_0(_S198, fold_info_8, &(w_0), &(w1_0), &(omt2_1), &(abs_t_0), &(sgn_0));
            if(_S199)
            {
                if(((abs(d_box_0)) < 9.99999961690316245e+35f))
                {
                    var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), w_0);
                    var _S200 : f32 = d_fold_dd_0.x;
                    d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                    d_fold_1 = _S200;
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
                    var q_4 : f32 = w1_0.x / fold_info_8.z * (4.0f * abs_t_0);
                    var _S201 : bool = !(q_4 < 9.9999998430674944e+17f);
                    if(_S201)
                    {
                        huge_sign_0 = - sgn_0;
                    }
                    else
                    {
                        g_3[i32(1)] = g_3[i32(1)] + - sgn_0 * q_4;
                        huge_sign_0 = 0.0f;
                    }
                    huge_gy_0 = _S201;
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
                d_fold_pos_0 = _S196;
                d_fold_1 = d_fold_0;
            }
        }
        else
        {
            var df_2 : f32 = _S198 - fold_info_8.x;
            var _S202 : f32 = fold_info_8.z;
            if(((abs(df_2)) < _S202))
            {
                var t_8 : f32 = df_2 / _S202;
                var omt2_2 : f32 = 1.0f - t_8 * t_8;
                var w1_1 : f32 = _S197 * omt2_2;
                var d_fold_3 : f32 = d_fold_0 + w1_1 * omt2_2;
                var _S203 : bool = (d_fold_3 > 0.0f);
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
                    var q_5 : f32 = w1_1 / _S202 * (4.0f * abs(t_8));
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
                d_fold_pos_0 = _S203;
                d_fold_1 = d_fold_3;
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S196;
                d_fold_1 = d_fold_0;
            }
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S196;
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
        var _S204 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S204;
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
        if(exterior_mode_0 == i32(0))
        {
            has_fold_0 = true;
        }
        else
        {
            has_fold_0 = fold_empty_0;
        }
        if(has_fold_0)
        {
            has_fold_0 = true;
        }
        else
        {
            if(exterior_mode_0 == i32(1))
            {
                has_fold_0 = (d_box_0 >= 0.5f);
            }
            else
            {
                has_fold_0 = false;
            }
        }
        if(has_fold_0)
        {
            (*out_d_1) = max(d_norm_0, d_box_0);
        }
        else
        {
            if(exterior_mode_0 == i32(1))
            {
                var d_ext_0 : f32 = folded_exterior_dist_aa_0(p_8, centre_8, half_size_8, radii_9, fold_info_8);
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
            else
            {
                var d_ext_1 : f32 = folded_exterior_dist_glow_0(p_8, centre_8, half_size_8, radii_9, fold_info_8);
                if((d_ext_1 < 1.0e+08f))
                {
                    huge_sign_0 = d_ext_1;
                }
                else
                {
                    huge_sign_0 = max(d_norm_0, d_box_0);
                }
                (*out_d_1) = huge_sign_0;
            }
        }
    }
    else
    {
        (*out_d_1) = d_norm_0;
    }
    return;
}

fn ig_dither_noise_0( p_9 : vec2<f32>) -> f32
{
    return fract(52.982917785644531f * fract(dot(floor(p_9), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f))));
}

fn smooth_box_grad_0( local_3 : vec2<f32>,  half_size_9 : vec2<f32>,  r_true_0 : vec4<f32>,  r_opt_0 : vec4<f32>,  band_eff_0 : f32,  mitred_0 : bool,  out_d_2 : ptr<function, f32>,  out_g_1 : ptr<function, vec2<f32>>,  out_smooth_0 : ptr<function, bool>,  out_q_0 : ptr<function, vec2<f32>>,  out_u_0 : ptr<function, f32>,  out_p_0 : ptr<function, f32>)
{
    var _S205 : bool = ((local_3.x) < 0.0f);
    var r_q_true_0 : f32;
    if(_S205)
    {
        if(((local_3.y) < 0.0f))
        {
            r_q_true_0 = r_true_0.x;
        }
        else
        {
            r_q_true_0 = r_true_0.w;
        }
    }
    else
    {
        if(((local_3.y) < 0.0f))
        {
            r_q_true_0 = r_true_0.y;
        }
        else
        {
            r_q_true_0 = r_true_0.z;
        }
    }
    var r_q_opt_0 : f32;
    if(_S205)
    {
        if(((local_3.y) < 0.0f))
        {
            r_q_opt_0 = r_opt_0.x;
        }
        else
        {
            r_q_opt_0 = r_opt_0.w;
        }
    }
    else
    {
        if(((local_3.y) < 0.0f))
        {
            r_q_opt_0 = r_opt_0.y;
        }
        else
        {
            r_q_opt_0 = r_opt_0.z;
        }
    }
    var r_use_0 : f32;
    if(mitred_0)
    {
        r_use_0 = r_q_true_0;
    }
    else
    {
        r_use_0 = r_q_opt_0;
    }
    if(_S205)
    {
        r_q_opt_0 = -1.0f;
    }
    else
    {
        r_q_opt_0 = 1.0f;
    }
    var _S206 : f32;
    if(((local_3.y) < 0.0f))
    {
        _S206 = -1.0f;
    }
    else
    {
        _S206 = 1.0f;
    }
    var s_10 : vec2<f32> = vec2<f32>(r_q_opt_0, _S206);
    var q_6 : vec2<f32> = abs(local_3) - half_size_9 + vec2<f32>(r_use_0);
    (*out_smooth_0) = false;
    (*out_q_0) = q_6;
    (*out_u_0) = 1.0f;
    (*out_p_0) = 2.0f;
    var _S207 : f32 = q_6.x;
    var _S208 : bool;
    if((_S207 > 0.0f))
    {
        _S208 = ((q_6.y) > 0.0f);
    }
    else
    {
        _S208 = false;
    }
    if(_S208)
    {
        if(!mitred_0)
        {
            _S208 = (r_q_true_0 < band_eff_0);
        }
        else
        {
            _S208 = false;
        }
        if(_S208)
        {
            var u_2 : f32 = clamp(r_q_true_0 / band_eff_0, 0.0f, 1.0f);
            var p_10 : f32 = 4.0f - 2.0f * u_2;
            var _S209 : f32 = q_6.y;
            var _S210 : f32 = max(_S207, _S209);
            var rx_0 : f32 = _S207 / _S210;
            var ry_2 : f32 = _S209 / _S210;
            var rxp_0 : f32;
            if((rx_0 > 0.0f))
            {
                rxp_0 = pow(rx_0, p_10);
            }
            else
            {
                rxp_0 = 0.0f;
            }
            var ryp_0 : f32;
            if((ry_2 > 0.0f))
            {
                ryp_0 = pow(ry_2, p_10);
            }
            else
            {
                ryp_0 = 0.0f;
            }
            var norm_s_0 : f32 = pow(rxp_0 + ryp_0, 1.0f / p_10);
            (*out_d_2) = _S210 * norm_s_0 - r_use_0;
            var ux_0 : f32 = rx_0 / norm_s_0;
            var uy_0 : f32 = ry_2 / norm_s_0;
            if((ux_0 > 0.0f))
            {
                r_q_true_0 = pow(ux_0, p_10 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            var _S211 : f32 = r_q_opt_0 * r_q_true_0;
            if((uy_0 > 0.0f))
            {
                r_q_true_0 = pow(uy_0, p_10 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            (*out_g_1) = vec2<f32>(_S211, _S206 * r_q_true_0);
            (*out_smooth_0) = true;
            (*out_u_0) = u_2;
            (*out_p_0) = p_10;
        }
        else
        {
            var len_1 : f32 = length(q_6);
            (*out_d_2) = len_1 - r_use_0;
            var _S212 : vec2<f32>;
            if((len_1 > 1.00000001168609742e-07f))
            {
                _S212 = s_10 * (q_6 / vec2<f32>(len_1));
            }
            else
            {
                _S212 = s_10 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_1) = _S212;
        }
    }
    else
    {
        var _S213 : f32 = q_6.y;
        if((_S207 > _S213))
        {
            (*out_d_2) = _S207 - r_use_0;
            (*out_g_1) = vec2<f32>(r_q_opt_0, 0.0f);
        }
        else
        {
            if((_S213 > _S207))
            {
                (*out_d_2) = _S213 - r_use_0;
                (*out_g_1) = vec2<f32>(0.0f, _S206);
            }
            else
            {
                (*out_d_2) = _S207 - r_use_0;
                (*out_g_1) = s_10 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn apply_fold_rim_0( d_box_1 : f32,  g_box_0 : vec2<f32>,  py_2 : f32,  fold_info_9 : vec4<f32>,  out_d_3 : ptr<function, f32>,  out_unit_1 : ptr<function, vec2<f32>>,  out_has_grad_1 : ptr<function, f32>)
{
    var g_4 : vec2<f32> = g_box_0;
    var _S214 : bool = (d_box_1 > 0.0f);
    var huge_gy_1 : bool;
    var d_fold_pos_1 : bool;
    var huge_sign_1 : f32;
    var d_fold_4 : f32;
    if(dd_fold_safe_0(py_2, fold_info_9))
    {
        var w_1 : vec2<f32>;
        var w1_2 : vec2<f32>;
        var omt2_3 : vec2<f32>;
        var abs_t_1 : f32;
        var sgn_1 : f32;
        var _S215 : bool = dd_fold_eval_0(py_2, fold_info_9, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
        if(_S215)
        {
            if(((abs(d_box_1)) < 9.99999961690316245e+35f))
            {
                var d_fold_dd_1 : vec2<f32> = dd_add_0(dd_from_0(d_box_1), w_1);
                var _S216 : f32 = d_fold_dd_1.x;
                d_fold_pos_1 = dd_gt_zero_0(d_fold_dd_1);
                d_fold_4 = _S216;
            }
            else
            {
                var d_fold_5 : f32 = d_box_1 + w_1.x;
                d_fold_pos_1 = (d_fold_5 > 0.0f);
                d_fold_4 = d_fold_5;
            }
            if((abs_t_1 > 0.0f))
            {
                huge_gy_1 = ((w1_2.x) > 0.0f);
            }
            else
            {
                huge_gy_1 = false;
            }
            if(huge_gy_1)
            {
                var q_7 : f32 = w1_2.x / fold_info_9.z * (4.0f * abs_t_1);
                var _S217 : bool = !(q_7 < 9.9999998430674944e+17f);
                if(_S217)
                {
                    huge_sign_1 = - sgn_1;
                }
                else
                {
                    g_4[i32(1)] = g_4[i32(1)] + - sgn_1 * q_7;
                    huge_sign_1 = 0.0f;
                }
                huge_gy_1 = _S217;
            }
            else
            {
                huge_gy_1 = false;
                huge_sign_1 = 0.0f;
            }
        }
        else
        {
            huge_gy_1 = false;
            huge_sign_1 = 0.0f;
            d_fold_pos_1 = _S214;
            d_fold_4 = d_box_1;
        }
    }
    else
    {
        var df_3 : f32 = py_2 - fold_info_9.x;
        var _S218 : f32 = fold_info_9.z;
        if(((abs(df_3)) < _S218))
        {
            var t_9 : f32 = df_3 / _S218;
            var omt2_4 : f32 = 1.0f - t_9 * t_9;
            var w1_3 : f32 = fold_info_9.y * omt2_4;
            var d_fold_6 : f32 = d_box_1 + w1_3 * omt2_4;
            var _S219 : bool = (d_fold_6 > 0.0f);
            if(t_9 != 0.0f)
            {
                huge_gy_1 = (w1_3 > 0.0f);
            }
            else
            {
                huge_gy_1 = false;
            }
            if(huge_gy_1)
            {
                var q_8 : f32 = w1_3 / _S218 * (4.0f * abs(t_9));
                if(!(q_8 < 9.9999998430674944e+17f))
                {
                    if((t_9 > 0.0f))
                    {
                        huge_sign_1 = -1.0f;
                    }
                    else
                    {
                        huge_sign_1 = 1.0f;
                    }
                    huge_gy_1 = true;
                }
                else
                {
                    if((t_9 > 0.0f))
                    {
                        huge_sign_1 = -1.0f;
                    }
                    else
                    {
                        huge_sign_1 = 1.0f;
                    }
                    g_4[i32(1)] = g_4[i32(1)] + huge_sign_1 * q_8;
                    huge_gy_1 = false;
                    huge_sign_1 = 0.0f;
                }
            }
            else
            {
                huge_gy_1 = false;
                huge_sign_1 = 0.0f;
            }
            d_fold_pos_1 = _S219;
            d_fold_4 = d_fold_6;
        }
        else
        {
            huge_gy_1 = false;
            huge_sign_1 = 0.0f;
            d_fold_pos_1 = _S214;
            d_fold_4 = d_box_1;
        }
    }
    (*out_unit_1) = vec2<f32>(0.0f);
    (*out_has_grad_1) = 0.0f;
    var d_norm_1 : f32;
    if(huge_gy_1)
    {
        (*out_unit_1) = vec2<f32>(0.0f, huge_sign_1);
        (*out_has_grad_1) = 1.0f;
        d_norm_1 = 0.0f;
    }
    else
    {
        var n_3 : f32 = length(g_4);
        var _S220 : f32 = d_fold_4 / max(n_3, 1.0f);
        if((n_3 > 1.00000001168609742e-07f))
        {
            (*out_unit_1) = g_4 / vec2<f32>(n_3);
            (*out_has_grad_1) = 1.0f;
        }
        d_norm_1 = _S220;
    }
    if(d_fold_pos_1)
    {
        huge_sign_1 = max(d_norm_1, d_box_1);
    }
    else
    {
        huge_sign_1 = d_norm_1;
    }
    (*out_d_3) = huge_sign_1;
    return;
}

fn smoothstep01_0( x_1 : f32) -> f32
{
    var t_10 : f32 = clamp(x_1, 0.0f, 1.0f);
    return t_10 * t_10 * (3.0f - 2.0f * t_10);
}

fn rim_h_prof_0( k_5 : f32,  c_6 : f32,  b_9 : f32) -> f32
{
    var k3_0 : f32 = k_5 * k_5 * k_5;
    return b_9 * ((1.0f - c_6) * (1.0f - k3_0) / 3.0f + c_6 * (1.0f - k3_0 * k_5) / 4.0f);
}

fn side_edge_pos_0( coord_0 : f32,  lo_6 : f32,  hi_7 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_7 - lo_6);
    var _S221 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S221 = true;
    }
    else
    {
        _S221 = (coord_0 <= lo_6);
    }
    if(_S221)
    {
        _S221 = true;
    }
    else
    {
        _S221 = (coord_0 >= hi_7);
    }
    if(_S221)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_6 + hi_7)) / half_span_0, 0.0f, 1.0f);
}

fn continuous_edge_taper_0( local_4 : vec2<f32>,  half_size_10 : vec2<f32>,  r_5 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S222 : f32 = local_4.x;
    var _S223 : f32 = half_size_10.x;
    var _S224 : f32 = - _S223;
    var _S225 : f32 = r_5.x;
    var _S226 : f32 = r_5.y;
    var _S227 : f32 = r_5.w;
    var _S228 : f32 = r_5.z;
    var _S229 : f32 = local_4.y;
    var _S230 : f32 = half_size_10.y;
    var _S231 : f32 = - _S230;
    var _S232 : f32 = n_unit_0.y;
    var _S233 : f32 = max(- _S232, 0.0f);
    var _S234 : f32 = max(_S232, 0.0f);
    var _S235 : f32 = n_unit_0.x;
    var _S236 : f32 = max(- _S235, 0.0f);
    var _S237 : f32 = max(_S235, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S233 * _S233 * smoothstep01_0(side_edge_pos_0(_S222, _S224 + _S225, _S223 - _S226)) + _S234 * _S234 * smoothstep01_0(side_edge_pos_0(_S222, _S224 + _S227, _S223 - _S228)) + _S236 * _S236 * smoothstep01_0(side_edge_pos_0(_S229, _S231 + _S225, _S230 - _S227)) + _S237 * _S237 * smoothstep01_0(side_edge_pos_0(_S229, _S231 + _S226, _S230 - _S228)), 0.0f, 1.0f);
}

fn eval_dome_terms_0( local_5 : vec2<f32>,  py_3 : f32,  half_size_11 : vec2<f32>,  rho0_0 : f32,  fold_info_10 : vec4<f32>,  out_n_0 : ptr<function, vec2<f32>>,  out_dm_0 : ptr<function, f32>,  out_has_fold_t_0 : ptr<function, bool>,  out_fold_num_0 : ptr<function, f32>) -> bool
{
    (*out_n_0) = vec2<f32>(0.0f);
    (*out_dm_0) = 0.0f;
    (*out_has_fold_t_0) = false;
    (*out_fold_num_0) = 0.0f;
    if(!(rho0_0 > 0.0f))
    {
        return false;
    }
    var d_12 : vec2<f32> = local_5;
    var _S238 : f32 = half_size_11.x;
    var _S239 : f32 = half_size_11.y;
    if((_S238 >= _S239))
    {
        var half_spine_0 : f32 = _S238 - _S239;
        d_12[i32(0)] = d_12[i32(0)] - clamp(d_12.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S239 - _S238;
        d_12[i32(1)] = d_12[i32(1)] - clamp(d_12.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_12 / vec2<f32>(rho0_0);
    var u_3 : f32 = dot(n_4, n_4);
    var _S240 : f32 = fold_info_10.y;
    var _S241 : bool;
    if((_S240 > 0.0f))
    {
        _S241 = ((fold_info_10.z) > 0.0f);
    }
    else
    {
        _S241 = false;
    }
    var u_4 : f32;
    if(_S241)
    {
        var wr_0 : f32 = clamp(_S240 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_3, fold_info_10))
        {
            var w_2 : vec2<f32>;
            var w1_4 : vec2<f32>;
            var omt2_5 : vec2<f32>;
            var abs_t_2 : f32;
            var sgn_2 : f32;
            var _S242 : bool = dd_fold_eval_0(py_3, fold_info_10, &(w_2), &(w1_4), &(omt2_5), &(abs_t_2), &(sgn_2));
            if(_S242)
            {
                var u_5 : f32 = u_3 + alpha_0 * (omt2_5.x * omt2_5.x);
                (*out_fold_num_0) = alpha_0 * (-4.0f * sgn_2 * abs_t_2 * omt2_5.x);
                (*out_has_fold_t_0) = true;
                u_4 = u_5;
            }
            else
            {
                u_4 = u_3;
            }
        }
        else
        {
            var df_4 : f32 = py_3 - fold_info_10.x;
            var _S243 : f32 = fold_info_10.z;
            if(((abs(df_4)) < _S243))
            {
                var t_11 : f32 = df_4 / _S243;
                var omt2_6 : f32 = 1.0f - t_11 * t_11;
                var u_6 : f32 = u_3 + alpha_0 * omt2_6 * omt2_6;
                (*out_fold_num_0) = alpha_0 * (-4.0f * t_11 * omt2_6);
                (*out_has_fold_t_0) = true;
                u_4 = u_6;
            }
            else
            {
                u_4 = u_3;
            }
        }
    }
    else
    {
        u_4 = u_3;
    }
    var _S244 : f32 = max(1.0f - u_4, 0.0f);
    if((_S244 <= 0.0f))
    {
        return false;
    }
    (*out_n_0) = n_4;
    (*out_dm_0) = _S244;
    return true;
}

fn eval_dome_normal_0( bulge_0 : f32,  local_6 : vec2<f32>,  py_4 : f32,  half_size_12 : vec2<f32>,  rho0_1 : f32,  fold_info_11 : vec4<f32>) -> vec2<f32>
{
    var n_5 : vec2<f32>;
    var dm_0 : f32;
    var has_fold_t_0 : bool;
    var fold_num_0 : f32;
    var safe_rs_0 : bool;
    if(bulge_0 == 0.0f)
    {
        safe_rs_0 = true;
    }
    else
    {
        var _S245 : bool = eval_dome_terms_0(local_6, py_4, half_size_12, rho0_1, fold_info_11, &(n_5), &(dm_0), &(has_fold_t_0), &(fold_num_0));
        safe_rs_0 = !_S245;
    }
    if(safe_rs_0)
    {
        return vec2<f32>(0.0f);
    }
    var bd_2 : f32 = bulge_0 * dm_0;
    var abd_0 : f32 = abs(bd_2);
    if(!(abd_0 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var v_1 : vec2<f32> = vec2<f32>(2.0f) * n_5;
    if(has_fold_t_0)
    {
        safe_rs_0 = fold_num_0 != 0.0f;
    }
    else
    {
        safe_rs_0 = false;
    }
    var sgn_3 : f32;
    if(safe_rs_0)
    {
        var span_1 : f32 = fold_info_11.z;
        if((span_1 >= 1.0e+09f))
        {
            safe_rs_0 = true;
        }
        else
        {
            safe_rs_0 = (rho0_1 < (1.00000001504746622e+29f * span_1));
        }
        if(!safe_rs_0)
        {
            if((bd_2 > 0.0f) == (fold_num_0 > 0.0f))
            {
                sgn_3 = -1.0f;
            }
            else
            {
                sgn_3 = 1.0f;
            }
            if((abd_0 >= 1.0000000272564224e+16f))
            {
                safe_rs_0 = true;
            }
            else
            {
                safe_rs_0 = ((abd_0 * abs(fold_num_0)) >= 9.99999982451670044e-14f);
            }
            if(safe_rs_0)
            {
                return vec2<f32>(0.0f, sgn_3 * 1.0000000272564224e+16f);
            }
            var gy_num_0 : f32 = -2.0f * (bd_2 * fold_num_0);
            if(!(rho0_1 < 9.99999986991104e+14f))
            {
                safe_rs_0 = true;
            }
            else
            {
                safe_rs_0 = !((abs(gy_num_0)) < (1.0000000272564224e+16f * span_1));
            }
            if(safe_rs_0)
            {
                return vec2<f32>(0.0f, sgn_3 * 1.0000000272564224e+16f);
            }
            var gx_0 : f32 = -4.0f * (bd_2 * n_5.x);
            var gy_0 : f32 = -4.0f * (bd_2 * n_5.y) + gy_num_0 / span_1 * rho0_1;
            var _S246 : f32 = max(abs(gx_0), abs(gy_0));
            if((_S246 >= 1.0000000272564224e+16f))
            {
                return vec2<f32>(gx_0, gy_0) * vec2<f32>((1.0000000272564224e+16f / _S246));
            }
            return vec2<f32>(gx_0, gy_0);
        }
        v_1[i32(1)] = v_1[i32(1)] + rho0_1 / span_1 * fold_num_0;
    }
    var _S247 : f32 = max(abs(v_1.x), abs(v_1.y));
    if(!(_S247 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    if((_S247 >= 1.0f))
    {
        safe_rs_0 = (abd_0 >= (5.000000136282112e+15f / _S247));
    }
    else
    {
        if((abd_0 >= 5.000000136282112e+15f))
        {
            safe_rs_0 = ((abd_0 * _S247) >= 5.000000136282112e+15f);
        }
        else
        {
            safe_rs_0 = false;
        }
    }
    if(safe_rs_0)
    {
        if((bd_2 > 0.0f))
        {
            sgn_3 = -1.0f;
        }
        else
        {
            sgn_3 = 1.0f;
        }
        return v_1 / vec2<f32>(_S247) * vec2<f32>((sgn_3 * 1.0000000272564224e+16f));
    }
    var _S248 : vec2<f32>;
    if((abd_0 >= 1.00000001504746622e+30f))
    {
        _S248 = vec2<f32>(-2.0f) * (vec2<f32>(bd_2) * v_1);
    }
    else
    {
        _S248 = vec2<f32>((-2.0f * bd_2)) * v_1;
    }
    return _S248;
}

fn mat_srgb_to_linear_ch_0( c_7 : f32) -> f32
{
    var x_2 : f32 = clamp(c_7, 0.0f, 1.0f);
    var _S249 : f32;
    if((x_2 <= 0.040449999272823334f))
    {
        _S249 = x_2 / 12.920000076293945f;
    }
    else
    {
        _S249 = pow((x_2 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S249;
}

fn mat_srgb_to_linear_0( c_8 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_8.x), mat_srgb_to_linear_ch_0(c_8.y), mat_srgb_to_linear_ch_0(c_8.z));
}

fn mat_norm3_0( v_2 : vec3<f32>) -> vec3<f32>
{
    var _S250 : f32 = max(max(abs(v_2.x), abs(v_2.y)), abs(v_2.z));
    var _S251 : vec3<f32>;
    if((_S250 > 9.99999986991104e+14f))
    {
        _S251 = v_2 / vec3<f32>(_S250);
    }
    else
    {
        _S251 = v_2;
    }
    var len_2 : f32 = length(_S251);
    if((len_2 > 1.00000001168609742e-07f))
    {
        _S251 = _S251 / vec3<f32>(len_2);
    }
    else
    {
        _S251 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S251;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    if((studio_gain_0 <= 0.0f))
    {
        return vec3<f32>(1.0f);
    }
    var _S252 : vec3<f32> = vec3<f32>(0.5f) * (studio_0.ambient_zenith_0.xyz + studio_0.ambient_horizon_0.xyz);
    var _S253 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_6 : u32 = u32(0);
    var out_rgb_0 : vec3<f32> = _S252;
    loop
    {
        if((k_6 < _S253))
        {
        }
        else
        {
            break;
        }
        var out_rgb_1 : vec3<f32> = out_rgb_0 + studio_0.lights_0.data_0[k_6].radiance_0.xyz * vec3<f32>((max(mat_norm3_0(studio_0.lights_0.data_0[k_6].dir_hx_0.xyz).z, 0.0f) * clamp(4.0f * studio_0.lights_0.data_0[k_6].dir_hx_0.w * studio_0.lights_0.data_0[k_6].right_hy_0.w / 3.1415927410125732f, 0.0f, 1.0f)));
        k_6 = k_6 + u32(1);
        out_rgb_0 = out_rgb_1;
    }
    return out_rgb_0 * vec3<f32>(studio_gain_0);
}

fn eval_dome_height_0( bulge_1 : f32,  local_7 : vec2<f32>,  py_5 : f32,  half_size_13 : vec2<f32>,  rho0_2 : f32,  fold_info_12 : vec4<f32>) -> f32
{
    var n_6 : vec2<f32>;
    var dm_1 : f32;
    var has_fold_t_1 : bool;
    var fold_num_1 : f32;
    var _S254 : bool;
    if(bulge_1 == 0.0f)
    {
        _S254 = true;
    }
    else
    {
        var _S255 : bool = eval_dome_terms_0(local_7, py_5, half_size_13, rho0_2, fold_info_12, &(n_6), &(dm_1), &(has_fold_t_1), &(fold_num_1));
        _S254 = !_S255;
    }
    if(_S254)
    {
        return 0.0f;
    }
    var h_0 : f32 = bulge_1 * dm_1 * (rho0_2 * dm_1);
    var _S256 : f32;
    if(((abs(h_0)) < 3.39999995214436425e+38f))
    {
        _S256 = h_0;
    }
    else
    {
        _S256 = 0.0f;
    }
    return _S256;
}

fn duff_onb_0( n_7 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S257 : f32 = n_7.z;
    var s_11 : f32;
    if((_S257 >= 0.0f))
    {
        s_11 = 1.0f;
    }
    else
    {
        s_11 = -1.0f;
    }
    var a_14 : f32 = -1.0f / (s_11 + _S257);
    var _S258 : f32 = n_7.x;
    var _S259 : f32 = n_7.y;
    var b_10 : f32 = _S258 * _S259 * a_14;
    (*right_0) = vec3<f32>(1.0f + s_11 * _S258 * _S258 * a_14, s_11 * b_10, - s_11 * _S258);
    (*up_0) = vec3<f32>(b_10, s_11 + _S259 * _S259 * a_14, - _S259);
    return;
}

fn dd_sqrt_0( a_15 : vec2<f32>) -> vec2<f32>
{
    var _S260 : f32 = a_15.x;
    if(!(_S260 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var x0_0 : vec2<f32> = dd_from_0(sqrt(_S260));
    var s_12 : vec2<f32> = dd_add_0(x0_0, dd_div_0(a_15, x0_0));
    return vec2<f32>(0.5f * s_12.x, 0.5f * s_12.y);
}

fn smoothstep_range_0( e0_0 : f32,  e1_0 : f32,  x_3 : f32) -> f32
{
    var denom_0 : f32 = e1_0 - e0_0;
    if(((abs(denom_0)) < 1.00000001168609742e-07f))
    {
        var _S261 : f32;
        if((x_3 < e0_0))
        {
            _S261 = 0.0f;
        }
        else
        {
            _S261 = 1.0f;
        }
        return _S261;
    }
    return smoothstep01_0((x_3 - e0_0) / denom_0);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  roughness_0 : f32) -> f32
{
    var _S262 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S263 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var _S264 : f32 = rh_0.x;
    var _S265 : f32 = rh_0.y;
    var _S266 : f32 = rh_0.z;
    if(!((max(max(abs(_S264), abs(_S265)), abs(_S266))) > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var rlen_0 : vec2<f32> = dd_sqrt_0(dd_add_0(dd_add_0(dd_two_prod_0(_S264, _S264), dd_two_prod_0(_S265, _S265)), dd_two_prod_0(_S266, _S266)));
        var ux_1 : vec2<f32> = dd_div_0(dd_from_0(_S264), rlen_0);
        var uy_1 : vec2<f32> = dd_div_0(dd_from_0(_S265), rlen_0);
        var uz_0 : vec2<f32> = dd_div_0(dd_from_0(_S266), rlen_0);
        var _S267 : vec2<f32> = dd_from_0(ldir_0.x);
        var _S268 : vec2<f32> = dd_from_0(ldir_0.y);
        var _S269 : vec2<f32> = dd_from_0(ldir_0.z);
        var proj_0 : vec2<f32> = dd_add_0(dd_add_0(dd_mul_0(ux_1, _S267), dd_mul_0(uy_1, _S268)), dd_mul_0(uz_0, _S269));
        var ox_0 : vec2<f32> = dd_sub_0(ux_1, dd_mul_0(proj_0, _S267));
        var oy_0 : vec2<f32> = dd_sub_0(uy_1, dd_mul_0(proj_0, _S268));
        var oz_0 : vec2<f32> = dd_sub_0(uz_0, dd_mul_0(proj_0, _S269));
        var olen_0 : f32 = sqrt(max(dd_add_0(dd_add_0(dd_mul_0(ox_0, ox_0), dd_mul_0(oy_0, oy_0)), dd_mul_0(oz_0, oz_0)).x, 0.0f));
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S270 : vec3<f32> = vec3<f32>(ox_0.x, oy_0.x, oz_0.x) / vec3<f32>(olen_0);
            lright_0 = _S270;
            lup_0 = cross(ldir_0, _S270);
        }
    }
    var hx_0 : f32 = clamp(_S262.w, 0.0099999997764825821f, 1.5393804311752319f);
    var hy_0 : f32 = clamp(_S263.w, 0.0099999997764825821f, 1.5393804311752319f);
    var cx_0 : f32 = cos(hx_0);
    var cy_0 : f32 = cos(hy_0);
    var r_dot_d_0 : f32 = dot(R_0, ldir_0);
    var r_dot_r_0 : f32 = dot(R_0, lright_0);
    var r_dot_u_0 : f32 = dot(R_0, lup_0);
    var _S271 : f32 = sin(hx_0) * r_dot_d_0;
    var _S272 : f32 = sin(hy_0) * r_dot_d_0;
    var rough2_0 : f32 = roughness_0 * roughness_0;
    var soft_0 : f32 = 0.019999999552965164f + 0.55000001192092896f * rough2_0;
    var _S273 : f32 = - soft_0;
    return smoothstep_range_0(soft_0, _S273, max(cx_0 * r_dot_r_0 - _S271, - cx_0 * r_dot_r_0 - _S271)) * smoothstep_range_0(soft_0, _S273, max(cy_0 * r_dot_u_0 - _S272, - cy_0 * r_dot_u_0 - _S272)) / (1.0f + 2.5f * rough2_0);
}

fn mat_linear_to_srgb_ch_0( c_9 : f32) -> f32
{
    var x_4 : f32 = clamp(c_9, 0.0f, 1.0f);
    var _S274 : f32;
    if((x_4 <= 0.0031308000907301903f))
    {
        _S274 = x_4 * 12.920000076293945f;
    }
    else
    {
        _S274 = 1.0549999475479126f * pow(x_4, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S274;
}

fn mat_linear_to_srgb_0( c_10 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_linear_to_srgb_ch_0(c_10.x), mat_linear_to_srgb_ch_0(c_10.y), mat_linear_to_srgb_ch_0(c_10.z));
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

fn eval_material_rim_0( _S275 : u32,  _S276 : vec2<f32>,  _S277 : vec2<f32>,  _S278 : vec2<f32>,  _S279 : vec2<f32>,  _S280 : f32,  _S281 : vec4<f32>,  _S282 : vec4<f32>,  _S283 : ptr<function, vec2<f32>>,  _S284 : ptr<function, vec2<f32>>,  _S285 : ptr<function, vec2<f32>>,  _S286 : ptr<function, f32>)
{
    var _S287 : vec2<f32> = vec2<f32>(0.0f);
    (*_S283) = _S287;
    (*_S284) = _S287;
    (*_S285) = _S287;
    (*_S286) = 0.0f;
    var _S288 : vec4<f32> = materials_0[_S275].optics_0;
    var _S289 : f32 = min(max(materials_0[_S275].optics_0.z, 0.0f), _S280);
    if((_S289 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S290 : vec4<f32> = min(max(_S281, vec4<f32>(_S289)), vec4<f32>(_S280));
    var d_box_2 : f32;
    var g_box_1 : vec2<f32>;
    var in_smooth_corner_0 : bool;
    var q_corner_0 : vec2<f32>;
    var u_corner_0 : f32;
    var p_corner_0 : f32;
    smooth_box_grad_0(_S276, _S279, _S281, _S290, _S289, (((materials_0[_S275].meta_1.x) & (u32(16)))) != u32(0), &(d_box_2), &(g_box_1), &(in_smooth_corner_0), &(q_corner_0), &(u_corner_0), &(p_corner_0));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    var _S291 : bool;
    if(((_S282.y) > 0.0f))
    {
        _S291 = ((_S282.z) > 0.0f);
    }
    else
    {
        _S291 = false;
    }
    var k_cap_0 : f32;
    if(_S291)
    {
        apply_fold_rim_0(d_box_2, g_box_1, _S278.y, _S282, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        d_rim_0 = d_box_2;
        var n_rim_0 : f32 = length(g_box_1);
        var _S292 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S293 : vec2<f32>;
        if(_S292)
        {
            _S293 = g_box_1 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S293 = _S287;
        }
        n_unit_1 = _S293;
        if(_S292)
        {
            k_cap_0 = 1.0f;
        }
        else
        {
            k_cap_0 = 0.0f;
        }
        has_grad_0 = k_cap_0;
    }
    var s_rim_0 : f32 = - d_rim_0;
    var c_11 : f32 = clamp(_S288.w, 0.0f, 1.0f);
    if((s_rim_0 >= _S289))
    {
        (*_S286) = _S289 * ((1.0f - c_11) / 3.0f + c_11 / 4.0f);
        return;
    }
    var taper_1 : f32;
    if(in_smooth_corner_0)
    {
        var k_corner_0 : f32 = pow(2.0f, 1.0f / p_corner_0) * (1.0f - u_corner_0 + u_corner_0 * 0.70710676908493042f);
        var _S294 : f32 = 0.125f * _S289;
        if(((q_corner_0.x) >= _S294))
        {
            k_cap_0 = 1.0f;
        }
        else
        {
            k_cap_0 = smoothstep01_0(8.0f * q_corner_0.x / _S289);
        }
        if(((q_corner_0.y) >= _S294))
        {
            taper_1 = 1.0f;
        }
        else
        {
            taper_1 = smoothstep01_0(8.0f * q_corner_0.y / _S289);
        }
        k_cap_0 = 1.0f + k_cap_0 * taper_1 * (k_corner_0 - 1.0f);
    }
    else
    {
        k_cap_0 = 1.0f;
    }
    var k_7 : f32 = clamp(1.0f - s_rim_0 / _S289, 0.0f, k_cap_0);
    if(in_smooth_corner_0)
    {
        k_cap_0 = rim_h_prof_0(k_7, c_11, _S289);
    }
    else
    {
        if((s_rim_0 >= 0.0f))
        {
            k_cap_0 = rim_h_prof_0(k_7, c_11, _S289);
        }
        else
        {
            k_cap_0 = s_rim_0;
        }
    }
    (*_S286) = k_cap_0;
    if((has_grad_0 <= 0.0f))
    {
        _S291 = true;
    }
    else
    {
        _S291 = (k_7 <= 0.0f);
    }
    if(_S291)
    {
        return;
    }
    var _S295 : f32 = k_7 * k_7;
    (*_S283) = vec2<f32>(- mix(_S295, _S295 * k_7, c_11)) * n_unit_1;
    var _S296 : vec4<f32> = materials_0[_S275].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S275].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S276, _S279, _S290, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S284) = (*_S283) * vec2<f32>(taper_1);
    (*_S285) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S296.y) * vec2<f32>((mix(k_7, _S295, 0.5f * c_11) * taper_1));
    return;
}

fn eval_absorption_atten_0( _S297 : u32,  _S298 : f32,  _S299 : f32) -> vec3<f32>
{
    var _S300 : vec3<f32> = max(materials_0[_S297].absorption_glow_0.xyz, vec3<f32>(0.0f));
    var _S301 : f32 = _S300.x;
    var _S302 : bool;
    if((_S301 <= 0.0f))
    {
        _S302 = ((_S300.y) <= 0.0f);
    }
    else
    {
        _S302 = false;
    }
    if(_S302)
    {
        _S302 = ((_S300.z) <= 0.0f);
    }
    else
    {
        _S302 = false;
    }
    if(_S302)
    {
        return vec3<f32>(1.0f);
    }
    var _S303 : f32 = min(max(materials_0[_S297].depth_rim_0.x, 0.0f) + max(_S298 + _S299, 0.0f), 1.00000001504746622e+30f);
    var _S304 : f32;
    if((_S301 > 0.0f))
    {
        _S304 = exp(- _S301 * _S303);
    }
    else
    {
        _S304 = 1.0f;
    }
    var _S305 : f32 = _S300.y;
    var _S306 : f32;
    if((_S305 > 0.0f))
    {
        _S306 = exp(- _S305 * _S303);
    }
    else
    {
        _S306 = 1.0f;
    }
    var _S307 : f32 = _S300.z;
    var _S308 : f32;
    if((_S307 > 0.0f))
    {
        _S308 = exp(- _S307 * _S303);
    }
    else
    {
        _S308 = 1.0f;
    }
    return vec3<f32>(_S304, _S306, _S308);
}

fn eval_studio_0( _S309 : u32,  _S310 : u32,  _S311 : Out_0,  _S312 : vec2<f32>,  _S313 : vec2<f32>,  _S314 : vec2<f32>) -> vec3<f32>
{
    var _S315 : f32 = materials_0[_S309].grade_0.w;
    if((_S315 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var elem_anchor_0 : bool = (((materials_0[_S309].meta_1.x) & (u32(2)))) != u32(0);
    var _S316 : bool;
    if((((instances_0[_S310].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S316 = !elem_anchor_0;
    }
    else
    {
        _S316 = false;
    }
    var g_5 : vec2<f32>;
    if(_S316)
    {
        var _S317 : f32 = instances_0[_S310].p2_0.x;
        var _S318 : f32 = _S314.x;
        var _S319 : f32 = instances_0[_S310].p2_0.y;
        var _S320 : f32 = _S314.y;
        g_5 = vec2<f32>(_S317 * _S318 - _S319 * _S320, _S319 * _S318 + _S317 * _S320);
    }
    else
    {
        g_5 = _S314;
    }
    var _S321 : f32 = g_5.x;
    var _S322 : f32 = g_5.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S321), abs(_S322))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_5, g_5);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S321 * inv_0, -2.0f * _S322 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S323 : f32 = clamp(2.0f * (_S312.y - _S313.y) / max(instances_0[_S310].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S312.x - _S313.x) / max(instances_0[_S310].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S323;
    }
    else
    {
        var _S324 : f32 = clamp(2.0f * _S311.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S311.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S324;
    }
    var _S325 : f32 = R_1.z;
    var out_rgb_2 : vec3<f32>;
    if((_S325 >= 0.0f))
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S325));
    }
    else
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S325));
    }
    var _S326 : f32 = clamp(materials_0[_S309].surface_0.y, 0.0f, 1.0f);
    var _S327 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_8 : u32 = u32(0);
    loop
    {
        if((k_8 < _S327))
        {
        }
        else
        {
            break;
        }
        var _S328 : u32 = k_8;
        var _S329 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S328];
        var _S330 : f32 = eval_softbox_vis_0(R_1, &(_S329), ax_1, ay_2, _S326);
        var out_rgb_3 : vec3<f32> = out_rgb_2 + vec3<f32>(_S330) * studio_0.lights_0.data_0[_S328].radiance_0.xyz;
        k_8 = k_8 + u32(1);
        out_rgb_2 = out_rgb_3;
    }
    return out_rgb_2 * vec3<f32>(_S315);
}

fn shade_material_surface_0( _S331 : u32,  _S332 : u32,  _S333 : Out_0,  _S334 : vec2<f32>,  _S335 : vec2<f32>,  _S336 : vec2<f32>,  _S337 : vec3<f32>,  _S338 : vec3<f32>,  _S339 : f32,  _S340 : f32) -> vec4<f32>
{
    var has_studio_0 : bool = ((materials_0[_S331].grade_0.w) > 0.0f);
    var _S341 : vec3<f32> = vec3<f32>(0.0f);
    var schlick_0 : f32;
    var f_d_0 : f32;
    var lstudio_0 : vec3<f32>;
    if(has_studio_0)
    {
        if(((max(abs(_S336.x), abs(_S336.y))) <= 9.99999986991104e+14f))
        {
            schlick_0 = 1.0f / sqrt(1.0f + dot(_S336, _S336));
        }
        else
        {
            schlick_0 = 0.0f;
        }
        var one_m_0 : f32 = 1.0f - schlick_0;
        var one_m2_0 : f32 = one_m_0 * one_m_0;
        var schlick_1 : f32 = one_m2_0 * one_m2_0 * one_m_0;
        var _S342 : f32 = max(materials_0[_S331].surface_0.w, 1.0f);
        var f0_r_0 : f32 = (_S342 - 1.0f) / (_S342 + 1.0f);
        var f0_d_0 : f32 = f0_r_0 * f0_r_0;
        var _S343 : f32 = f0_d_0 + (1.0f - f0_d_0) * schlick_1;
        var _S344 : vec3<f32> = eval_studio_0(_S331, _S332, _S333, _S334, _S335, _S336);
        schlick_0 = schlick_1;
        f_d_0 = _S343;
        lstudio_0 = _S344;
    }
    else
    {
        schlick_0 = 0.0f;
        f_d_0 = 0.0f;
        lstudio_0 = _S341;
    }
    var metal_0 : f32 = clamp(materials_0[_S331].surface_0.x, 0.0f, 1.0f);
    var f_eff_0 : vec3<f32> = mix(vec3<f32>(f_d_0), _S337 + (vec3<f32>(1.0f) - _S337) * vec3<f32>(schlick_0), vec3<f32>(metal_0));
    var _S345 : vec4<f32> = materials_0[_S331].emission_0;
    var _S346 : f32 = max(materials_0[_S331].emission_0.w, 0.0f);
    var em_lin_0 : vec3<f32>;
    if((_S346 > 0.0f))
    {
        em_lin_0 = mat_srgb_to_linear_0(clamp(_S345.xyz, _S341, vec3<f32>(1.0f))) * vec3<f32>(_S346);
    }
    else
    {
        em_lin_0 = _S341;
    }
    var out_lin_0 : vec3<f32> = _S338 * vec3<f32>((1.0f - metal_0)) * vec3<f32>((1.0f - f_d_0)) + f_eff_0 * lstudio_0 + em_lin_0;
    var spec_a_0 : f32;
    if(has_studio_0)
    {
        spec_a_0 = clamp(f_d_0, 0.0f, 1.0f);
    }
    else
    {
        spec_a_0 = 0.0f;
    }
    var sa_0 : f32 = clamp(_S339 + (1.0f - _S339) * max(max(spec_a_0, metal_0), clamp(_S346, 0.0f, 1.0f)), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S347 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S347) * _S347;
    }
    else
    {
        enc_0 = _S341;
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S340 * sa_0)), _S341, vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S348 : u32,  _S349 : u32,  _S350 : Out_0,  _S351 : vec2<f32>,  _S352 : vec2<f32>,  _S353 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S349].c0_0.w, 0.0f, 1.0f);
    var _S354 : vec4<u32> = materials_0[_S348].meta_1;
    var _S355 : bool;
    if((materials_0[_S348].meta_1.y) != u32(0))
    {
        _S355 = true;
    }
    else
    {
        _S355 = ((materials_0[_S348].depth_rim_0.z) <= 0.0f);
    }
    if(_S355)
    {
        _S355 = true;
    }
    else
    {
        _S355 = (op_0 <= 0.0f);
    }
    if(_S355)
    {
        _S355 = true;
    }
    else
    {
        if(((materials_0[_S348].rim_light_colour_0.w) <= 0.0f))
        {
            _S355 = ((materials_0[_S348].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S355 = false;
        }
    }
    if(_S355)
    {
        return vec4<f32>(0.0f);
    }
    var _S356 : vec4<f32> = instances_0[_S349].box_0;
    var _S357 : vec4<f32> = materials_0[_S348].depth_rim_0;
    var cov_0 : f32 = clamp(band_cover_0(- _S353, min(instances_0[_S349].box_0.z, instances_0[_S349].box_0.w), materials_0[_S348].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_0 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = (((_S354.x) & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S356.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S352;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S351;
    }
    else
    {
        d_dir_0 = _S350.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S357.w * 0.01745329238474369f;
    var _S358 : f32 = cos(rad_0);
    var _S359 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S358, _S359);
    var len_3 : f32 = abs(ref_size_0.x * _S358) + abs(ref_size_0.y * _S359);
    if((len_3 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_3);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_12 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S348].rim_light_colour_0, materials_0[_S348].rim_light_colour2_0, vec4<f32>(clamp(t_12 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S348].rim_light_colour2_0, materials_0[_S348].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S348].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_12 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_0 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S360 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S361 : Out_0 = Out_0( position_5, _S360.index_6, _S360.turned_5 );
    var _S362 : u32 = _S360.index_6;
    var _S363 : u32 = instances_0[_S362].meta_0.w;
    var _S364 : u32 = (_S363 >> (u32(8)));
    var _S365 : vec2<f32> = shape_pos_0(_S360.index_6, _S361);
    var _S366 : vec4<f32> = instances_0[_S362].box_0;
    var _S367 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S362].box_0.zw;
    var centre_9 : vec2<f32> = instances_0[_S362].box_0.xy + _S367;
    var _S368 : f32 = min(_S367.x, _S367.y);
    if(!(_S368 > 0.0f))
    {
        var _S369 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S369;
    }
    var r_true_1 : vec4<f32> = clamp(instances_0[_S362].radii_0, vec4<f32>(0.0f), vec4<f32>(_S368));
    var d_true_0 : f32;
    var _S370 : vec4<f32> = instances_0[_S362].c0_0;
    var has_absorption_0 : bool;
    if(((instances_0[_S362].c0_0.y) > 0.0f))
    {
        has_absorption_0 = ((_S370.z) > 0.0f);
    }
    else
    {
        has_absorption_0 = false;
    }
    var cover_5 : f32;
    if(has_absorption_0)
    {
        if((materials_0[_S364].meta_1.y) != u32(0))
        {
            d_true_0 = lens_outline_0(_S360.index_6, _S365);
            const _S371 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S372 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_8 : f32 = length(vec2<f32>(lens_outline_0(_S360.index_6, _S365 + _S371) - lens_outline_0(_S360.index_6, _S365 - _S371), lens_outline_0(_S360.index_6, _S365 + _S372) - lens_outline_0(_S360.index_6, _S365 - _S372)));
            if((n_8 > 0.0f))
            {
                cover_5 = d_true_0 / n_8;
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
            folded_outline_grad_0(_S365 - centre_9, centre_9, _S365, _S367, r_true_1, _S370, i32(1), ((_S363 & (u32(32)))) != u32(0), &(d_true_0), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S373 : f32 = min(_S366.z, _S366.w);
        var _S374 : f32 = rounded_box_0(_S365 - centre_9, _S367, r_true_1);
        d_true_0 = _S374;
        cover_5 = clamp(span_over_0(min(- _S374, _S373 * 0.5f), 0.0f, _S373), 0.0f, 1.0f);
    }
    var cov_1 : f32 = cover_5 * clamp(_S370.w, 0.0f, 1.0f);
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S362].p0_0.x / 255.0f;
    var force_fallback_0 : bool = ((_S363 & (u32(8)))) != u32(0);
    var _S375 : f32 = materials_0[_S364].grade_0.w;
    var has_studio_1 : bool = (_S375 > 0.0f);
    var _S376 : vec4<f32> = materials_0[_S364].surface_0;
    var metal_1 : f32 = clamp(materials_0[_S364].surface_0.x, 0.0f, 1.0f);
    var _S377 : f32 = max(materials_0[_S364].emission_0.w, 0.0f);
    var _S378 : vec4<f32> = materials_0[_S364].absorption_glow_0;
    if(((materials_0[_S364].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S378.y) > 0.0f);
    }
    if(has_absorption_0)
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S378.z) > 0.0f);
    }
    var _S379 : bool;
    if((materials_0[_S364].meta_1.y) == u32(0))
    {
        if(has_studio_1)
        {
            _S379 = true;
        }
        else
        {
            _S379 = (metal_1 > 0.0f);
        }
        if(_S379)
        {
            _S379 = true;
        }
        else
        {
            _S379 = (_S377 > 0.0f);
        }
        if(_S379)
        {
            _S379 = true;
        }
        else
        {
            if(force_fallback_0)
            {
                _S379 = has_absorption_0;
            }
            else
            {
                _S379 = false;
            }
        }
    }
    else
    {
        _S379 = false;
    }
    var surface_premul_0 : vec4<f32>;
    if(_S379)
    {
        var local_8 : vec2<f32> = _S365 - centre_9;
        var _S380 : vec2<f32> = vec2<f32>(0.0f);
        var grad_rim_0 : vec2<f32> = _S380;
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        var h_rim_0 : f32 = 0.0f;
        if(((materials_0[_S364].optics_0.z) > 0.0f))
        {
            if(has_studio_1)
            {
                _S379 = true;
            }
            else
            {
                if(force_fallback_0)
                {
                    _S379 = has_absorption_0;
                }
                else
                {
                    _S379 = false;
                }
            }
        }
        else
        {
            _S379 = false;
        }
        if(_S379)
        {
            eval_material_rim_0(_S364, local_8, centre_9, _S365, _S367, _S368, r_true_1, _S370, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0), &(h_rim_0));
        }
        var grad_normal_0 : vec2<f32>;
        if(has_studio_1)
        {
            grad_normal_0 = grad_rim_0 + eval_dome_normal_0(materials_0[_S364].depth_rim_0.y, local_8, _S365.y, _S367, _S368, _S370);
        }
        else
        {
            grad_normal_0 = _S380;
        }
        var _S381 : vec3<f32> = vec3<f32>(0.0f);
        var _S382 : vec3<f32> = vec3<f32>(1.0f);
        var base_lin_0 : vec3<f32> = mat_srgb_to_linear_0(clamp(materials_0[_S364].base_colour_0.xyz, _S381, _S382));
        var base_a_0 : f32 = clamp(materials_0[_S364].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32>;
        if(has_studio_1)
        {
            diff_env_0 = studio_diffuse_env_0(_S375);
        }
        else
        {
            diff_env_0 = _S382;
        }
        var body_a_0 : f32;
        var body_lin_0 : vec3<f32>;
        if(force_fallback_0)
        {
            if(has_absorption_0)
            {
                body_a_0 = eval_dome_height_0(materials_0[_S364].depth_rim_0.y, local_8, _S365.y, _S367, _S368, _S370);
            }
            else
            {
                body_a_0 = 0.0f;
            }
            if(has_absorption_0)
            {
                body_lin_0 = eval_absorption_atten_0(_S364, h_rim_0, body_a_0);
            }
            else
            {
                body_lin_0 = _S382;
            }
            var f_a_0 : f32 = (1.0f - clamp(_S376.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * (mat_srgb_to_linear_0(clamp(materials_0[_S364].fallback_tail_0.xyz, _S381, _S382)) * body_lin_0);
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_material_surface_0(_S364, _S360.index_6, _S361, _S365, centre_9, grad_normal_0, base_lin_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_1);
    }
    else
    {
        if(force_fallback_0)
        {
            surface_premul_0 = vec4<f32>(materials_0[_S364].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S364].base_colour_0;
        }
        var a_16 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_1;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_16), a_16);
    }
    var _S383 : vec4<f32> = eval_rim_light_0(_S364, _S360.index_6, _S361, _S365, centre_9, d_true_0);
    var _S384 : pixelOutput_4 = pixelOutput_4( _S383 + vec4<f32>((1.0f - _S383.w)) * surface_premul_0 );
    return _S384;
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
fn material_glow_main( _S385 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S386 : Out_0 = Out_0( position_6, _S385.index_7, _S385.turned_6 );
    var _S387 : u32 = _S385.index_7;
    var _S388 : u32 = instances_0[_S387].meta_0.w;
    var glow_r_0 : f32 = materials_0[(_S388 >> (u32(8)))].absorption_glow_0.w;
    var _S389 : f32 = max(materials_0[(_S388 >> (u32(8)))].emission_0.w, 0.0f);
    var _S390 : vec4<f32> = instances_0[_S387].c0_0;
    var op_1 : f32 = clamp(instances_0[_S387].c0_0.w, 0.0f, 1.0f);
    var em_col_0 : vec3<f32> = clamp(materials_0[(_S388 >> (u32(8)))].emission_0.xyz, vec3<f32>(0.0f), vec3<f32>(1.0f));
    var _S391 : bool;
    if(!(glow_r_0 > 0.0f))
    {
        _S391 = true;
    }
    else
    {
        _S391 = !(_S389 > 0.0f);
    }
    if(_S391)
    {
        _S391 = true;
    }
    else
    {
        _S391 = !(op_1 > 0.0f);
    }
    if(_S391)
    {
        _S391 = true;
    }
    else
    {
        _S391 = ((em_col_0.x + em_col_0.y + em_col_0.z) <= 0.0f);
    }
    if(_S391)
    {
        var _S392 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S392;
    }
    var _S393 : vec2<f32> = shape_pos_0(_S385.index_7, _S386);
    var _S394 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S387].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S387].box_0.xy + _S394;
    var _S395 : f32 = min(_S394.x, _S394.y);
    if(!(_S395 > 0.0f))
    {
        var _S396 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S396;
    }
    var _S397 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S387].radii_0, _S397, vec4<f32>(_S395));
    var d_13 : f32;
    if(((_S390.y) > 0.0f))
    {
        _S391 = ((_S390.z) > 0.0f);
    }
    else
    {
        _S391 = false;
    }
    if(_S391)
    {
        var dummy_u_1 : vec2<f32>;
        var dummy_h_1 : f32;
        folded_outline_grad_0(_S393 - centre_10, centre_10, _S393, _S394, r_true_2, _S390, i32(2), ((_S388 & (u32(32)))) != u32(0), &(d_13), &(dummy_u_1), &(dummy_h_1));
    }
    else
    {
        d_13 = rounded_box_0(_S393 - centre_10, _S394, r_true_2);
    }
    var scale_0 : f32 = _S389 * clamp(0.5f - 0.5f * erf_of_0(d_13 / (glow_r_0 * 0.5f * 1.4142135381698608f)), 0.0f, 1.0f) * op_1;
    var glow_val_0 : vec3<f32> = mat_srgb_to_linear_0(em_col_0) * vec3<f32>(scale_0);
    var glow_srgb_0 : vec3<f32> = mat_linear_to_srgb_0(glow_val_0);
    var _S398 : f32 = glow_srgb_0.x;
    var _S399 : f32 = glow_srgb_0.y;
    var _S400 : f32 = glow_srgb_0.z;
    var _S401 : f32 = max(clamp(scale_0, 0.0f, 1.0f), max(_S398, max(_S399, _S400)));
    if((_S401 <= 9.9999997473787516e-06f))
    {
        var _S402 : pixelOutput_5 = pixelOutput_5( _S397 );
        return _S402;
    }
    var noise_1 : f32 = (ig_dither_noise_0(position_6.xy) - 0.5f) * instances_0[_S387].p0_0.x / 255.0f;
    var _S403 : f32;
    if(((glow_val_0.x) > 0.0f))
    {
        _S403 = clamp(_S398 + noise_1 * _S401, 0.0f, _S401);
    }
    else
    {
        _S403 = 0.0f;
    }
    var _S404 : f32;
    if(((glow_val_0.y) > 0.0f))
    {
        _S404 = clamp(_S399 + noise_1 * _S401, 0.0f, _S401);
    }
    else
    {
        _S404 = 0.0f;
    }
    var _S405 : f32;
    if(((glow_val_0.z) > 0.0f))
    {
        _S405 = clamp(_S400 + noise_1 * _S401, 0.0f, _S401);
    }
    else
    {
        _S405 = 0.0f;
    }
    var _S406 : pixelOutput_5 = pixelOutput_5( vec4<f32>(vec3<f32>(_S403, _S404, _S405), _S401) );
    return _S406;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S407 : u32 = input_0.index_0;
    var _S408 : u32 = instances_0[_S407].meta_0.w;
    var _S409 : u32 = (_S408 >> (u32(8)));
    var p_11 : vec2<f32> = input_0.position_0.xy;
    var _S410 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S407].box_0.zw;
    var centre_11 : vec2<f32> = instances_0[_S407].box_0.xy + _S410;
    var _S411 : f32 = min(_S410.x, _S410.y);
    if(!(_S411 > 0.0f))
    {
        return 0.0f;
    }
    var d_14 : f32;
    if((materials_0[_S409].meta_1.y) != u32(0))
    {
        var _S412 : vec4<f32> = instances_0[_S407].c0_0;
        if(((instances_0[_S407].c0_0.y) > 0.0f))
        {
            d_14 = lens_outline_0(input_0.index_0, p_11);
            const _S413 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S414 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_9 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, p_11 + _S413) - lens_outline_0(input_0.index_0, p_11 - _S413), lens_outline_0(input_0.index_0, p_11 + _S414) - lens_outline_0(input_0.index_0, p_11 - _S414)));
            var _S415 : f32;
            if((n_9 > 0.0f))
            {
                _S415 = d_14 / n_9;
            }
            else
            {
                _S415 = d_14;
            }
            d_14 = _S415;
        }
        else
        {
            d_14 = rounded_box_0(p_11 - centre_11, _S410, instances_0[_S407].radii_0);
        }
        return clamp(0.5f - d_14, 0.0f, 1.0f) * _S412.w;
    }
    var local_9 : vec2<f32> = p_11 - centre_11;
    var r_true_3 : vec4<f32> = clamp(instances_0[_S407].radii_0, vec4<f32>(0.0f), vec4<f32>(_S411));
    var _S416 : vec4<f32> = instances_0[_S407].c0_0;
    var _S417 : bool;
    if(((instances_0[_S407].c0_0.y) > 0.0f))
    {
        _S417 = ((_S416.z) > 0.0f);
    }
    else
    {
        _S417 = false;
    }
    if(_S417)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(local_9, centre_11, p_11, _S410, r_true_3, _S416, i32(1), ((_S408 & (u32(32)))) != u32(0), &(d_14), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_14 = rounded_box_0(local_9, _S410, r_true_3);
    }
    var cover_6 : f32 = clamp(0.5f - d_14, 0.0f, 1.0f) * clamp(_S416.w, 0.0f, 1.0f);
    var rim_a_1 : f32 = eval_rim_light_0(_S409, input_0.index_0, input_0, p_11, centre_11, d_14).w;
    return cover_6 + rim_a_1 - cover_6 * rim_a_1;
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
fn material_glass_punch_main( _S418 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S419 : Out_0 = Out_0( position_7, _S418.index_8, _S418.turned_7 );
    var _S420 : pixelOutput_6 = pixelOutput_6( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S419)) );
    return _S420;
}

fn eval_dome_disp_0( rb_0 : f32,  local_10 : vec2<f32>,  py_6 : f32,  half_size_14 : vec2<f32>,  rho0_3 : f32,  fold_info_13 : vec4<f32>) -> vec2<f32>
{
    var n_10 : vec2<f32>;
    var dm_2 : f32;
    var has_fold_t_2 : bool;
    var fold_num_2 : f32;
    var _S421 : bool;
    if(rb_0 == 0.0f)
    {
        _S421 = true;
    }
    else
    {
        var _S422 : bool = eval_dome_terms_0(local_10, py_6, half_size_14, rho0_3, fold_info_13, &(n_10), &(dm_2), &(has_fold_t_2), &(fold_num_2));
        _S421 = !_S422;
    }
    if(_S421)
    {
        return vec2<f32>(0.0f);
    }
    var s_13 : f32 = -2.0f * rb_0 * dm_2;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_13)) * n_10;
    if(has_fold_t_2)
    {
        _S421 = fold_num_2 != 0.0f;
    }
    else
    {
        _S421 = false;
    }
    if(_S421)
    {
        disp_dome_0[i32(1)] = disp_dome_0[i32(1)] + s_13 * rho0_3 * fold_num_2 / fold_info_13.z;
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

fn sample_material_backdrop_0( _S423 : u32,  _S424 : vec2<f32>,  _S425 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S423].meta_0.y + frame_0.lens_base_0);
    var _S426 : vec2<f32> = instances_0[_S423].p1_0.xy;
    var _S427 : vec2<f32> = instances_0[_S423].p1_0.zw;
    var _S428 : vec4<f32> = sample_page_0(slot_1, (_S424 - _S426) / _S427);
    var c_12 : vec4<f32>;
    if(((dot(_S425, _S425)) > 0.0f))
    {
        var s_14 : i32 = i32(1);
        c_12 = _S428;
        loop
        {
            if((s_14 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_13 : vec4<f32> = c_12 + sample_page_0(slot_1, (_S424 + _S425 * vec2<f32>((f32(s_14) / 7.0f)) - _S426) / _S427);
            s_14 = s_14 + i32(1);
            c_12 = c_13;
        }
        c_12 = c_12 / vec4<f32>(8.0f);
    }
    else
    {
        c_12 = _S428;
    }
    return c_12;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S429 : u32 = input_1.index_0;
    var _S430 : u32 = instances_0[_S429].meta_0.w;
    var _S431 : u32 = (_S430 >> (u32(8)));
    var p_12 : vec2<f32> = input_1.position_0.xy;
    var _S432 : vec4<f32> = instances_0[_S429].c0_0;
    var opacity_1 : f32 = instances_0[_S429].c0_0.w;
    var dither_1 : f32 = instances_0[_S429].p0_0.x;
    var _S433 : vec4<f32> = materials_0[_S431].grade_0;
    var vivid_1 : f32 = materials_0[_S431].grade_0.z;
    var _S434 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S429].box_0.zw;
    var centre_12 : vec2<f32> = instances_0[_S429].box_0.xy + _S434;
    var _S435 : f32 = min(_S434.x, _S434.y);
    if(!(_S435 > 0.0f))
    {
        (*out_premul_0) = vec4<f32>(0.0f);
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S436 : vec4<u32> = materials_0[_S431].meta_1;
    var rim_active_1 : bool;
    var full_shade_0 : bool;
    var d_15 : f32;
    var n_11 : f32;
    var g_6 : vec2<f32>;
    if((materials_0[_S431].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S431].optics_0.y;
        var band_1 : f32 = materials_0[_S431].optics_0.z;
        var scatter_1 : f32 = _S433.y;
        var rim_curve_1 : f32 = materials_0[_S431].optics_0.w;
        var _S437 : vec2<f32> = vec2<f32>(0.0f);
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
        if(((_S432.y) > 0.0f))
        {
            var _S438 : f32 = lens_outline_0(input_1.index_0, p_12);
            const _S439 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S440 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_7 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, p_12 + _S439) - lens_outline_0(input_1.index_0, p_12 - _S439), lens_outline_0(input_1.index_0, p_12 + _S440) - lens_outline_0(input_1.index_0, p_12 - _S440));
            var n_12 : f32 = length(g_7);
            if((n_12 > 0.0f))
            {
                d_15 = _S438 / n_12;
            }
            else
            {
                d_15 = _S438;
            }
            n_11 = n_12;
            g_6 = g_7;
        }
        else
        {
            var _S441 : vec4<f32> = instances_0[_S429].radii_0;
            var d_16 : f32 = rounded_box_0(p_12 - centre_12, _S434, instances_0[_S429].radii_0);
            if(rim_active_1)
            {
                full_shade_0 = ((- d_16) < band_1);
            }
            else
            {
                full_shade_0 = false;
            }
            if(full_shade_0)
            {
                const _S442 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S443 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_8 : vec2<f32> = vec2<f32>(rounded_box_0(p_12 + _S442 - centre_12, _S434, _S441) - rounded_box_0(p_12 - _S442 - centre_12, _S434, _S441), rounded_box_0(p_12 + _S443 - centre_12, _S434, _S441) - rounded_box_0(p_12 - _S443 - centre_12, _S434, _S441));
                d_15 = length(g_8);
                g_6 = g_8;
            }
            else
            {
                d_15 = 0.0f;
                g_6 = _S437;
            }
            var _S444 : f32 = d_15;
            d_15 = d_16;
            n_11 = _S444;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_15) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        var q_9 : vec2<f32>;
        var smear_1 : vec2<f32>;
        if(rim_active_1)
        {
            var k_9 : f32 = clamp(1.0f - - d_15 / band_1, 0.0f, 1.0f);
            if((n_11 > 0.0f))
            {
                rim_active_1 = (k_9 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_11 : vec2<f32> = p_12 - centre_12;
                    var _S445 : f32 = local_11.x;
                    var r_corner_1 : f32;
                    if((_S445 < 0.0f))
                    {
                        if(((local_11.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S429].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S429].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_11.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S429].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S429].radii_0.z;
                        }
                    }
                    var _S446 : vec2<f32> = max(_S434 - vec2<f32>(min(r_corner_1, _S435)), _S437);
                    var _S447 : f32 = _S446.x;
                    var _S448 : f32 = _S446.y;
                    var edge_pos_1 : f32;
                    if((_S447 >= _S448))
                    {
                        if((_S447 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S445)) < _S447);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S445) / max(_S447, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S448 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_11.y)) < _S448);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_11.y) / max(_S448, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S449 : f32 = k_9 * k_9;
                    var _S450 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_11) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_9, _S449, 0.5f * rim_curve_1) * taper_2));
                    q_9 = p_12 + g_6 / vec2<f32>(n_11) * vec2<f32>(reach_1) * vec2<f32>((mix(_S449, _S449 * k_9, rim_curve_1) * taper_2));
                    smear_1 = _S450;
                }
                else
                {
                    var _S451 : vec2<f32> = vec2<f32>(k_9);
                    var _S452 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_11) * vec2<f32>(scatter_1) * _S451;
                    q_9 = p_12 + g_6 / vec2<f32>(n_11) * vec2<f32>(reach_1) * _S451 * _S451;
                    smear_1 = _S452;
                }
            }
            else
            {
                q_9 = p_12;
                smear_1 = _S437;
            }
        }
        else
        {
            q_9 = p_12;
            smear_1 = _S437;
        }
        var c_14 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_9, smear_1).xyz;
        var _S453 : vec3<f32> = vec3<f32>(dot(c_14, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_15 : vec3<f32> = mix(clamp(_S453 + (c_14 - _S453) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S431].tint_0.xyz, vec3<f32>(materials_0[_S431].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(p_12) - 0.5f) * dither_1 / 255.0f));
        var coverage_1 : f32 = clamp(0.5f - d_15, 0.0f, 1.0f) * opacity_1;
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_15 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_12 : vec2<f32> = p_12 - centre_12;
    var _S454 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_4 : vec4<f32> = clamp(instances_0[_S429].radii_0, _S454, vec4<f32>(_S435));
    var d_17 : f32;
    if(((_S432.y) > 0.0f))
    {
        rim_active_1 = ((_S432.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        var dummy_u_3 : vec2<f32>;
        var dummy_h_3 : f32;
        folded_outline_grad_0(local_12, centre_12, p_12, _S434, r_true_4, _S432, i32(1), ((_S430 & (u32(32)))) != u32(0), &(d_17), &(dummy_u_3), &(dummy_h_3));
    }
    else
    {
        d_17 = rounded_box_0(local_12, _S434, r_true_4);
    }
    var _S455 : f32 = _S433.w;
    var has_studio_2 : bool = (_S455 > 0.0f);
    var _S456 : vec4<f32> = materials_0[_S431].surface_0;
    var metal_2 : f32 = clamp(materials_0[_S431].surface_0.x, 0.0f, 1.0f);
    var _S457 : f32 = max(materials_0[_S431].emission_0.w, 0.0f);
    var _S458 : vec4<f32> = materials_0[_S431].absorption_glow_0;
    if(((materials_0[_S431].absorption_glow_0.x) > 0.0f))
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = ((_S458.y) > 0.0f);
    }
    if(rim_active_1)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = ((_S458.z) > 0.0f);
    }
    var _S459 : vec2<f32> = vec2<f32>(0.0f);
    var grad_rim_1 : vec2<f32> = _S459;
    var disp_rim_0 : vec2<f32> = _S459;
    var smear_2 : vec2<f32> = _S459;
    var h_rim_1 : f32 = 0.0f;
    var _S460 : f32 = materials_0[_S431].optics_0.y;
    if(_S460 != 0.0f)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = ((_S433.y) > 0.0f);
    }
    if(full_shade_0)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = has_studio_2;
    }
    if(full_shade_0)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = rim_active_1;
    }
    if(full_shade_0)
    {
        eval_material_rim_0(_S431, local_12, centre_12, p_12, _S434, _S435, r_true_4, _S432, &(grad_rim_1), &(disp_rim_0), &(smear_2), &(h_rim_1));
    }
    var _S461 : f32 = p_12.y;
    var cover_7 : f32 = clamp(0.5f - d_17, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    var _S462 : vec4<f32> = sample_material_backdrop_0(input_1.index_0, p_12 + vec2<f32>(_S460) * disp_rim_0 + eval_dome_disp_0((bitcast<f32>((_S436.z))), local_12, _S461, _S434, _S435, _S432), smear_2);
    var tra_0 : f32 = clamp(_S462.w, 0.0f, 1.0f);
    var tint_1 : vec4<f32> = clamp(materials_0[_S431].tint_0, _S454, vec4<f32>(1.0f));
    var ta_0 : f32 = tint_1.w;
    var is_exact_0 : bool = (((_S436.x) & (u32(1)))) != u32(0);
    var _S463 : vec4<f32> = materials_0[_S431].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(_S456.z, 0.0f, 1.0f)) * clamp(materials_0[_S431].base_colour_0.w, 0.0f, 1.0f);
    var noise_2 : f32 = (ig_dither_noise_0(p_12) - 0.5f) * dither_1 / 255.0f;
    if(has_studio_2)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = (metal_2 > 0.0f);
    }
    if(full_shade_0)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = (_S457 > 0.0f);
    }
    var _S464 : bool;
    if(is_exact_0)
    {
        _S464 = !full_shade_0;
    }
    else
    {
        _S464 = false;
    }
    if(_S464)
    {
        _S464 = !rim_active_1;
    }
    else
    {
        _S464 = false;
    }
    if(_S464)
    {
        _S464 = (f_a_1 <= 0.0f);
    }
    else
    {
        _S464 = false;
    }
    var srgb_0 : vec3<f32>;
    var surface_premul_1 : vec4<f32>;
    if(_S464)
    {
        var _S465 : vec3<f32> = vec3<f32>(0.0f);
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S466 : vec3<f32> = vec3<f32>(tra_0);
            var _S467 : vec3<f32> = vec3<f32>(1.0f);
            var st_0 : vec3<f32> = clamp(_S462.xyz / _S466, _S465, _S467);
            var _S468 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S468 + (st_0 - _S468) * vec3<f32>((1.0f + vivid_1)), _S465, _S467) * _S466;
        }
        else
        {
            srgb_0 = _S465;
        }
        var _S469 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S469, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S469) + vec3<f32>((noise_2 * tra_1)), _S465, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
    }
    else
    {
        if(rim_active_1)
        {
            d_15 = eval_dome_height_0(materials_0[_S431].depth_rim_0.y, local_12, _S461, _S434, _S435, _S432);
        }
        else
        {
            d_15 = 0.0f;
        }
        var atten_0 : vec3<f32>;
        if(rim_active_1)
        {
            atten_0 = eval_absorption_atten_0(_S431, h_rim_1, d_15);
        }
        else
        {
            atten_0 = vec3<f32>(1.0f);
        }
        if(is_exact_0)
        {
            var _S470 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S471 : vec3<f32> = vec3<f32>(tra_0);
                var _S472 : vec3<f32> = vec3<f32>(1.0f);
                var st_1 : vec3<f32> = clamp(_S462.xyz / _S471, _S470, _S472);
                var _S473 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S473 + (st_1 - _S473) * vec3<f32>((1.0f + vivid_1)), _S470, _S472) * _S471;
            }
            else
            {
                srgb_0 = _S470;
            }
            var _S474 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S474);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S474, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S475 : vec3<f32> = vec3<f32>(tra_2);
                atten_0 = mat_srgb_to_linear_0(srgb_1 / _S475) * atten_0 * _S475;
            }
            else
            {
                atten_0 = _S470;
            }
            srgb_0 = atten_0;
            n_11 = tra_2;
        }
        else
        {
            var _S476 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S477 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = _S462.xyz / _S477;
                var _S478 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S478 + (st_2 - _S478) * vec3<f32>((1.0f + vivid_1)), _S476) * atten_0 * _S477;
            }
            else
            {
                srgb_0 = _S476;
            }
            var _S479 : f32 = 1.0f - ta_0;
            var _S480 : f32 = clamp(ta_0 + tra_0 * _S479, 0.0f, 1.0f);
            srgb_0 = mat_srgb_to_linear_0(tint_1.xyz) * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S479);
            n_11 = _S480;
        }
        var _S481 : bool = (f_a_1 > 0.0f);
        if(_S481)
        {
            rim_active_1 = true;
        }
        else
        {
            rim_active_1 = (metal_2 > 0.0f);
        }
        var base_lin_1 : vec3<f32>;
        if(rim_active_1)
        {
            base_lin_1 = mat_srgb_to_linear_0(clamp(_S463.xyz, vec3<f32>(0.0f), vec3<f32>(1.0f)));
        }
        else
        {
            base_lin_1 = vec3<f32>(0.0f);
        }
        var diff_env_1 : vec3<f32>;
        if(has_studio_2)
        {
            diff_env_1 = studio_diffuse_env_0(_S455);
        }
        else
        {
            diff_env_1 = vec3<f32>(1.0f);
        }
        if(_S481)
        {
            atten_0 = base_lin_1 * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            atten_0 = vec3<f32>(0.0f);
        }
        var _S482 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = atten_0 + vec3<f32>(_S482) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S482 * n_11, 0.0f, 1.0f);
        if(full_shade_0)
        {
            if(has_studio_2)
            {
                g_6 = grad_rim_1 + eval_dome_normal_0(materials_0[_S431].depth_rim_0.y, local_12, _S461, _S434, _S435, _S432);
            }
            else
            {
                g_6 = _S459;
            }
            surface_premul_1 = shade_material_surface_0(_S431, input_1.index_0, input_1, p_12, centre_12, g_6, base_lin_1, body_lin_1, body_a_1, noise_2) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S483 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S483) * _S483;
            }
            else
            {
                enc_1 = vec3<f32>(0.0f);
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_2 * body_a_1)), vec3<f32>(0.0f), vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S484 : vec4<f32> = eval_rim_light_0(_S431, input_1.index_0, input_1, p_12, centre_12, d_17);
    var _S485 : f32 = _S484.w;
    (*out_premul_0) = _S484 + vec4<f32>((1.0f - _S485)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S485 - cover_7 * _S485;
    return;
}

struct pixelOutput_7
{
    @location(0) output_7 : vec4<f32>,
};

struct pixelInput_7
{
    @interpolate(flat) @location(0) index_9 : u32,
    @location(1) turned_8 : vec2<f32>,
};

@fragment
fn material_glass_main( _S486 : pixelInput_7, @builtin(position) position_8 : vec4<f32>) -> pixelOutput_7
{
    var _S487 : Out_0 = Out_0( position_8, _S486.index_9, _S486.turned_8 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S487, &(premul_0), &(cover_8));
    var _S488 : pixelOutput_7 = pixelOutput_7( premul_0 );
    return _S488;
}
