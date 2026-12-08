struct Frame_std140_0
{
    @align(16) viewport_0 : vec2<f32>,
    @align(8) first_0 : u32,
    @align(4) lens_base_0 : u32,
    @align(16) pages_0 : array<vec4<u32>, i32(4)>,
    @align(16) page_extents_0 : array<vec4<f32>, i32(8)>,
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

fn page_extent_0( k_2 : u32) -> vec2<f32>
{
    var pair_0 : vec4<f32> = frame_0.page_extents_0[(k_2 >> (u32(1)))];
    var _S56 : vec2<f32>;
    if(((k_2 & (u32(1)))) == u32(0))
    {
        _S56 = pair_0.xy;
    }
    else
    {
        _S56 = pair_0.zw;
    }
    return _S56;
}

fn sample_lens_page_0( k_3 : u32,  uv_3 : vec2<f32>) -> vec4<f32>
{
    var lsize_0 : vec2<f32> = page_extent_0(k_3);
    var pw_0 : u32 = u32(1);
    var ph_0 : u32 = u32(1);
    var _S57 : bool;
    var use_0 : vec2<f32>;
    switch(k_3)
    {
    case u32(0):
        {
            {var dim = textureDimensions((page_0_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_0 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_0;
            }
            var _S58 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_0_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S58, use_0 - _S58) / psize_0), (0.0f)));
        }
    case u32(1):
        {
            {var dim = textureDimensions((page_1_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_1 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_1;
            }
            var _S59 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_1_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S59, use_0 - _S59) / psize_1), (0.0f)));
        }
    case u32(2):
        {
            {var dim = textureDimensions((page_2_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_2 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_2;
            }
            var _S60 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_2_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S60, use_0 - _S60) / psize_2), (0.0f)));
        }
    case u32(3):
        {
            {var dim = textureDimensions((page_3_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_3 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_3;
            }
            var _S61 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_3_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S61, use_0 - _S61) / psize_3), (0.0f)));
        }
    case u32(4):
        {
            {var dim = textureDimensions((page_4_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_4 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_4;
            }
            var _S62 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_4_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S62, use_0 - _S62) / psize_4), (0.0f)));
        }
    case u32(5):
        {
            {var dim = textureDimensions((page_5_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_5 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_5;
            }
            var _S63 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_5_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S63, use_0 - _S63) / psize_5), (0.0f)));
        }
    case u32(6):
        {
            {var dim = textureDimensions((page_6_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_6 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_6;
            }
            var _S64 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_6_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S64, use_0 - _S64) / psize_6), (0.0f)));
        }
    case u32(7):
        {
            {var dim = textureDimensions((page_7_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_7 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_7;
            }
            var _S65 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_7_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S65, use_0 - _S65) / psize_7), (0.0f)));
        }
    case u32(8):
        {
            {var dim = textureDimensions((page_8_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_8 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_8;
            }
            var _S66 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_8_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S66, use_0 - _S66) / psize_8), (0.0f)));
        }
    case u32(9):
        {
            {var dim = textureDimensions((page_9_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_9 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_9;
            }
            var _S67 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_9_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S67, use_0 - _S67) / psize_9), (0.0f)));
        }
    case u32(10):
        {
            {var dim = textureDimensions((page_10_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_10 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_10;
            }
            var _S68 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_10_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S68, use_0 - _S68) / psize_10), (0.0f)));
        }
    case u32(11):
        {
            {var dim = textureDimensions((page_11_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_11 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_11;
            }
            var _S69 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_11_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S69, use_0 - _S69) / psize_11), (0.0f)));
        }
    case u32(12):
        {
            {var dim = textureDimensions((page_12_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_12 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_12;
            }
            var _S70 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_12_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S70, use_0 - _S70) / psize_12), (0.0f)));
        }
    case u32(13):
        {
            {var dim = textureDimensions((page_13_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_13 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_13;
            }
            var _S71 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_13_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S71, use_0 - _S71) / psize_13), (0.0f)));
        }
    case u32(14):
        {
            {var dim = textureDimensions((page_14_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_14 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_14;
            }
            var _S72 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_14_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S72, use_0 - _S72) / psize_14), (0.0f)));
        }
    case u32(15):
        {
            {var dim = textureDimensions((page_15_0));((pw_0)) = dim.x;((ph_0)) = dim.y;};
            var psize_15 : vec2<f32> = vec2<f32>(f32(pw_0), f32(ph_0));
            if(((lsize_0.x) > 0.0f))
            {
                _S57 = ((lsize_0.y) > 0.0f);
            }
            else
            {
                _S57 = false;
            }
            if(_S57)
            {
                use_0 = lsize_0;
            }
            else
            {
                use_0 = psize_15;
            }
            var _S73 : vec2<f32> = vec2<f32>(0.5f);
            return (textureSampleLevel((page_15_0), (linear_sampler_0), (clamp(uv_3 * use_0, _S73, use_0 - _S73) / psize_15), (0.0f)));
        }
    default :
        {
            return vec4<f32>(0.0f);
        }
    }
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

fn lens_outline_0( _S74 : u32,  _S75 : vec2<f32>) -> f32
{
    var _S76 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S74].box_0.zw;
    var d_3 : f32 = rounded_box_0(_S75 - (instances_0[_S74].box_0.xy + _S76), _S76, instances_0[_S74].radii_0);
    var t_6 : f32 = (_S75.y - instances_0[_S74].c0_0.x) / instances_0[_S74].c0_0.z;
    var _S77 : f32 = instances_0[_S74].c0_0.y;
    var _S78 : bool;
    if((_S77 > 0.0f))
    {
        _S78 = ((abs(t_6)) < 1.0f);
    }
    else
    {
        _S78 = false;
    }
    var d_4 : f32;
    if(_S78)
    {
        var b_0 : f32 = 1.0f - t_6 * t_6;
        d_4 = d_3 + _S77 * b_0 * b_0;
    }
    else
    {
        d_4 = d_3;
    }
    return d_4;
}

fn lens_composite_0( _S79 : u32,  _S80 : vec2<f32>) -> vec4<f32>
{
    var region_0 : vec4<f32> = instances_0[_S79].p1_0;
    var reach_0 : f32 = instances_0[_S79].p0_0.x;
    var band_0 : f32 = instances_0[_S79].p0_0.y;
    var opacity_0 : f32 = instances_0[_S79].p0_0.z;
    var dither_0 : f32 = instances_0[_S79].p0_0.w;
    var vivid_0 : f32 = instances_0[_S79].p2_0.x;
    var scatter_0 : f32 = instances_0[_S79].p2_0.y;
    var rim_curve_0 : f32 = instances_0[_S79].p2_0.z;
    var _S81 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S79].box_0.zw;
    var centre_1 : vec2<f32> = instances_0[_S79].box_0.xy + _S81;
    var _S82 : vec2<f32> = vec2<f32>(0.0f);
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
    if(((instances_0[_S79].c0_0.y) > 0.0f))
    {
        var _S83 : f32 = lens_outline_0(_S79, _S80);
        const _S84 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
        const _S85 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
        var g_1 : vec2<f32> = vec2<f32>(lens_outline_0(_S79, _S80 + _S84) - lens_outline_0(_S79, _S80 - _S84), lens_outline_0(_S79, _S80 + _S85) - lens_outline_0(_S79, _S80 - _S85));
        var n_1 : f32 = length(g_1);
        if((n_1 > 0.0f))
        {
            d_5 = _S83 / n_1;
        }
        else
        {
            d_5 = _S83;
        }
        n_0 = n_1;
        g_0 = g_1;
    }
    else
    {
        var _S86 : vec4<f32> = instances_0[_S79].radii_0;
        var d_6 : f32 = rounded_box_0(_S80 - centre_1, _S81, instances_0[_S79].radii_0);
        var _S87 : bool;
        if(rim_active_0)
        {
            _S87 = ((- d_6) < band_0);
        }
        else
        {
            _S87 = false;
        }
        if(_S87)
        {
            const _S88 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S89 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_2 : vec2<f32> = vec2<f32>(rounded_box_0(_S80 + _S88 - centre_1, _S81, _S86) - rounded_box_0(_S80 - _S88 - centre_1, _S81, _S86), rounded_box_0(_S80 + _S89 - centre_1, _S81, _S86) - rounded_box_0(_S80 - _S89 - centre_1, _S81, _S86));
            d_5 = length(g_2);
            g_0 = g_2;
        }
        else
        {
            d_5 = 0.0f;
            g_0 = _S82;
        }
        var _S90 : f32 = d_5;
        d_5 = d_6;
        n_0 = _S90;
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
        var k_4 : f32 = clamp(1.0f - - d_5 / band_0, 0.0f, 1.0f);
        if((n_0 > 0.0f))
        {
            rim_active_0 = (k_4 > 0.0f);
        }
        else
        {
            rim_active_0 = false;
        }
        if(rim_active_0)
        {
            if((rim_curve_0 > 0.0f))
            {
                var local_0 : vec2<f32> = _S80 - centre_1;
                var _S91 : f32 = local_0.x;
                var r_corner_0 : f32;
                if((_S91 < 0.0f))
                {
                    if(((local_0.y) < 0.0f))
                    {
                        r_corner_0 = instances_0[_S79].radii_0.x;
                    }
                    else
                    {
                        r_corner_0 = instances_0[_S79].radii_0.w;
                    }
                }
                else
                {
                    if(((local_0.y) < 0.0f))
                    {
                        r_corner_0 = instances_0[_S79].radii_0.y;
                    }
                    else
                    {
                        r_corner_0 = instances_0[_S79].radii_0.z;
                    }
                }
                var _S92 : vec2<f32> = max(_S81 - vec2<f32>(min(r_corner_0, min(_S81.x, _S81.y))), _S82);
                var _S93 : f32 = _S92.x;
                var _S94 : f32 = _S92.y;
                var edge_pos_0 : f32;
                if((_S93 >= _S94))
                {
                    if((_S93 > 0.0f))
                    {
                        rim_active_0 = ((abs(_S91)) < _S93);
                    }
                    else
                    {
                        rim_active_0 = false;
                    }
                    if(rim_active_0)
                    {
                        edge_pos_0 = clamp(1.0f - abs(_S91) / max(_S93, 1.0f), 0.0f, 1.0f);
                    }
                    else
                    {
                        edge_pos_0 = 0.0f;
                    }
                }
                else
                {
                    if((_S94 > 0.0f))
                    {
                        rim_active_0 = ((abs(local_0.y)) < _S94);
                    }
                    else
                    {
                        rim_active_0 = false;
                    }
                    if(rim_active_0)
                    {
                        edge_pos_0 = clamp(1.0f - abs(local_0.y) / max(_S94, 1.0f), 0.0f, 1.0f);
                    }
                    else
                    {
                        edge_pos_0 = 0.0f;
                    }
                }
                var taper_0 : f32 = 1.0f - 0.44999998807907104f * rim_curve_0 * (edge_pos_0 * edge_pos_0 * (3.0f - 2.0f * edge_pos_0));
                var _S95 : f32 = k_4 * k_4;
                var _S96 : vec2<f32> = (vec2<f32>(0) - g_0) / vec2<f32>(n_0) * vec2<f32>(scatter_0) * vec2<f32>((mix(k_4, _S95, 0.5f * rim_curve_0) * taper_0));
                q_2 = _S80 + g_0 / vec2<f32>(n_0) * vec2<f32>(reach_0) * vec2<f32>((mix(_S95, _S95 * k_4, rim_curve_0) * taper_0));
                smear_0 = _S96;
            }
            else
            {
                var _S97 : vec2<f32> = vec2<f32>(k_4);
                var _S98 : vec2<f32> = (vec2<f32>(0) - g_0) / vec2<f32>(n_0) * vec2<f32>(scatter_0) * _S97;
                q_2 = _S80 + g_0 / vec2<f32>(n_0) * vec2<f32>(reach_0) * _S97 * _S97;
                smear_0 = _S98;
            }
        }
        else
        {
            q_2 = _S80;
            smear_0 = _S82;
        }
    }
    else
    {
        q_2 = _S80;
        smear_0 = _S82;
    }
    var slot_0 : u32 = find_page_0(instances_0[_S79].meta_0.y + frame_0.lens_base_0);
    var _S99 : vec2<f32> = region_0.xy;
    var _S100 : vec2<f32> = region_0.zw;
    var _S101 : vec3<f32> = sample_lens_page_0(slot_0, (q_2 - _S99) / _S100).xyz;
    var c_1 : vec3<f32>;
    if(((dot(smear_0, smear_0)) > 0.0f))
    {
        var s_3 : i32 = i32(1);
        c_1 = _S101;
        loop
        {
            if((s_3 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_2 : vec3<f32> = c_1 + sample_lens_page_0(slot_0, (q_2 + smear_0 * vec2<f32>((f32(s_3) / 7.0f)) - _S99) / _S100).xyz;
            s_3 = s_3 + i32(1);
            c_1 = c_2;
        }
        c_1 = c_1 / vec3<f32>(8.0f);
    }
    else
    {
        c_1 = _S101;
    }
    var _S102 : vec3<f32> = vec3<f32>(dot(c_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
    var coverage_0 : f32 = clamp(0.5f - d_5, 0.0f, 1.0f) * opacity_0;
    return vec4<f32>((mix(clamp(_S102 + (c_1 - _S102) * vec3<f32>((1.0f + vivid_0)), vec3<f32>(0.0f), vec3<f32>(1.0f)), instances_0[_S79].c1_0.xyz, vec3<f32>(instances_0[_S79].c1_0.w)) + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(_S80), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_0 / 255.0f))) * vec3<f32>(coverage_0), coverage_0);
}

@fragment
fn lens_main( _S103 : pixelInput_3, @builtin(position) position_4 : vec4<f32>) -> pixelOutput_3
{
    var _S104 : pixelOutput_3 = pixelOutput_3( lens_composite_0(_S103.index_5, position_4.xy) );
    return _S104;
}

fn safe_hypot_0( v_0 : vec2<f32>) -> f32
{
    var _S105 : f32 = max(abs(v_0.x), abs(v_0.y));
    var _S106 : f32;
    if((_S105 > 0.0f))
    {
        _S106 = _S105 * length(v_0 / vec2<f32>(_S105));
    }
    else
    {
        _S106 = 0.0f;
    }
    return _S106;
}

fn rounded_box_safe_0( local_1 : vec2<f32>,  half_size_1 : vec2<f32>,  radii_2 : vec4<f32>) -> f32
{
    var r_1 : f32;
    if(((local_1.x) < 0.0f))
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
    var q_3 : vec2<f32> = abs(local_1) - half_size_1 + vec2<f32>(r_1);
    return safe_hypot_0(max(q_3, vec2<f32>(0.0f))) + min(max(q_3.x, q_3.y), 0.0f) - r_1;
}

fn rounded_box_grad_0( local_2 : vec2<f32>,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  out_d_0 : ptr<function, f32>,  out_g_0 : ptr<function, vec2<f32>>)
{
    var _S107 : f32 = max(min(half_size_2.x, half_size_2.y), 0.0f);
    var _S108 : bool = ((local_2.x) < 0.0f);
    var r_2 : f32;
    if(_S108)
    {
        if(((local_2.y) < 0.0f))
        {
            r_2 = radii_3.x;
        }
        else
        {
            r_2 = radii_3.w;
        }
    }
    else
    {
        if(((local_2.y) < 0.0f))
        {
            r_2 = radii_3.y;
        }
        else
        {
            r_2 = radii_3.z;
        }
    }
    var r_3 : f32 = clamp(r_2, 0.0f, _S107);
    if(_S108)
    {
        r_2 = -1.0f;
    }
    else
    {
        r_2 = 1.0f;
    }
    var _S109 : f32;
    if(((local_2.y) < 0.0f))
    {
        _S109 = -1.0f;
    }
    else
    {
        _S109 = 1.0f;
    }
    var s_4 : vec2<f32> = vec2<f32>(r_2, _S109);
    var q_4 : vec2<f32> = abs(local_2) - half_size_2 + vec2<f32>(r_3);
    var _S110 : f32 = q_4.x;
    var _S111 : bool;
    if((_S110 > 0.0f))
    {
        _S111 = ((q_4.y) > 0.0f);
    }
    else
    {
        _S111 = false;
    }
    if(_S111)
    {
        var _S112 : f32 = max(_S110, q_4.y);
        if((_S112 > 9.9999998430674944e+17f))
        {
            var unit_scale_0 : vec2<f32> = q_4 / vec2<f32>(_S112);
            var len_0 : f32 = length(unit_scale_0);
            (*out_d_0) = _S112 * len_0 - r_3;
            (*out_g_0) = s_4 * (unit_scale_0 / vec2<f32>(len_0));
        }
        else
        {
            var len_1 : f32 = length(q_4);
            (*out_d_0) = len_1 - r_3;
            var _S113 : vec2<f32>;
            if((len_1 > 1.00000001168609742e-07f))
            {
                _S113 = s_4 * (q_4 / vec2<f32>(len_1));
            }
            else
            {
                _S113 = s_4 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_0) = _S113;
        }
    }
    else
    {
        var _S114 : f32 = q_4.y;
        if((_S110 > _S114))
        {
            (*out_d_0) = _S110 - r_3;
            (*out_g_0) = vec2<f32>(r_2, 0.0f);
        }
        else
        {
            if((_S114 > _S110))
            {
                (*out_d_0) = _S114 - r_3;
                (*out_g_0) = vec2<f32>(0.0f, _S109);
            }
            else
            {
                (*out_d_0) = _S110 - r_3;
                (*out_g_0) = s_4 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn dd_fold_safe_0( y_1 : f32,  fold_info_0 : vec4<f32>) -> bool
{
    var _S115 : f32 = fold_info_0.z;
    var _S116 : bool;
    if(((max(max(abs(y_1), abs(fold_info_0.x)), max(fold_info_0.y, _S115))) < 9.99999961690316245e+35f))
    {
        _S116 = (_S115 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S116 = false;
    }
    return _S116;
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
    var v_1 : vec2<f32> = dd_quick_two_sum_0(s_7.x, s_7.y + t_7.x);
    return dd_quick_two_sum_0(v_1.x, t_7.y + v_1.y);
}

fn dd_sub_0( a_7 : vec2<f32>,  b_4 : vec2<f32>) -> vec2<f32>
{
    return dd_add_0(a_7, vec2<f32>(- b_4.x, - b_4.y));
}

fn dd_gt_zero_0( a_8 : vec2<f32>) -> bool
{
    var _S117 : f32 = a_8.x;
    var _S118 : bool;
    if((_S117 > 0.0f))
    {
        _S118 = true;
    }
    else
    {
        if(_S117 == 0.0f)
        {
            _S118 = ((a_8.y) > 0.0f);
        }
        else
        {
            _S118 = false;
        }
    }
    return _S118;
}

fn dd_two_prod_0( a_9 : f32,  b_5 : f32) -> vec2<f32>
{
    var p_2 : f32 = a_9 * b_5;
    return vec2<f32>(p_2, fma(a_9, b_5, - p_2));
}

fn dd_mul_0( a_10 : vec2<f32>,  b_6 : vec2<f32>) -> vec2<f32>
{
    var _S119 : f32 = a_10.x;
    var _S120 : f32 = b_6.x;
    var p_3 : vec2<f32> = dd_two_prod_0(_S119, _S120);
    return dd_quick_two_sum_0(p_3.x, p_3.y + fma(_S119, b_6.y, a_10.y * _S120));
}

fn dd_div_0( a_11 : vec2<f32>,  b_7 : vec2<f32>) -> vec2<f32>
{
    var _S121 : f32 = b_7.x;
    var q1_0 : f32 = a_11.x / _S121;
    var r_4 : vec2<f32> = dd_sub_0(a_11, dd_mul_0(dd_from_0(q1_0), b_7));
    var q2_0 : f32 = r_4.x / _S121;
    return dd_add_0(dd_quick_two_sum_0(q1_0, q2_0), dd_from_0(dd_sub_0(r_4, dd_mul_0(dd_from_0(q2_0), b_7)).x / _S121));
}

fn dd_fold_eval_0( y_2 : f32,  fold_info_1 : vec4<f32>,  out_w_0 : ptr<function, vec2<f32>>,  out_w1_0 : ptr<function, vec2<f32>>,  out_omt2_0 : ptr<function, vec2<f32>>,  out_abs_t_0 : ptr<function, f32>,  out_sgn_0 : ptr<function, f32>) -> bool
{
    var _S122 : vec2<f32> = vec2<f32>(0.0f);
    (*out_w_0) = _S122;
    (*out_w1_0) = _S122;
    (*out_omt2_0) = _S122;
    (*out_abs_t_0) = 0.0f;
    (*out_sgn_0) = 1.0f;
    var neg_0 : bool;
    if(((abs(y_2)) < 6.5536e+04f))
    {
        neg_0 = ((abs(fold_info_1.x)) < 6.5536e+04f);
    }
    else
    {
        neg_0 = false;
    }
    if(neg_0)
    {
        neg_0 = ((abs(y_2 - fold_info_1.x)) > (fold_info_1.z + 1.0f));
    }
    else
    {
        neg_0 = false;
    }
    if(neg_0)
    {
        return false;
    }
    var df_0 : vec2<f32> = dd_sub_0(dd_from_0(y_2), dd_from_0(fold_info_1.x));
    var _S123 : f32 = df_0.x;
    if((_S123 < 0.0f))
    {
        neg_0 = true;
    }
    else
    {
        if(_S123 == 0.0f)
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
        adf_0 = vec2<f32>(- _S123, - df_0.y);
    }
    else
    {
        adf_0 = df_0;
    }
    var _S124 : f32 = fold_info_1.z;
    var _S125 : vec2<f32> = dd_from_0(_S124);
    var rem_0 : vec2<f32> = dd_sub_0(_S125, adf_0);
    if(!dd_gt_zero_0(rem_0))
    {
        return false;
    }
    var om_t_0 : vec2<f32> = dd_div_0(rem_0, _S125);
    var _S126 : vec2<f32> = dd_mul_0(om_t_0, dd_sub_0(dd_from_0(2.0f), om_t_0));
    (*out_omt2_0) = _S126;
    var _S127 : vec2<f32> = dd_mul_0(dd_from_0(fold_info_1.y), _S126);
    (*out_w1_0) = _S127;
    (*out_w_0) = dd_mul_0(_S127, (*out_omt2_0));
    (*out_abs_t_0) = clamp(adf_0.x / _S124, 0.0f, 1.0f);
    var _S128 : f32;
    if(neg_0)
    {
        _S128 = -1.0f;
    }
    else
    {
        _S128 = 1.0f;
    }
    (*out_sgn_0) = _S128;
    return true;
}

fn folded_smooth_row_dist_0( d_side_0 : f32,  py_0 : f32,  y_3 : f32,  fold_info_2 : vec4<f32>) -> f32
{
    var df_1 : f32 = y_3 - fold_info_2.x;
    var _S129 : f32 = fold_info_2.z;
    var w_0 : f32;
    if(((abs(df_1)) < _S129))
    {
        var t_8 : f32 = df_1 / _S129;
        var omt2_0 : f32 = 1.0f - t_8 * t_8;
        w_0 = fold_info_2.y * omt2_0 * omt2_0;
    }
    else
    {
        w_0 = 0.0f;
    }
    return length(vec2<f32>(max(0.0f, d_side_0 + w_0), y_3 - py_0));
}

fn folded_smooth_side_0( d_side_1 : f32,  py_1 : f32,  a0_0 : f32,  b0_0 : f32,  fold_info_3 : vec4<f32>) -> f32
{
    var _S130 : f32 = fold_info_3.z;
    var _S131 : f32 = 1.0f / _S130;
    var y_4 : f32 = clamp(py_1, a0_0, b0_0);
    var a_12 : f32 = a0_0;
    var b_8 : f32 = b0_0;
    var it_0 : i32 = i32(0);
    loop
    {
        if((it_0 < i32(5)))
        {
        }
        else
        {
            break;
        }
        var df_2 : f32 = y_4 - fold_info_3.x;
        var w_1 : f32;
        var wp_0 : f32;
        var wpp_0 : f32;
        if(((abs(df_2)) < _S130))
        {
            var t_9 : f32 = df_2 * _S131;
            var omt2_1 : f32 = 1.0f - t_9 * t_9;
            var _S132 : f32 = fold_info_3.y;
            var _S133 : f32 = -4.0f * _S132 * t_9 * omt2_1 * _S131;
            var _S134 : f32 = 4.0f * _S132 * (3.0f * t_9 * t_9 - 1.0f) * (_S131 * _S131);
            w_1 = _S132 * omt2_1 * omt2_1;
            wp_0 = _S133;
            wpp_0 = _S134;
        }
        else
        {
            w_1 = 0.0f;
            wp_0 = 0.0f;
            wpp_0 = 0.0f;
        }
        var phi_0 : f32 = d_side_1 + w_1;
        var _S135 : bool = (phi_0 > 0.0f);
        var g_3 : f32;
        if(_S135)
        {
            g_3 = phi_0 * wp_0 + (y_4 - py_1);
        }
        else
        {
            g_3 = y_4 - py_1;
        }
        var gp_0 : f32;
        if(_S135)
        {
            gp_0 = 1.0f + wp_0 * wp_0 + phi_0 * wpp_0;
        }
        else
        {
            gp_0 = 1.0f;
        }
        if((g_3 > 0.0f))
        {
            b_8 = y_4;
        }
        else
        {
            a_12 = y_4;
        }
        var yn_0 : f32 = y_4 - g_3 / max(gp_0, 0.25f);
        var _S136 : bool;
        if((yn_0 < a_12))
        {
            _S136 = true;
        }
        else
        {
            _S136 = (yn_0 > b_8);
        }
        if(_S136)
        {
            y_4 = 0.5f * (a_12 + b_8);
        }
        else
        {
            y_4 = yn_0;
        }
        it_0 = it_0 + i32(1);
    }
    return min(folded_smooth_row_dist_0(d_side_1, py_1, y_4, fold_info_3), min(folded_smooth_row_dist_0(d_side_1, py_1, a0_0, fold_info_3), folded_smooth_row_dist_0(d_side_1, py_1, b0_0, fold_info_3)));
}

fn folded_exterior_dist_aa_smooth_0( p_4 : vec2<f32>,  centre_2 : vec2<f32>,  half_size_3 : vec2<f32>,  radii_4 : vec4<f32>,  fold_info_4 : vec4<f32>,  out_d_1 : ptr<function, f32>) -> bool
{
    (*out_d_1) = 1.0f;
    var _S137 : f32 = p_4.y;
    var _S138 : bool;
    if(((abs(_S137)) < 6.5536e+04f))
    {
        _S138 = ((abs(fold_info_4.x)) < 6.5536e+04f);
    }
    else
    {
        _S138 = false;
    }
    if(_S138)
    {
        _S138 = ((fold_info_4.y) < (half_size_3.x));
    }
    else
    {
        _S138 = false;
    }
    if(_S138)
    {
        _S138 = ((fold_info_4.z) >= 1.0f);
    }
    else
    {
        _S138 = false;
    }
    if(_S138)
    {
        var _S139 : f32 = fold_info_4.z;
        _S138 = ((8.0f * fold_info_4.y) <= (0.5f * _S139 * _S139));
    }
    else
    {
        _S138 = false;
    }
    if(_S138)
    {
        _S138 = ((1.5399999618530273f * fold_info_4.y) <= (fold_info_4.z));
    }
    else
    {
        _S138 = false;
    }
    if(!_S138)
    {
        return false;
    }
    var _S140 : f32 = centre_2.y;
    var _S141 : f32 = half_size_3.y;
    var _S142 : f32 = max(_S140 - _S141, _S137 - 0.5f);
    var _S143 : f32 = min(_S140 + _S141, _S137 + 0.5f);
    if((_S143 < _S142))
    {
        (*out_d_1) = 1.0f;
        return true;
    }
    var _S144 : f32 = half_size_3.x;
    var r_5 : vec4<f32> = clamp(radii_4, vec4<f32>(0.0f), vec4<f32>(min(_S144, _S141)));
    var _S145 : f32 = fold_info_4.y;
    var y_bot_0 : f32 = _S140 + (_S141 - max(max(r_5.z, r_5.w), _S145));
    if((_S142 < (_S140 - (_S141 - max(max(r_5.x, r_5.y), _S145)))))
    {
        _S138 = true;
    }
    else
    {
        _S138 = (_S143 > y_bot_0);
    }
    if(_S138)
    {
        return false;
    }
    var d_side_2 : f32 = abs(p_4.x - centre_2.x) - _S144;
    var _S146 : f32 = fold_info_4.x;
    var best_0 : f32;
    if((_S142 <= _S146))
    {
        best_0 = min(1.0e+09f, folded_smooth_side_0(d_side_2, _S137, _S142, min(_S143, _S146), fold_info_4));
    }
    else
    {
        best_0 = 1.0e+09f;
    }
    if((_S143 >= _S146))
    {
        best_0 = min(best_0, folded_smooth_side_0(d_side_2, _S137, max(_S142, _S146), _S143, fold_info_4));
    }
    if((best_0 < 1.0e+08f))
    {
    }
    else
    {
        best_0 = 1.0f;
    }
    (*out_d_1) = best_0;
    return true;
}

fn folded_peak_s_dd_0( span_0 : f32,  waist_0 : f32) -> vec2<f32>
{
    const s_max_0 : vec2<f32> = vec2<f32>(0.42264974117279053f, -1.03624167024918279e-08f);
    const g_max_0 : vec2<f32> = vec2<f32>(0.38490018248558044f, -3.02582980893362219e-09f);
    var _S147 : bool;
    if(((max(span_0, waist_0)) < 9.99999961690316245e+35f))
    {
        _S147 = ((min(span_0, waist_0)) >= 1.00000000317107685e-30f);
    }
    else
    {
        _S147 = false;
    }
    var i_0 : i32;
    if(!_S147)
    {
        var target_0 : f32 = 0.25f * span_0 / waist_0;
        if((target_0 > 0.0f))
        {
            _S147 = (target_0 < 0.38490018248558044f);
        }
        else
        {
            _S147 = false;
        }
        if(!_S147)
        {
            return dd_from_0(0.0f);
        }
        var _S148 : f32 = min(1.125f * target_0, 0.42264974117279053f);
        var lo_2 : f32 = 0.5f * target_0;
        var hi_2 : f32 = _S148;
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
        _S147 = true;
    }
    else
    {
        _S147 = !dd_gt_zero_0(dd_sub_0(g_max_0, target_1));
    }
    if(_S147)
    {
        return dd_from_0(0.0f);
    }
    var _S149 : vec2<f32> = vec2<f32>(0.5f);
    var _S150 : vec2<f32> = _S149 * target_1;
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
    var lo_3 : vec2<f32> = _S150;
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
        var mid_1 : vec2<f32> = _S149 * dd_add_0(lo_3, hi_4);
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
    return _S149 * dd_add_0(lo_3, hi_4);
}

struct FoldedCrit_0
{
     c0_2 : f32,
     c1_2 : f32,
     c2_0 : f32,
     c3_0 : f32,
     c4_0 : f32,
     c5_0 : f32,
     c6_0 : f32,
     c7_0 : f32,
     c8_0 : f32,
     c9_0 : f32,
     c10_0 : f32,
     c11_0 : f32,
     c12_0 : f32,
     c13_0 : f32,
     c14_0 : f32,
     c15_0 : f32,
     c16_0 : f32,
     c17_0 : f32,
     c18_0 : f32,
     c19_0 : f32,
     c20_0 : f32,
};

fn folded_build_crit_0( p_5 : vec2<f32>,  lo_4 : f32,  hi_5 : f32,  centre_3 : vec2<f32>,  half_size_4 : vec2<f32>,  radii_5 : vec4<f32>,  fold_info_5 : vec4<f32>) -> FoldedCrit_0
{
    var _S151 : f32 = half_size_4.x;
    var _S152 : f32 = half_size_4.y;
    var r_6 : vec4<f32> = clamp(radii_5, vec4<f32>(0.0f), vec4<f32>(min(_S151, _S152)));
    var _S153 : f32 = fold_info_5.z;
    var _S154 : f32 = fold_info_5.y;
    var s_peak_0 : vec2<f32>;
    if(((0.25f * _S153) < (0.38490018248558044f * _S154)))
    {
        s_peak_0 = folded_peak_s_dd_0(_S153, _S154);
    }
    else
    {
        s_peak_0 = dd_from_0(0.0f);
    }
    var _S155 : bool;
    if((_S154 > _S151))
    {
        _S155 = (_S151 >= 0.0f);
    }
    else
    {
        _S155 = false;
    }
    var s_width_0 : f32;
    if(_S155)
    {
        var u_0 : f32 = sqrt(_S151 / _S154);
        s_width_0 = u_0 / (1.0f + sqrt(max(1.0f - u_0, 0.0f)));
    }
    else
    {
        s_width_0 = 0.0f;
    }
    var rem_x_0 : f32 = _S151 - abs(p_5.x - centre_3.x);
    if((rem_x_0 > 0.0f))
    {
        _S155 = (rem_x_0 < _S154);
    }
    else
    {
        _S155 = false;
    }
    var s_dx0_0 : f32;
    if(_S155)
    {
        var u_1 : f32 = sqrt(rem_x_0 / _S154);
        s_dx0_0 = u_1 / (1.0f + sqrt(max(1.0f - u_1, 0.0f)));
    }
    else
    {
        s_dx0_0 = 0.0f;
    }
    var _S156 : f32 = fold_info_5.x;
    var edge_lo_f_0 : f32 = _S156 - _S153;
    var edge_hi_f_0 : f32 = _S156 + _S153;
    var _S157 : f32 = _S153 * s_peak_0.x;
    var _S158 : f32 = edge_lo_f_0 + _S157;
    var _S159 : f32 = edge_hi_f_0 - _S157;
    var _S160 : f32 = _S153 * s_width_0;
    var _S161 : f32 = edge_lo_f_0 + _S160;
    var _S162 : f32 = edge_hi_f_0 - _S160;
    var _S163 : f32 = _S153 * s_dx0_0;
    var _S164 : f32 = edge_lo_f_0 + _S163;
    var _S165 : f32 = edge_hi_f_0 - _S163;
    if(((max(abs(_S156), _S153)) < 9.99999961690316245e+35f))
    {
        _S155 = (_S153 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S155 = false;
    }
    var edge_lo_f_1 : f32;
    var edge_hi_f_1 : f32;
    var peak_lo_0 : f32;
    var peak_hi_0 : f32;
    var width_lo_0 : f32;
    var width_hi_0 : f32;
    var dx0_lo_0 : f32;
    var dx0_hi_0 : f32;
    if(_S155)
    {
        var _S166 : vec2<f32> = dd_from_0(_S156);
        var _S167 : vec2<f32> = dd_from_0(_S153);
        var edge_lo_0 : vec2<f32> = dd_sub_0(_S166, _S167);
        var edge_hi_0 : vec2<f32> = dd_add_0(_S166, _S167);
        var d_peak_0 : vec2<f32> = dd_mul_0(_S167, s_peak_0);
        var d_width_0 : vec2<f32> = dd_mul_0(_S167, dd_from_0(s_width_0));
        var d_dx0_0 : vec2<f32> = dd_mul_0(_S167, dd_from_0(s_dx0_0));
        var _S168 : f32 = edge_hi_0.x;
        var _S169 : f32 = dd_add_0(edge_lo_0, d_peak_0).x;
        var _S170 : f32 = dd_sub_0(edge_hi_0, d_peak_0).x;
        var _S171 : f32 = dd_add_0(edge_lo_0, d_width_0).x;
        var _S172 : f32 = dd_sub_0(edge_hi_0, d_width_0).x;
        var _S173 : f32 = dd_add_0(edge_lo_0, d_dx0_0).x;
        var _S174 : f32 = dd_sub_0(edge_hi_0, d_dx0_0).x;
        edge_lo_f_1 = edge_lo_0.x;
        edge_hi_f_1 = _S168;
        peak_lo_0 = _S169;
        peak_hi_0 = _S170;
        width_lo_0 = _S171;
        width_hi_0 = _S172;
        dx0_lo_0 = _S173;
        dx0_hi_0 = _S174;
    }
    else
    {
        edge_lo_f_1 = edge_lo_f_0;
        edge_hi_f_1 = edge_hi_f_0;
        peak_lo_0 = _S158;
        peak_hi_0 = _S159;
        width_lo_0 = _S161;
        width_hi_0 = _S162;
        dx0_lo_0 = _S164;
        dx0_hi_0 = _S165;
    }
    var sh_y_0 : f32;
    if((_S152 > _S151))
    {
        sh_y_0 = _S152 - _S151;
    }
    else
    {
        sh_y_0 = 0.0f;
    }
    var cr_0 : FoldedCrit_0;
    cr_0.c0_2 = p_5.y;
    var _S175 : f32 = centre_3.y;
    cr_0.c1_2 = _S175;
    cr_0.c2_0 = _S175 - sh_y_0;
    cr_0.c3_0 = _S175 + sh_y_0;
    cr_0.c4_0 = _S156;
    cr_0.c5_0 = edge_lo_f_1;
    cr_0.c6_0 = edge_hi_f_1;
    var _S176 : f32 = _S153 * 0.57735025882720947f;
    cr_0.c7_0 = _S156 - _S176;
    cr_0.c8_0 = _S156 + _S176;
    cr_0.c9_0 = peak_lo_0;
    cr_0.c10_0 = peak_hi_0;
    cr_0.c11_0 = width_lo_0;
    cr_0.c12_0 = width_hi_0;
    cr_0.c13_0 = dx0_lo_0;
    cr_0.c14_0 = dx0_hi_0;
    cr_0.c15_0 = _S175 - (_S152 - r_6.x);
    cr_0.c16_0 = _S175 - (_S152 - r_6.y);
    cr_0.c17_0 = _S175 + (_S152 - r_6.z);
    cr_0.c18_0 = _S175 + (_S152 - r_6.w);
    cr_0.c19_0 = lo_4;
    cr_0.c20_0 = hi_5;
    return cr_0;
}

fn folded_crit_at_0( cr_1 : FoldedCrit_0,  idx_0 : i32) -> f32
{
    var _S177 : f32;
    if((idx_0 < i32(10)))
    {
        if((idx_0 < i32(5)))
        {
            if(idx_0 == i32(0))
            {
                _S177 = cr_1.c0_2;
            }
            else
            {
                if(idx_0 == i32(1))
                {
                    _S177 = cr_1.c1_2;
                }
                else
                {
                    if(idx_0 == i32(2))
                    {
                        _S177 = cr_1.c2_0;
                    }
                    else
                    {
                        if(idx_0 == i32(3))
                        {
                            _S177 = cr_1.c3_0;
                        }
                        else
                        {
                            _S177 = cr_1.c4_0;
                        }
                    }
                }
            }
            return _S177;
        }
        if(idx_0 == i32(5))
        {
            _S177 = cr_1.c5_0;
        }
        else
        {
            if(idx_0 == i32(6))
            {
                _S177 = cr_1.c6_0;
            }
            else
            {
                if(idx_0 == i32(7))
                {
                    _S177 = cr_1.c7_0;
                }
                else
                {
                    if(idx_0 == i32(8))
                    {
                        _S177 = cr_1.c8_0;
                    }
                    else
                    {
                        _S177 = cr_1.c9_0;
                    }
                }
            }
        }
        return _S177;
    }
    if((idx_0 < i32(15)))
    {
        if(idx_0 == i32(10))
        {
            _S177 = cr_1.c10_0;
        }
        else
        {
            if(idx_0 == i32(11))
            {
                _S177 = cr_1.c11_0;
            }
            else
            {
                if(idx_0 == i32(12))
                {
                    _S177 = cr_1.c12_0;
                }
                else
                {
                    if(idx_0 == i32(13))
                    {
                        _S177 = cr_1.c13_0;
                    }
                    else
                    {
                        _S177 = cr_1.c14_0;
                    }
                }
            }
        }
        return _S177;
    }
    if((idx_0 < i32(18)))
    {
        if(idx_0 == i32(15))
        {
            _S177 = cr_1.c15_0;
        }
        else
        {
            if(idx_0 == i32(16))
            {
                _S177 = cr_1.c16_0;
            }
            else
            {
                _S177 = cr_1.c17_0;
            }
        }
        return _S177;
    }
    if(idx_0 == i32(18))
    {
        _S177 = cr_1.c18_0;
    }
    else
    {
        if(idx_0 == i32(19))
        {
            _S177 = cr_1.c19_0;
        }
        else
        {
            _S177 = cr_1.c20_0;
        }
    }
    return _S177;
}

fn dd_ge_zero_0( a_13 : vec2<f32>) -> bool
{
    var _S178 : f32 = a_13.x;
    var _S179 : bool;
    if((_S178 > 0.0f))
    {
        _S179 = true;
    }
    else
    {
        if(_S178 == 0.0f)
        {
            _S179 = ((a_13.y) >= 0.0f);
        }
        else
        {
            _S179 = false;
        }
    }
    return _S179;
}

fn folded_side_ext_dd_0( ay_dd_0 : vec2<f32>,  half_x_0 : f32,  half_y_0 : f32,  r_s_0 : f32,  w_dd_0 : vec2<f32>) -> f32
{
    var _S180 : vec2<f32> = dd_from_0(r_s_0);
    var qy_dd_0 : vec2<f32> = dd_sub_0(ay_dd_0, dd_sub_0(dd_from_0(half_y_0), _S180));
    if(!dd_gt_zero_0(qy_dd_0))
    {
        var slack_0 : vec2<f32> = dd_sub_0(dd_from_0(half_x_0), w_dd_0);
        var _S181 : f32;
        if(dd_ge_zero_0(slack_0))
        {
            _S181 = max(slack_0.x, 0.0f);
        }
        else
        {
            _S181 = -1.0f;
        }
        return _S181;
    }
    var rw_dd_0 : vec2<f32> = dd_sub_0(_S180, w_dd_0);
    var slack_1 : vec2<f32> = dd_sub_0(rw_dd_0, qy_dd_0);
    if(!dd_ge_zero_0(slack_1))
    {
        return -1.0f;
    }
    return half_x_0 - r_s_0 + sqrt(max(slack_1.x, 0.0f) * max(dd_add_0(rw_dd_0, qy_dd_0).x, 0.0f));
}

fn folded_row_dist_0( px_0 : f32,  py_2 : f32,  y_5 : f32,  centre_4 : vec2<f32>,  half_size_5 : vec2<f32>,  radii_6 : vec4<f32>,  fold_info_6 : vec4<f32>) -> f32
{
    var _S182 : f32 = half_size_5.x;
    var _S183 : f32 = half_size_5.y;
    var _S184 : f32 = min(_S182, _S183);
    var use_dd_0 : bool;
    if(dd_fold_safe_0(y_5, fold_info_6))
    {
        use_dd_0 = ((max(max(abs(centre_4.y), _S183), _S182)) <= 9.99999986991104e+14f);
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
        var _S185 : bool = dd_fold_eval_0(y_5, fold_info_6, &(w_dd_1), &(dummy_w1_0), &(dummy_omt2_0), &(dummy_abs_t_0), &(dummy_sgn_0));
        var ly_dd_0 : vec2<f32> = dd_sub_0(dd_from_0(y_5), dd_from_0(centre_4.y));
        var _S186 : f32 = ly_dd_0.x;
        var neg_ly_0 : bool;
        if((_S186 < 0.0f))
        {
            neg_ly_0 = true;
        }
        else
        {
            if(_S186 == 0.0f)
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
            ay_dd_1 = vec2<f32>(- _S186, - ly_dd_0.y);
        }
        else
        {
            ay_dd_1 = ly_dd_0;
        }
        if(!dd_ge_zero_0(dd_sub_0(dd_sub_0(dd_from_0(_S183), ay_dd_1), w_dd_1)))
        {
            return 1.0e+09f;
        }
        if(neg_ly_0)
        {
            dx_0 = radii_6.x;
        }
        else
        {
            dx_0 = radii_6.w;
        }
        var r_l_0 : f32 = clamp(dx_0, 0.0f, _S184);
        if(neg_ly_0)
        {
            dx_0 = radii_6.y;
        }
        else
        {
            dx_0 = radii_6.z;
        }
        var _S187 : f32 = folded_side_ext_dd_0(ay_dd_1, _S182, _S183, clamp(dx_0, 0.0f, _S184), w_dd_1);
        ext_l_0 = folded_side_ext_dd_0(ay_dd_1, _S182, _S183, r_l_0, w_dd_1);
        ext_r_0 = _S187;
    }
    else
    {
        var df_3 : f32 = y_5 - fold_info_6.x;
        var _S188 : f32 = fold_info_6.z;
        if(((abs(df_3)) < _S188))
        {
            var dt_0 : f32 = df_3 / _S188;
            var omt2_2 : f32 = 1.0f - dt_0 * dt_0;
            dx_0 = fold_info_6.y * omt2_2 * omt2_2;
        }
        else
        {
            dx_0 = 0.0f;
        }
        var ly_0 : f32 = y_5 - centre_4.y;
        var ay_0 : f32 = abs(ly_0);
        if((ay_0 > (_S183 - dx_0)))
        {
            return 1.0e+09f;
        }
        var _S189 : bool = (ly_0 < 0.0f);
        if(_S189)
        {
            ext_l_0 = radii_6.x;
        }
        else
        {
            ext_l_0 = radii_6.w;
        }
        var r_l_1 : f32 = clamp(ext_l_0, 0.0f, _S184);
        if(_S189)
        {
            ext_l_0 = radii_6.y;
        }
        else
        {
            ext_l_0 = radii_6.z;
        }
        var r_r_0 : f32 = clamp(ext_l_0, 0.0f, _S184);
        var _S190 : f32 = _S183 - r_l_1;
        if((ay_0 <= _S190))
        {
            if((_S182 >= dx_0))
            {
                ext_l_0 = _S182 - dx_0;
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        else
        {
            var qy_0 : f32 = ay_0 - _S190;
            var rw_0 : f32 = r_l_1 - dx_0;
            if((rw_0 >= qy_0))
            {
                ext_l_0 = _S182 - r_l_1 + sqrt(max((rw_0 - qy_0) * (rw_0 + qy_0), 0.0f));
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        var _S191 : f32 = _S183 - r_r_0;
        if((ay_0 <= _S191))
        {
            if((_S182 >= dx_0))
            {
                ext_r_0 = _S182 - dx_0;
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
        else
        {
            var qy_1 : f32 = ay_0 - _S191;
            var rw_1 : f32 = r_r_0 - dx_0;
            if((rw_1 >= qy_1))
            {
                ext_r_0 = _S182 - r_r_0 + sqrt(max((rw_1 - qy_1) * (rw_1 + qy_1), 0.0f));
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
    }
    var lx_0 : f32 = px_0 - centre_4.x;
    if((ext_l_0 >= 0.0f))
    {
        var _S192 : f32 = - ext_l_0;
        if((lx_0 < _S192))
        {
            dx_0 = _S192 - lx_0;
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
        dx_0 = length(vec2<f32>(dx_0, y_5 - py_2));
    }
    return dx_0;
}

fn folded_refine_bracket_0( a_14 : f32,  b_9 : f32,  fa_0 : f32,  fb_0 : f32,  px_1 : f32,  py_3 : f32,  centre_5 : vec2<f32>,  half_size_6 : vec2<f32>,  radii_7 : vec4<f32>,  fold_info_7 : vec4<f32>) -> f32
{
    var _S193 : f32 = b_9 - a_14;
    if((_S193 <= 9.99999997475242708e-07f))
    {
        return min(fa_0, fb_0);
    }
    var _S194 : f32 = 0.6180340051651001f * _S193;
    var c_3 : f32 = b_9 - _S194;
    var d_7 : f32 = a_14 + _S194;
    var fc_0 : f32 = folded_row_dist_0(px_1, py_3, c_3, centre_5, half_size_6, radii_7, fold_info_7);
    var fd_0 : f32 = folded_row_dist_0(px_1, py_3, d_7, centre_5, half_size_6, radii_7, fold_info_7);
    var _S195 : f32 = min(min(fa_0, fb_0), min(fc_0, fd_0));
    var fc_1 : f32 = fc_0;
    var fd_1 : f32 = fd_0;
    var _S196 : f32 = fa_0;
    var _S197 : f32 = fb_0;
    var d_8 : f32 = d_7;
    var c_4 : f32 = c_3;
    var _S198 : f32 = a_14;
    var _S199 : f32 = b_9;
    var best_1 : f32 = _S195;
    var it_1 : i32 = i32(0);
    loop
    {
        if((it_1 < i32(16)))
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
            var _S200 : bool;
            if(go_left_0)
            {
                _S200 = (_S196 < _S197);
            }
            else
            {
                _S200 = false;
            }
            go_left_0 = _S200;
        }
        var y_next_0 : f32;
        var fc_2 : f32;
        if(go_left_0)
        {
            var c_5 : f32 = d_8 - 0.6180340051651001f * (d_8 - _S198);
            var _S201 : f32 = d_8;
            y_next_0 = c_5;
            fc_2 = fc_1;
            _S197 = fd_1;
            d_8 = c_4;
            c_4 = c_5;
            _S199 = _S201;
        }
        else
        {
            var d_9 : f32 = c_4 + 0.6180340051651001f * (_S199 - c_4);
            var _S202 : f32 = d_8;
            var _S203 : f32 = c_4;
            y_next_0 = d_9;
            fc_2 = fd_1;
            _S196 = fc_1;
            d_8 = d_9;
            c_4 = _S202;
            _S198 = _S203;
        }
        var f_next_0 : f32 = folded_row_dist_0(px_1, py_3, y_next_0, centre_5, half_size_6, radii_7, fold_info_7);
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
        var _S204 : f32 = min(best_1, f_next_0);
        var _S205 : i32 = it_1 + i32(1);
        best_1 = _S204;
        it_1 = _S205;
    }
    return best_1;
}

fn folded_refine_around_0( best_y_0 : f32,  best_d_0 : f32,  left_y_0 : f32,  right_y_0 : f32,  p_6 : vec2<f32>,  centre_6 : vec2<f32>,  half_size_7 : vec2<f32>,  radii_8 : vec4<f32>,  fold_info_8 : vec4<f32>) -> f32
{
    var best_2 : f32 = best_d_0;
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
        var _S206 : bool = side_0 == i32(0);
        var ya_0 : f32;
        if(_S206)
        {
            ya_0 = left_y_0;
        }
        else
        {
            ya_0 = best_y_0;
        }
        var yb_0 : f32;
        if(_S206)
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
            if(_S206)
            {
                y_end_0 = left_y_0;
            }
            else
            {
                y_end_0 = right_y_0;
            }
            var _S207 : f32 = p_6.x;
            var _S208 : f32 = p_6.y;
            var f_end_0 : f32 = folded_row_dist_0(_S207, _S208, y_end_0, centre_6, half_size_7, radii_8, fold_info_8);
            var fa_1 : f32;
            if(_S206)
            {
                fa_1 = f_end_0;
            }
            else
            {
                fa_1 = best_d_0;
            }
            var fb_1 : f32;
            if(_S206)
            {
                fb_1 = best_d_0;
            }
            else
            {
                fb_1 = f_end_0;
            }
            best_2 = min(best_2, folded_refine_bracket_0(ya_0, yb_0, fa_1, fb_1, _S207, _S208, centre_6, half_size_7, radii_8, fold_info_8));
        }
        side_0 = side_0 + i32(1);
    }
    return best_2;
}

fn folded_exterior_dist_aa_0( p_7 : vec2<f32>,  centre_7 : vec2<f32>,  half_size_8 : vec2<f32>,  radii_9 : vec4<f32>,  fold_info_9 : vec4<f32>) -> f32
{
    var best_lo_d_0 : f32;
    var best_lo_y_0 : f32;
    var best_hi_d_0 : f32;
    var best_hi_y_0 : f32;
    var y_6 : f32;
    var run_s_0 : bool;
    var _S209 : bool;
    var _S210 : bool;
    var bd_0 : f32;
    var ly_1 : f32;
    var ry_0 : f32;
    var _S211 : f32 = centre_7.y;
    var _S212 : f32 = half_size_8.y;
    var _S213 : f32 = p_7.y;
    var _S214 : f32 = max(_S211 - _S212, _S213 - 0.5f);
    var _S215 : f32 = min(_S211 + _S212, _S213 + 0.5f);
    if((_S215 < _S214))
    {
        return 1.0e+09f;
    }
    var _S216 : FoldedCrit_0 = folded_build_crit_0(p_7, _S214, _S215, centre_7, half_size_8, radii_9, fold_info_9);
    var best_lo_d_1 : f32 = 1.0e+09f;
    var best_hi_d_1 : f32 = 1.0e+09f;
    var best_lo_y_1 : f32 = _S214;
    var best_hi_y_1 : f32 = _S215;
    var k_5 : i32 = i32(0);
    loop
    {
        if((k_5 < i32(38)))
        {
        }
        else
        {
            break;
        }
        if((k_5 <= i32(16)))
        {
            y_6 = _S214 + (_S215 - _S214) * (f32(k_5) / 16.0f);
        }
        else
        {
            y_6 = folded_crit_at_0(_S216, k_5 - i32(17));
        }
        if((y_6 >= _S214))
        {
            run_s_0 = (y_6 <= _S215);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            var d_10 : f32 = folded_row_dist_0(p_7.x, _S213, y_6, centre_7, half_size_8, radii_9, fold_info_9);
            var _S217 : f32 = fold_info_9.x;
            if((y_6 <= _S217))
            {
                _S209 = (d_10 < best_lo_d_1);
            }
            else
            {
                _S209 = false;
            }
            if(_S209)
            {
                best_lo_d_0 = d_10;
                best_lo_y_0 = y_6;
            }
            else
            {
                best_lo_d_0 = best_lo_d_1;
                best_lo_y_0 = best_lo_y_1;
            }
            if((y_6 >= _S217))
            {
                _S210 = (d_10 < best_hi_d_1);
            }
            else
            {
                _S210 = false;
            }
            if(_S210)
            {
                best_hi_d_0 = d_10;
                best_hi_y_0 = y_6;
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
        k_5 = k_5 + i32(1);
    }
    var _S218 : f32 = min(best_lo_d_1, best_hi_d_1);
    var _S219 : f32 = fold_info_9.z;
    if((_S219 < 1.00000000362749373e-15f))
    {
        run_s_0 = (_S212 > _S219);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((abs(_S213 - fold_info_9.x)) < _S219);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_9.x) >= _S214);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_9.x) <= _S215);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        var _S220 : f32 = fold_info_9.x;
        var dx_1 : f32 = folded_row_dist_0(p_7.x, _S220, _S220, centre_7, half_size_8, radii_9, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_1 < 1.0e+08f))
        {
            best_lo_d_0 = min(_S218, length(vec2<f32>(dx_1, _S219 - abs(_S213 - _S220))));
        }
        else
        {
            best_lo_d_0 = _S218;
        }
    }
    else
    {
        best_lo_d_0 = _S218;
    }
    best_lo_y_0 = _S214;
    best_hi_d_0 = _S215;
    best_hi_y_0 = _S214;
    var right_hi_0 : f32 = _S215;
    k_5 = i32(0);
    loop
    {
        if((k_5 < i32(38)))
        {
        }
        else
        {
            break;
        }
        if((k_5 <= i32(16)))
        {
            y_6 = _S214 + (_S215 - _S214) * (f32(k_5) / 16.0f);
        }
        else
        {
            y_6 = folded_crit_at_0(_S216, k_5 - i32(17));
        }
        if((y_6 >= _S214))
        {
            run_s_0 = (y_6 <= _S215);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            if((y_6 < best_lo_y_1))
            {
                _S209 = (y_6 > best_lo_y_0);
            }
            else
            {
                _S209 = false;
            }
            if(_S209)
            {
                bd_0 = y_6;
            }
            else
            {
                bd_0 = best_lo_y_0;
            }
            if((y_6 > best_lo_y_1))
            {
                _S210 = (y_6 < best_hi_d_0);
            }
            else
            {
                _S210 = false;
            }
            if(_S210)
            {
                ly_1 = y_6;
            }
            else
            {
                ly_1 = best_hi_d_0;
            }
            var _S221 : bool;
            if((y_6 < best_hi_y_1))
            {
                _S221 = (y_6 > best_hi_y_0);
            }
            else
            {
                _S221 = false;
            }
            if(_S221)
            {
                ry_0 = y_6;
            }
            else
            {
                ry_0 = best_hi_y_0;
            }
            var _S222 : bool;
            if((y_6 > best_hi_y_1))
            {
                _S222 = (y_6 < right_hi_0);
            }
            else
            {
                _S222 = false;
            }
            var _S223 : f32;
            if(_S222)
            {
                _S223 = y_6;
            }
            else
            {
                _S223 = right_hi_0;
            }
            best_lo_y_0 = bd_0;
            best_hi_d_0 = ly_1;
            best_hi_y_0 = ry_0;
            right_hi_0 = _S223;
        }
        k_5 = k_5 + i32(1);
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
        var _S224 : bool = s_8 == i32(0);
        if(_S224)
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
            if(_S224)
            {
                y_6 = best_lo_y_1;
            }
            else
            {
                y_6 = best_hi_y_1;
            }
            if(_S224)
            {
                bd_0 = best_lo_d_1;
            }
            else
            {
                bd_0 = best_hi_d_1;
            }
            if(_S224)
            {
                ly_1 = best_lo_y_0;
            }
            else
            {
                ly_1 = best_hi_y_0;
            }
            if(_S224)
            {
                ry_0 = best_hi_d_0;
            }
            else
            {
                ry_0 = right_hi_0;
            }
            best_lo_d_0 = min(best_lo_d_0, folded_refine_around_0(y_6, bd_0, ly_1, ry_0, p_7, centre_7, half_size_8, radii_9, fold_info_9));
        }
        s_8 = s_8 + i32(1);
    }
    return best_lo_d_0;
}

fn folded_smooth_glow_half_0( d_side_3 : f32,  py_4 : f32,  a0_1 : f32,  b0_1 : f32,  fold_info_10 : vec4<f32>) -> f32
{
    if((b0_1 <= a0_1))
    {
        return folded_smooth_row_dist_0(d_side_3, py_4, a0_1, fold_info_10);
    }
    var span_ab_0 : f32 = b0_1 - a0_1;
    var best_d_1 : f32 = folded_smooth_row_dist_0(d_side_3, py_4, a0_1, fold_info_10);
    var best_i_0 : i32 = i32(0);
    var best_y_1 : f32 = a0_1;
    var k_6 : i32 = i32(1);
    loop
    {
        if((k_6 <= i32(4)))
        {
        }
        else
        {
            break;
        }
        var y_7 : f32 = a0_1 + span_ab_0 * (f32(k_6) * 0.25f);
        var d_11 : f32 = folded_smooth_row_dist_0(d_side_3, py_4, y_7, fold_info_10);
        if((d_11 < best_d_1))
        {
            best_d_1 = d_11;
            best_i_0 = k_6;
            best_y_1 = y_7;
        }
        k_6 = k_6 + i32(1);
    }
    var _S225 : f32 = a0_1 + span_ab_0 * (f32(max(i32(0), best_i_0 - i32(1))) * 0.25f);
    var _S226 : f32 = a0_1 + span_ab_0 * (f32(min(i32(4), best_i_0 + i32(1))) * 0.25f);
    var _S227 : f32 = fold_info_10.z;
    var _S228 : f32 = 1.0f / _S227;
    var y_8 : f32 = best_y_1;
    var a_15 : f32 = _S225;
    var b_10 : f32 = _S226;
    var it_2 : i32 = i32(0);
    loop
    {
        if((it_2 < i32(5)))
        {
        }
        else
        {
            break;
        }
        var df_4 : f32 = y_8 - fold_info_10.x;
        var w_2 : f32;
        var wp_1 : f32;
        var wpp_1 : f32;
        if(((abs(df_4)) < _S227))
        {
            var t_10 : f32 = df_4 * _S228;
            var omt2_3 : f32 = 1.0f - t_10 * t_10;
            var _S229 : f32 = fold_info_10.y;
            var _S230 : f32 = -4.0f * _S229 * t_10 * omt2_3 * _S228;
            var _S231 : f32 = 4.0f * _S229 * (3.0f * t_10 * t_10 - 1.0f) * (_S228 * _S228);
            w_2 = _S229 * omt2_3 * omt2_3;
            wp_1 = _S230;
            wpp_1 = _S231;
        }
        else
        {
            w_2 = 0.0f;
            wp_1 = 0.0f;
            wpp_1 = 0.0f;
        }
        var phi_1 : f32 = d_side_3 + w_2;
        var _S232 : bool = (phi_1 > 0.0f);
        var g_4 : f32;
        if(_S232)
        {
            g_4 = phi_1 * wp_1 + (y_8 - py_4);
        }
        else
        {
            g_4 = y_8 - py_4;
        }
        var gp_1 : f32;
        if(_S232)
        {
            gp_1 = 1.0f + wp_1 * wp_1 + phi_1 * wpp_1;
        }
        else
        {
            gp_1 = 1.0f;
        }
        if((g_4 > 0.0f))
        {
            b_10 = y_8;
        }
        else
        {
            a_15 = y_8;
        }
        var yn_1 : f32;
        if((gp_1 > 0.20000000298023224f))
        {
            yn_1 = y_8 - g_4 / gp_1;
        }
        else
        {
            yn_1 = 0.5f * (a_15 + b_10);
        }
        var _S233 : bool;
        if((yn_1 < a_15))
        {
            _S233 = true;
        }
        else
        {
            _S233 = (yn_1 > b_10);
        }
        if(_S233)
        {
            y_8 = 0.5f * (a_15 + b_10);
        }
        else
        {
            y_8 = yn_1;
        }
        var _S234 : f32 = min(best_d_1, folded_smooth_row_dist_0(d_side_3, py_4, y_8, fold_info_10));
        var _S235 : i32 = it_2 + i32(1);
        best_d_1 = _S234;
        it_2 = _S235;
    }
    return best_d_1;
}

fn folded_exterior_dist_glow_smooth_0( p_8 : vec2<f32>,  centre_8 : vec2<f32>,  half_size_9 : vec2<f32>,  radii_10 : vec4<f32>,  fold_info_11 : vec4<f32>,  out_d_2 : ptr<function, f32>) -> bool
{
    (*out_d_2) = 1.0e+09f;
    var _S236 : f32 = p_8.y;
    var _S237 : bool;
    if(((abs(_S236)) < 6.5536e+04f))
    {
        _S237 = ((abs(fold_info_11.x)) < 6.5536e+04f);
    }
    else
    {
        _S237 = false;
    }
    if(_S237)
    {
        _S237 = ((fold_info_11.y) < (half_size_9.x));
    }
    else
    {
        _S237 = false;
    }
    if(_S237)
    {
        _S237 = ((fold_info_11.z) >= 1.0f);
    }
    else
    {
        _S237 = false;
    }
    if(_S237)
    {
        var _S238 : f32 = fold_info_11.z;
        _S237 = ((8.0f * fold_info_11.y) <= (0.5f * _S238 * _S238));
    }
    else
    {
        _S237 = false;
    }
    if(_S237)
    {
        _S237 = ((1.5399999618530273f * fold_info_11.y) <= (fold_info_11.z));
    }
    else
    {
        _S237 = false;
    }
    if(!_S237)
    {
        return false;
    }
    var _S239 : f32 = half_size_9.x;
    var _S240 : f32 = half_size_9.y;
    var r_7 : vec4<f32> = clamp(radii_10, vec4<f32>(0.0f), vec4<f32>(min(_S239, _S240)));
    var _S241 : f32 = centre_8.y;
    var _S242 : f32 = fold_info_11.y;
    var y_top_0 : f32 = _S241 - (_S240 - max(max(r_7.x, r_7.y), _S242));
    var y_bot_1 : f32 = _S241 + (_S240 - max(max(r_7.z, r_7.w), _S242));
    if((y_bot_1 < y_top_0))
    {
        return false;
    }
    var d_side_4 : f32 = abs(p_8.x - centre_8.x) - _S239;
    var bound_0 : f32 = folded_smooth_row_dist_0(d_side_4, _S236, clamp(_S236, y_top_0, y_bot_1), fold_info_11);
    var _S243 : f32 = max(_S241 - _S240, _S236 - bound_0);
    var _S244 : f32 = min(_S241 + _S240, _S236 + bound_0);
    if((_S243 < y_top_0))
    {
        _S237 = true;
    }
    else
    {
        _S237 = (_S244 > y_bot_1);
    }
    if(_S237)
    {
        return false;
    }
    var _S245 : f32 = fold_info_11.x;
    var _S246 : f32 = fold_info_11.z;
    var el_0 : f32 = _S245 - _S246;
    var eh_0 : f32 = _S245 + _S246;
    var best_3 : f32;
    if((_S243 <= el_0))
    {
        best_3 = min(bound_0, length(vec2<f32>(max(0.0f, d_side_4), clamp(_S236, _S243, el_0) - _S236)));
    }
    else
    {
        best_3 = bound_0;
    }
    if((_S244 >= eh_0))
    {
        best_3 = min(best_3, length(vec2<f32>(max(0.0f, d_side_4), clamp(_S236, eh_0, _S244) - _S236)));
    }
    var _S247 : f32 = max(_S243, el_0);
    var _S248 : f32 = min(_S244, eh_0);
    if((_S247 <= _S248))
    {
        if((_S247 <= _S245))
        {
            best_3 = min(best_3, folded_smooth_glow_half_0(d_side_4, _S236, _S247, min(_S248, _S245), fold_info_11));
        }
        if((_S248 >= _S245))
        {
            best_3 = min(best_3, folded_smooth_glow_half_0(d_side_4, _S236, max(_S247, _S245), _S248, fold_info_11));
        }
    }
    (*out_d_2) = best_3;
    return true;
}

fn folded_exterior_dist_glow_0( p_9 : vec2<f32>,  centre_9 : vec2<f32>,  half_size_10 : vec2<f32>,  radii_11 : vec4<f32>,  fold_info_12 : vec4<f32>) -> f32
{
    var run_s_1 : bool;
    var best_lo_d_2 : f32;
    var best_lo_y_2 : f32;
    var best_hi_d_2 : f32;
    var best_hi_y_2 : f32;
    var y_9 : f32;
    var _S249 : bool;
    var _S250 : bool;
    var bd_1 : f32;
    var ly_2 : f32;
    var ry_1 : f32;
    var _S251 : f32 = centre_9.y;
    var _S252 : f32 = half_size_10.y;
    var y_min_0 : f32 = _S251 - _S252;
    var y_max_0 : f32 = _S251 + _S252;
    if((y_max_0 < y_min_0))
    {
        return 1.0e+09f;
    }
    var _S253 : FoldedCrit_0 = folded_build_crit_0(p_9, y_min_0, y_max_0, centre_9, half_size_10, radii_11, fold_info_12);
    var bound_1 : f32 = 1.0e+09f;
    var k_7 : i32 = i32(0);
    loop
    {
        if((k_7 < i32(21)))
        {
        }
        else
        {
            break;
        }
        var y_10 : f32 = folded_crit_at_0(_S253, k_7);
        if((y_10 >= y_min_0))
        {
            run_s_1 = (y_10 <= y_max_0);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            bound_1 = min(bound_1, folded_row_dist_0(p_9.x, p_9.y, y_10, centre_9, half_size_10, radii_11, fold_info_12));
        }
        k_7 = k_7 + i32(1);
    }
    var _S254 : bool = (bound_1 < 1.0e+08f);
    var lo_5 : f32;
    if(_S254)
    {
        lo_5 = max(y_min_0, p_9.y - bound_1);
    }
    else
    {
        lo_5 = y_min_0;
    }
    var hi_6 : f32;
    if(_S254)
    {
        hi_6 = min(y_max_0, p_9.y + bound_1);
    }
    else
    {
        hi_6 = y_max_0;
    }
    if((hi_6 < lo_5))
    {
        return bound_1;
    }
    var best_lo_d_3 : f32 = 1.0e+09f;
    var best_hi_d_3 : f32 = 1.0e+09f;
    var best_lo_y_3 : f32 = lo_5;
    var best_hi_y_3 : f32 = hi_6;
    k_7 = i32(0);
    loop
    {
        if((k_7 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_7 <= i32(24)))
        {
            y_9 = lo_5 + (hi_6 - lo_5) * (f32(k_7) / 24.0f);
        }
        else
        {
            y_9 = folded_crit_at_0(_S253, k_7 - i32(25));
        }
        if((y_9 >= lo_5))
        {
            run_s_1 = (y_9 <= hi_6);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            var d_12 : f32 = folded_row_dist_0(p_9.x, p_9.y, y_9, centre_9, half_size_10, radii_11, fold_info_12);
            var _S255 : f32 = fold_info_12.x;
            if((y_9 <= _S255))
            {
                _S249 = (d_12 < best_lo_d_3);
            }
            else
            {
                _S249 = false;
            }
            if(_S249)
            {
                best_lo_d_2 = d_12;
                best_lo_y_2 = y_9;
            }
            else
            {
                best_lo_d_2 = best_lo_d_3;
                best_lo_y_2 = best_lo_y_3;
            }
            if((y_9 >= _S255))
            {
                _S250 = (d_12 < best_hi_d_3);
            }
            else
            {
                _S250 = false;
            }
            if(_S250)
            {
                best_hi_d_2 = d_12;
                best_hi_y_2 = y_9;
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
        k_7 = k_7 + i32(1);
    }
    var _S256 : f32 = min(bound_1, min(best_lo_d_3, best_hi_d_3));
    var _S257 : f32 = fold_info_12.z;
    if((_S257 < 1.00000000362749373e-15f))
    {
        run_s_1 = (_S252 > _S257);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((abs(p_9.y - fold_info_12.x)) < _S257);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((fold_info_12.x) >= lo_5);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((fold_info_12.x) <= hi_6);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        var _S258 : f32 = fold_info_12.x;
        var dx_2 : f32 = folded_row_dist_0(p_9.x, _S258, _S258, centre_9, half_size_10, radii_11, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_2 < 1.0e+08f))
        {
            best_lo_d_2 = min(_S256, length(vec2<f32>(dx_2, _S257 - abs(p_9.y - _S258))));
        }
        else
        {
            best_lo_d_2 = _S256;
        }
    }
    else
    {
        best_lo_d_2 = _S256;
    }
    best_lo_y_2 = lo_5;
    best_hi_d_2 = hi_6;
    best_hi_y_2 = lo_5;
    var right_hi_1 : f32 = hi_6;
    k_7 = i32(0);
    loop
    {
        if((k_7 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_7 <= i32(24)))
        {
            y_9 = lo_5 + (hi_6 - lo_5) * (f32(k_7) / 24.0f);
        }
        else
        {
            y_9 = folded_crit_at_0(_S253, k_7 - i32(25));
        }
        if((y_9 >= lo_5))
        {
            run_s_1 = (y_9 <= hi_6);
        }
        else
        {
            run_s_1 = false;
        }
        if(run_s_1)
        {
            if((y_9 < best_lo_y_3))
            {
                _S249 = (y_9 > best_lo_y_2);
            }
            else
            {
                _S249 = false;
            }
            if(_S249)
            {
                bound_1 = y_9;
            }
            else
            {
                bound_1 = best_lo_y_2;
            }
            if((y_9 > best_lo_y_3))
            {
                _S250 = (y_9 < best_hi_d_2);
            }
            else
            {
                _S250 = false;
            }
            if(_S250)
            {
                bd_1 = y_9;
            }
            else
            {
                bd_1 = best_hi_d_2;
            }
            var _S259 : bool;
            if((y_9 < best_hi_y_3))
            {
                _S259 = (y_9 > best_hi_y_2);
            }
            else
            {
                _S259 = false;
            }
            if(_S259)
            {
                ly_2 = y_9;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            var _S260 : bool;
            if((y_9 > best_hi_y_3))
            {
                _S260 = (y_9 < right_hi_1);
            }
            else
            {
                _S260 = false;
            }
            if(_S260)
            {
                ry_1 = y_9;
            }
            else
            {
                ry_1 = right_hi_1;
            }
            best_lo_y_2 = bound_1;
            best_hi_d_2 = bd_1;
            best_hi_y_2 = ly_2;
            right_hi_1 = ry_1;
        }
        k_7 = k_7 + i32(1);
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
        var _S261 : bool = s_9 == i32(0);
        if(_S261)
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
            if(_S261)
            {
                y_9 = best_lo_y_3;
            }
            else
            {
                y_9 = best_hi_y_3;
            }
            if(_S261)
            {
                bd_1 = best_lo_d_3;
            }
            else
            {
                bd_1 = best_hi_d_3;
            }
            if(_S261)
            {
                ly_2 = best_lo_y_2;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            if(_S261)
            {
                ry_1 = best_hi_d_2;
            }
            else
            {
                ry_1 = right_hi_1;
            }
            best_lo_d_2 = min(best_lo_d_2, folded_refine_around_0(y_9, bd_1, ly_2, ry_1, p_9, centre_9, half_size_10, radii_11, fold_info_12));
        }
        s_9 = s_9 + i32(1);
    }
    return best_lo_d_2;
}

fn folded_outline_grad_0( local_3 : vec2<f32>,  centre_10 : vec2<f32>,  p_10 : vec2<f32>,  half_size_11 : vec2<f32>,  radii_12 : vec4<f32>,  fold_info_13 : vec4<f32>,  exterior_mode_0 : i32,  fold_empty_0 : bool,  out_d_3 : ptr<function, f32>,  out_unit_0 : ptr<function, vec2<f32>>,  out_has_grad_0 : ptr<function, f32>)
{
    var d_box_0 : f32;
    var g_5 : vec2<f32>;
    rounded_box_grad_0(local_3, half_size_11, radii_12, &(d_box_0), &(g_5));
    var g_box_0 : vec2<f32> = g_5;
    var d_fold_0 : f32 = d_box_0;
    var _S262 : bool = (d_box_0 > 0.0f);
    var _S263 : f32 = fold_info_13.y;
    var has_fold_0 : bool;
    if((_S263 > 0.0f))
    {
        has_fold_0 = ((fold_info_13.z) > 0.0f);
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
        var _S264 : f32 = p_10.y;
        if(dd_fold_safe_0(_S264, fold_info_13))
        {
            var w_3 : vec2<f32>;
            var w1_0 : vec2<f32>;
            var omt2_4 : vec2<f32>;
            var abs_t_0 : f32;
            var sgn_0 : f32;
            var _S265 : bool = dd_fold_eval_0(_S264, fold_info_13, &(w_3), &(w1_0), &(omt2_4), &(abs_t_0), &(sgn_0));
            if(_S265)
            {
                if(((abs(d_box_0)) < 9.99999961690316245e+35f))
                {
                    var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), w_3);
                    var _S266 : f32 = d_fold_dd_0.x;
                    d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                    d_fold_1 = _S266;
                }
                else
                {
                    var d_fold_2 : f32 = d_fold_0 + w_3.x;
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
                    var q_5 : f32 = w1_0.x / fold_info_13.z * (4.0f * abs_t_0);
                    var _S267 : bool = !(q_5 < 9.9999998430674944e+17f);
                    if(_S267)
                    {
                        huge_sign_0 = - sgn_0;
                    }
                    else
                    {
                        g_5[i32(1)] = g_5[i32(1)] + - sgn_0 * q_5;
                        huge_sign_0 = 0.0f;
                    }
                    huge_gy_0 = _S267;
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
                d_fold_pos_0 = _S262;
                d_fold_1 = d_fold_0;
            }
        }
        else
        {
            var df_5 : f32 = _S264 - fold_info_13.x;
            var _S268 : f32 = fold_info_13.z;
            if(((abs(df_5)) < _S268))
            {
                var t_11 : f32 = df_5 / _S268;
                var omt2_5 : f32 = 1.0f - t_11 * t_11;
                var w1_1 : f32 = _S263 * omt2_5;
                var d_fold_3 : f32 = d_fold_0 + w1_1 * omt2_5;
                var _S269 : bool = (d_fold_3 > 0.0f);
                if(t_11 != 0.0f)
                {
                    huge_gy_0 = (w1_1 > 0.0f);
                }
                else
                {
                    huge_gy_0 = false;
                }
                if(huge_gy_0)
                {
                    var q_6 : f32 = w1_1 / _S268 * (4.0f * abs(t_11));
                    if(!(q_6 < 9.9999998430674944e+17f))
                    {
                        if((t_11 > 0.0f))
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
                        if((t_11 > 0.0f))
                        {
                            huge_sign_0 = -1.0f;
                        }
                        else
                        {
                            huge_sign_0 = 1.0f;
                        }
                        g_5[i32(1)] = g_5[i32(1)] + huge_sign_0 * q_6;
                        huge_gy_0 = false;
                        huge_sign_0 = 0.0f;
                    }
                }
                else
                {
                    huge_gy_0 = false;
                    huge_sign_0 = 0.0f;
                }
                d_fold_pos_0 = _S269;
                d_fold_1 = d_fold_3;
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S262;
                d_fold_1 = d_fold_0;
            }
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S262;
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
        var n_2 : f32 = length(g_5);
        var _S270 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_5 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S270;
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
            (*out_d_3) = max(d_norm_0, d_box_0);
        }
        else
        {
            if(exterior_mode_0 == i32(1))
            {
                var _S271 : f32 = p_10.y;
                var _S272 : f32 = fold_info_13.x;
                var adf_1 : f32 = abs(_S271 - _S272);
                var _S273 : f32 = fold_info_13.z;
                var l_w_0 : f32 = 1.5396007299423218f * (_S263 / _S273);
                if(((abs(_S271)) < 6.5536e+04f))
                {
                    has_fold_0 = ((abs(_S272)) < 6.5536e+04f);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    has_fold_0 = (adf_1 > _S273);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    has_fold_0 = ((adf_1 - _S273) >= 0.50499999523162842f);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    (*out_d_3) = d_box_0;
                }
                else
                {
                    if((d_fold_1 >= (0.50050002336502075f * (1.0f + l_w_0))))
                    {
                        (*out_d_3) = 1.0f;
                    }
                    else
                    {
                        var d_smooth_0 : f32;
                        var _S274 : bool = folded_exterior_dist_aa_smooth_0(p_10, centre_10, half_size_11, radii_12, fold_info_13, &(d_smooth_0));
                        if(_S274)
                        {
                            (*out_d_3) = d_smooth_0;
                        }
                        else
                        {
                            var d_ext_0 : f32 = folded_exterior_dist_aa_0(p_10, centre_10, half_size_11, radii_12, fold_info_13);
                            if((d_ext_0 < 1.0e+08f))
                            {
                                huge_sign_0 = d_ext_0;
                            }
                            else
                            {
                                huge_sign_0 = 1.0f;
                            }
                            (*out_d_3) = huge_sign_0;
                        }
                    }
                }
            }
            else
            {
                if((d_box_0 >= 1.0e+08f))
                {
                    (*out_d_3) = max(d_norm_0, d_box_0);
                }
                else
                {
                    var _S275 : f32 = p_10.y;
                    var q_box_y_0 : f32 = _S275 - d_box_0 * g_box_0.y;
                    var d_smooth_1 : f32;
                    if((d_box_0 > 0.0f))
                    {
                        has_fold_0 = ((abs(_S275)) < 6.5536e+04f);
                    }
                    else
                    {
                        has_fold_0 = false;
                    }
                    if(has_fold_0)
                    {
                        has_fold_0 = ((abs(fold_info_13.x)) < 6.5536e+04f);
                    }
                    else
                    {
                        has_fold_0 = false;
                    }
                    if(has_fold_0)
                    {
                        has_fold_0 = ((abs(q_box_y_0 - fold_info_13.x)) >= (fold_info_13.z + 9.9999997473787516e-05f));
                    }
                    else
                    {
                        has_fold_0 = false;
                    }
                    if(has_fold_0)
                    {
                        (*out_d_3) = d_box_0;
                    }
                    else
                    {
                        var _S276 : bool = folded_exterior_dist_glow_smooth_0(p_10, centre_10, half_size_11, radii_12, fold_info_13, &(d_smooth_1));
                        if(_S276)
                        {
                            (*out_d_3) = d_smooth_1;
                        }
                        else
                        {
                            var d_ext_1 : f32 = folded_exterior_dist_glow_0(p_10, centre_10, half_size_11, radii_12, fold_info_13);
                            if((d_ext_1 < 1.0e+08f))
                            {
                                huge_sign_0 = d_ext_1;
                            }
                            else
                            {
                                huge_sign_0 = max(d_norm_0, d_box_0);
                            }
                            (*out_d_3) = huge_sign_0;
                        }
                    }
                }
            }
        }
    }
    else
    {
        (*out_d_3) = d_norm_0;
    }
    return;
}

fn ig_dither_noise_0( p_11 : vec2<f32>) -> f32
{
    return fract(52.982917785644531f * fract(dot(floor(p_11), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f))));
}

fn smooth_box_grad_0( local_4 : vec2<f32>,  half_size_12 : vec2<f32>,  r_true_0 : vec4<f32>,  r_opt_0 : vec4<f32>,  band_eff_0 : f32,  mitred_0 : bool,  out_d_4 : ptr<function, f32>,  out_g_1 : ptr<function, vec2<f32>>,  out_smooth_0 : ptr<function, bool>,  out_q_0 : ptr<function, vec2<f32>>,  out_u_0 : ptr<function, f32>,  out_p_0 : ptr<function, f32>)
{
    var _S277 : bool = ((local_4.x) < 0.0f);
    var r_q_true_0 : f32;
    if(_S277)
    {
        if(((local_4.y) < 0.0f))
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
        if(((local_4.y) < 0.0f))
        {
            r_q_true_0 = r_true_0.y;
        }
        else
        {
            r_q_true_0 = r_true_0.z;
        }
    }
    var r_q_opt_0 : f32;
    if(_S277)
    {
        if(((local_4.y) < 0.0f))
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
        if(((local_4.y) < 0.0f))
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
    if(_S277)
    {
        r_q_opt_0 = -1.0f;
    }
    else
    {
        r_q_opt_0 = 1.0f;
    }
    var _S278 : f32;
    if(((local_4.y) < 0.0f))
    {
        _S278 = -1.0f;
    }
    else
    {
        _S278 = 1.0f;
    }
    var s_10 : vec2<f32> = vec2<f32>(r_q_opt_0, _S278);
    var q_7 : vec2<f32> = abs(local_4) - half_size_12 + vec2<f32>(r_use_0);
    (*out_smooth_0) = false;
    (*out_q_0) = q_7;
    (*out_u_0) = 1.0f;
    (*out_p_0) = 2.0f;
    var _S279 : f32 = q_7.x;
    var _S280 : bool;
    if((_S279 > 0.0f))
    {
        _S280 = ((q_7.y) > 0.0f);
    }
    else
    {
        _S280 = false;
    }
    if(_S280)
    {
        if(!mitred_0)
        {
            _S280 = (r_q_true_0 < band_eff_0);
        }
        else
        {
            _S280 = false;
        }
        if(_S280)
        {
            var u_2 : f32 = clamp(r_q_true_0 / band_eff_0, 0.0f, 1.0f);
            var p_12 : f32 = 4.0f - 2.0f * u_2;
            var _S281 : f32 = q_7.y;
            var _S282 : f32 = max(_S279, _S281);
            var rx_0 : f32 = _S279 / _S282;
            var ry_2 : f32 = _S281 / _S282;
            var rxp_0 : f32;
            if((rx_0 > 0.0f))
            {
                rxp_0 = pow(rx_0, p_12);
            }
            else
            {
                rxp_0 = 0.0f;
            }
            var ryp_0 : f32;
            if((ry_2 > 0.0f))
            {
                ryp_0 = pow(ry_2, p_12);
            }
            else
            {
                ryp_0 = 0.0f;
            }
            var norm_s_0 : f32 = pow(rxp_0 + ryp_0, 1.0f / p_12);
            (*out_d_4) = _S282 * norm_s_0 - r_use_0;
            var ux_0 : f32 = rx_0 / norm_s_0;
            var uy_0 : f32 = ry_2 / norm_s_0;
            if((ux_0 > 0.0f))
            {
                r_q_true_0 = pow(ux_0, p_12 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            var _S283 : f32 = r_q_opt_0 * r_q_true_0;
            if((uy_0 > 0.0f))
            {
                r_q_true_0 = pow(uy_0, p_12 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            (*out_g_1) = vec2<f32>(_S283, _S278 * r_q_true_0);
            (*out_smooth_0) = true;
            (*out_u_0) = u_2;
            (*out_p_0) = p_12;
        }
        else
        {
            var len_2 : f32 = length(q_7);
            (*out_d_4) = len_2 - r_use_0;
            var _S284 : vec2<f32>;
            if((len_2 > 1.00000001168609742e-07f))
            {
                _S284 = s_10 * (q_7 / vec2<f32>(len_2));
            }
            else
            {
                _S284 = s_10 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_1) = _S284;
        }
    }
    else
    {
        var _S285 : f32 = q_7.y;
        if((_S279 > _S285))
        {
            (*out_d_4) = _S279 - r_use_0;
            (*out_g_1) = vec2<f32>(r_q_opt_0, 0.0f);
        }
        else
        {
            if((_S285 > _S279))
            {
                (*out_d_4) = _S285 - r_use_0;
                (*out_g_1) = vec2<f32>(0.0f, _S278);
            }
            else
            {
                (*out_d_4) = _S279 - r_use_0;
                (*out_g_1) = s_10 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn apply_fold_rim_0( d_box_1 : f32,  g_box_1 : vec2<f32>,  py_5 : f32,  fold_info_14 : vec4<f32>,  out_d_5 : ptr<function, f32>,  out_unit_1 : ptr<function, vec2<f32>>,  out_has_grad_1 : ptr<function, f32>)
{
    var g_6 : vec2<f32> = g_box_1;
    var _S286 : bool = (d_box_1 > 0.0f);
    var huge_gy_1 : bool;
    var d_fold_pos_1 : bool;
    var huge_sign_1 : f32;
    var d_fold_4 : f32;
    if(dd_fold_safe_0(py_5, fold_info_14))
    {
        var w_4 : vec2<f32>;
        var w1_2 : vec2<f32>;
        var omt2_6 : vec2<f32>;
        var abs_t_1 : f32;
        var sgn_1 : f32;
        var _S287 : bool = dd_fold_eval_0(py_5, fold_info_14, &(w_4), &(w1_2), &(omt2_6), &(abs_t_1), &(sgn_1));
        if(_S287)
        {
            if(((abs(d_box_1)) < 9.99999961690316245e+35f))
            {
                var d_fold_dd_1 : vec2<f32> = dd_add_0(dd_from_0(d_box_1), w_4);
                var _S288 : f32 = d_fold_dd_1.x;
                d_fold_pos_1 = dd_gt_zero_0(d_fold_dd_1);
                d_fold_4 = _S288;
            }
            else
            {
                var d_fold_5 : f32 = d_box_1 + w_4.x;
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
                var q_8 : f32 = w1_2.x / fold_info_14.z * (4.0f * abs_t_1);
                var _S289 : bool = !(q_8 < 9.9999998430674944e+17f);
                if(_S289)
                {
                    huge_sign_1 = - sgn_1;
                }
                else
                {
                    g_6[i32(1)] = g_6[i32(1)] + - sgn_1 * q_8;
                    huge_sign_1 = 0.0f;
                }
                huge_gy_1 = _S289;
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
            d_fold_pos_1 = _S286;
            d_fold_4 = d_box_1;
        }
    }
    else
    {
        var df_6 : f32 = py_5 - fold_info_14.x;
        var _S290 : f32 = fold_info_14.z;
        if(((abs(df_6)) < _S290))
        {
            var t_12 : f32 = df_6 / _S290;
            var omt2_7 : f32 = 1.0f - t_12 * t_12;
            var w1_3 : f32 = fold_info_14.y * omt2_7;
            var d_fold_6 : f32 = d_box_1 + w1_3 * omt2_7;
            var _S291 : bool = (d_fold_6 > 0.0f);
            if(t_12 != 0.0f)
            {
                huge_gy_1 = (w1_3 > 0.0f);
            }
            else
            {
                huge_gy_1 = false;
            }
            if(huge_gy_1)
            {
                var q_9 : f32 = w1_3 / _S290 * (4.0f * abs(t_12));
                if(!(q_9 < 9.9999998430674944e+17f))
                {
                    if((t_12 > 0.0f))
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
                    if((t_12 > 0.0f))
                    {
                        huge_sign_1 = -1.0f;
                    }
                    else
                    {
                        huge_sign_1 = 1.0f;
                    }
                    g_6[i32(1)] = g_6[i32(1)] + huge_sign_1 * q_9;
                    huge_gy_1 = false;
                    huge_sign_1 = 0.0f;
                }
            }
            else
            {
                huge_gy_1 = false;
                huge_sign_1 = 0.0f;
            }
            d_fold_pos_1 = _S291;
            d_fold_4 = d_fold_6;
        }
        else
        {
            huge_gy_1 = false;
            huge_sign_1 = 0.0f;
            d_fold_pos_1 = _S286;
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
        var n_3 : f32 = length(g_6);
        var _S292 : f32 = d_fold_4 / max(n_3, 1.0f);
        if((n_3 > 1.00000001168609742e-07f))
        {
            (*out_unit_1) = g_6 / vec2<f32>(n_3);
            (*out_has_grad_1) = 1.0f;
        }
        d_norm_1 = _S292;
    }
    if(d_fold_pos_1)
    {
        huge_sign_1 = max(d_norm_1, d_box_1);
    }
    else
    {
        huge_sign_1 = d_norm_1;
    }
    (*out_d_5) = huge_sign_1;
    return;
}

fn smoothstep01_0( x_1 : f32) -> f32
{
    var t_13 : f32 = clamp(x_1, 0.0f, 1.0f);
    return t_13 * t_13 * (3.0f - 2.0f * t_13);
}

fn rim_h_prof_0( k_8 : f32,  c_6 : f32,  b_11 : f32) -> f32
{
    var k3_0 : f32 = k_8 * k_8 * k_8;
    return b_11 * ((1.0f - c_6) * (1.0f - k3_0) / 3.0f + c_6 * (1.0f - k3_0 * k_8) / 4.0f);
}

fn side_edge_pos_0( coord_0 : f32,  lo_6 : f32,  hi_7 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_7 - lo_6);
    var _S293 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S293 = true;
    }
    else
    {
        _S293 = (coord_0 <= lo_6);
    }
    if(_S293)
    {
        _S293 = true;
    }
    else
    {
        _S293 = (coord_0 >= hi_7);
    }
    if(_S293)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_6 + hi_7)) / half_span_0, 0.0f, 1.0f);
}

fn continuous_edge_taper_0( local_5 : vec2<f32>,  half_size_13 : vec2<f32>,  r_8 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S294 : f32 = local_5.x;
    var _S295 : f32 = half_size_13.x;
    var _S296 : f32 = - _S295;
    var _S297 : f32 = r_8.x;
    var _S298 : f32 = r_8.y;
    var _S299 : f32 = r_8.w;
    var _S300 : f32 = r_8.z;
    var _S301 : f32 = local_5.y;
    var _S302 : f32 = half_size_13.y;
    var _S303 : f32 = - _S302;
    var _S304 : f32 = n_unit_0.y;
    var _S305 : f32 = max(- _S304, 0.0f);
    var _S306 : f32 = max(_S304, 0.0f);
    var _S307 : f32 = n_unit_0.x;
    var _S308 : f32 = max(- _S307, 0.0f);
    var _S309 : f32 = max(_S307, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S305 * _S305 * smoothstep01_0(side_edge_pos_0(_S294, _S296 + _S297, _S295 - _S298)) + _S306 * _S306 * smoothstep01_0(side_edge_pos_0(_S294, _S296 + _S299, _S295 - _S300)) + _S308 * _S308 * smoothstep01_0(side_edge_pos_0(_S301, _S303 + _S297, _S302 - _S299)) + _S309 * _S309 * smoothstep01_0(side_edge_pos_0(_S301, _S303 + _S298, _S302 - _S300)), 0.0f, 1.0f);
}

fn eval_dome_terms_0( local_6 : vec2<f32>,  py_6 : f32,  half_size_14 : vec2<f32>,  rho0_0 : f32,  fold_info_15 : vec4<f32>,  out_n_0 : ptr<function, vec2<f32>>,  out_dm_0 : ptr<function, f32>,  out_has_fold_t_0 : ptr<function, bool>,  out_fold_num_0 : ptr<function, f32>) -> bool
{
    (*out_n_0) = vec2<f32>(0.0f);
    (*out_dm_0) = 0.0f;
    (*out_has_fold_t_0) = false;
    (*out_fold_num_0) = 0.0f;
    if(!(rho0_0 > 0.0f))
    {
        return false;
    }
    var d_13 : vec2<f32> = local_6;
    var _S310 : f32 = half_size_14.x;
    var _S311 : f32 = half_size_14.y;
    if((_S310 >= _S311))
    {
        var half_spine_0 : f32 = _S310 - _S311;
        d_13[i32(0)] = d_13[i32(0)] - clamp(d_13.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S311 - _S310;
        d_13[i32(1)] = d_13[i32(1)] - clamp(d_13.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_13 / vec2<f32>(rho0_0);
    var u_3 : f32 = dot(n_4, n_4);
    var _S312 : f32 = fold_info_15.y;
    var _S313 : bool;
    if((_S312 > 0.0f))
    {
        _S313 = ((fold_info_15.z) > 0.0f);
    }
    else
    {
        _S313 = false;
    }
    var u_4 : f32;
    if(_S313)
    {
        var wr_0 : f32 = clamp(_S312 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_6, fold_info_15))
        {
            var w_5 : vec2<f32>;
            var w1_4 : vec2<f32>;
            var omt2_8 : vec2<f32>;
            var abs_t_2 : f32;
            var sgn_2 : f32;
            var _S314 : bool = dd_fold_eval_0(py_6, fold_info_15, &(w_5), &(w1_4), &(omt2_8), &(abs_t_2), &(sgn_2));
            if(_S314)
            {
                var u_5 : f32 = u_3 + alpha_0 * (omt2_8.x * omt2_8.x);
                (*out_fold_num_0) = alpha_0 * (-4.0f * sgn_2 * abs_t_2 * omt2_8.x);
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
            var df_7 : f32 = py_6 - fold_info_15.x;
            var _S315 : f32 = fold_info_15.z;
            if(((abs(df_7)) < _S315))
            {
                var t_14 : f32 = df_7 / _S315;
                var omt2_9 : f32 = 1.0f - t_14 * t_14;
                var u_6 : f32 = u_3 + alpha_0 * omt2_9 * omt2_9;
                (*out_fold_num_0) = alpha_0 * (-4.0f * t_14 * omt2_9);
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
    var _S316 : f32 = max(1.0f - u_4, 0.0f);
    if((_S316 <= 0.0f))
    {
        return false;
    }
    (*out_n_0) = n_4;
    (*out_dm_0) = _S316;
    return true;
}

fn eval_dome_normal_terms_0( bulge_0 : f32,  n_5 : vec2<f32>,  dm_0 : f32,  has_fold_t_0 : bool,  fold_num_0 : f32,  rho0_1 : f32,  fold_info_16 : vec4<f32>) -> vec2<f32>
{
    var bd_2 : f32 = bulge_0 * dm_0;
    var abd_0 : f32 = abs(bd_2);
    if(!(abd_0 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var v_2 : vec2<f32> = vec2<f32>(2.0f) * n_5;
    var safe_rs_0 : bool;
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
        var span_1 : f32 = fold_info_16.z;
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
            var _S317 : f32 = max(abs(gx_0), abs(gy_0));
            if((_S317 >= 1.0000000272564224e+16f))
            {
                return vec2<f32>(gx_0, gy_0) * vec2<f32>((1.0000000272564224e+16f / _S317));
            }
            return vec2<f32>(gx_0, gy_0);
        }
        v_2[i32(1)] = v_2[i32(1)] + rho0_1 / span_1 * fold_num_0;
    }
    var _S318 : f32 = max(abs(v_2.x), abs(v_2.y));
    if(!(_S318 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    if((_S318 >= 1.0f))
    {
        safe_rs_0 = (abd_0 >= (5.000000136282112e+15f / _S318));
    }
    else
    {
        if((abd_0 >= 5.000000136282112e+15f))
        {
            safe_rs_0 = ((abd_0 * _S318) >= 5.000000136282112e+15f);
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
        return v_2 / vec2<f32>(_S318) * vec2<f32>((sgn_3 * 1.0000000272564224e+16f));
    }
    var _S319 : vec2<f32>;
    if((abd_0 >= 1.00000001504746622e+30f))
    {
        _S319 = vec2<f32>(-2.0f) * (vec2<f32>(bd_2) * v_2);
    }
    else
    {
        _S319 = vec2<f32>((-2.0f * bd_2)) * v_2;
    }
    return _S319;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    var _S320 : vec3<f32>;
    if((studio_gain_0 > 0.0f))
    {
        _S320 = (bitcast<vec3<f32>>((studio_0.meta_2.yzw))) * vec3<f32>(studio_gain_0);
    }
    else
    {
        _S320 = vec3<f32>(1.0f);
    }
    return _S320;
}

fn eval_dome_height_terms_0( bulge_1 : f32,  dm_1 : f32,  rho0_2 : f32) -> f32
{
    var h_0 : f32 = bulge_1 * dm_1 * (rho0_2 * dm_1);
    var _S321 : f32;
    if(((abs(h_0)) <= 3.4028234663852886e+38f))
    {
        _S321 = h_0;
    }
    else
    {
        _S321 = 0.0f;
    }
    return _S321;
}

fn eval_absorption_channel_0( a_16 : f32,  elev_0 : f32,  h_pos_0 : f32) -> f32
{
    if(!(a_16 > 0.0f))
    {
        return 1.0f;
    }
    var prod_0 : f32 = a_16 * elev_0 + a_16 * h_pos_0;
    var _S322 : f32;
    if((prod_0 < 88.0f))
    {
        _S322 = exp(- prod_0);
    }
    else
    {
        _S322 = 0.0f;
    }
    return _S322;
}

fn mat_norm3_0( v_3 : vec3<f32>) -> vec3<f32>
{
    var _S323 : f32 = max(max(abs(v_3.x), abs(v_3.y)), abs(v_3.z));
    var _S324 : vec3<f32>;
    if((_S323 > 9.99999986991104e+14f))
    {
        _S324 = v_3 / vec3<f32>(_S323);
    }
    else
    {
        _S324 = v_3;
    }
    var len_3 : f32 = length(_S324);
    if((len_3 > 1.00000001168609742e-07f))
    {
        _S324 = _S324 / vec3<f32>(len_3);
    }
    else
    {
        _S324 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S324;
}

fn duff_onb_0( n_6 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S325 : f32 = n_6.z;
    var s_11 : f32;
    if((_S325 >= 0.0f))
    {
        s_11 = 1.0f;
    }
    else
    {
        s_11 = -1.0f;
    }
    var a_17 : f32 = -1.0f / (s_11 + _S325);
    var _S326 : f32 = n_6.x;
    var _S327 : f32 = n_6.y;
    var b_12 : f32 = _S326 * _S327 * a_17;
    (*right_0) = vec3<f32>(1.0f + s_11 * _S326 * _S326 * a_17, s_11 * b_12, - s_11 * _S326);
    (*up_0) = vec3<f32>(b_12, s_11 + _S327 * _S327 * a_17, - _S327);
    return;
}

fn dd_sqrt_0( a_18 : vec2<f32>) -> vec2<f32>
{
    var _S328 : f32 = a_18.x;
    if(!(_S328 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var x0_0 : vec2<f32> = dd_from_0(sqrt(_S328));
    var s_12 : vec2<f32> = dd_add_0(x0_0, dd_div_0(a_18, x0_0));
    return vec2<f32>(0.5f * s_12.x, 0.5f * s_12.y);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  inv_2soft_0 : f32) -> f32
{
    var _S329 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S330 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var _S331 : f32 = rh_0.x;
    var _S332 : f32 = rh_0.y;
    var _S333 : f32 = rh_0.z;
    if(!((max(max(abs(_S331), abs(_S332)), abs(_S333))) > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var rlen_0 : vec2<f32> = dd_sqrt_0(dd_add_0(dd_add_0(dd_two_prod_0(_S331, _S331), dd_two_prod_0(_S332, _S332)), dd_two_prod_0(_S333, _S333)));
        var ux_1 : vec2<f32> = dd_div_0(dd_from_0(_S331), rlen_0);
        var uy_1 : vec2<f32> = dd_div_0(dd_from_0(_S332), rlen_0);
        var uz_0 : vec2<f32> = dd_div_0(dd_from_0(_S333), rlen_0);
        var _S334 : vec2<f32> = dd_from_0(ldir_0.x);
        var _S335 : vec2<f32> = dd_from_0(ldir_0.y);
        var _S336 : vec2<f32> = dd_from_0(ldir_0.z);
        var proj_0 : vec2<f32> = dd_add_0(dd_add_0(dd_mul_0(ux_1, _S334), dd_mul_0(uy_1, _S335)), dd_mul_0(uz_0, _S336));
        var ox_0 : vec2<f32> = dd_sub_0(ux_1, dd_mul_0(proj_0, _S334));
        var oy_0 : vec2<f32> = dd_sub_0(uy_1, dd_mul_0(proj_0, _S335));
        var oz_0 : vec2<f32> = dd_sub_0(uz_0, dd_mul_0(proj_0, _S336));
        var olen_0 : f32 = sqrt(max(dd_add_0(dd_add_0(dd_mul_0(ox_0, ox_0), dd_mul_0(oy_0, oy_0)), dd_mul_0(oz_0, oz_0)).x, 0.0f));
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S337 : vec3<f32> = vec3<f32>(ox_0.x, oy_0.x, oz_0.x) / vec3<f32>(olen_0);
            lright_0 = _S337;
            lup_0 = cross(ldir_0, _S337);
        }
    }
    var _S338 : f32 = _S329.w;
    var ax_v_0 : f32 = abs(_S338);
    var ax_c_0 : f32 = sqrt(max(1.0f - ax_v_0 * ax_v_0, 0.0f));
    var _S339 : bool = (_S338 >= 0.0f);
    var cx_0 : f32;
    if(_S339)
    {
        cx_0 = ax_c_0;
    }
    else
    {
        cx_0 = ax_v_0;
    }
    var sx_0 : f32;
    if(_S339)
    {
        sx_0 = ax_v_0;
    }
    else
    {
        sx_0 = ax_c_0;
    }
    var _S340 : f32 = _S330.w;
    var ay_v_0 : f32 = abs(_S340);
    var ay_c_0 : f32 = sqrt(max(1.0f - ay_v_0 * ay_v_0, 0.0f));
    var _S341 : bool = (_S340 >= 0.0f);
    var cy_0 : f32;
    if(_S341)
    {
        cy_0 = ay_c_0;
    }
    else
    {
        cy_0 = ay_v_0;
    }
    var sy_0 : f32;
    if(_S341)
    {
        sy_0 = ay_v_0;
    }
    else
    {
        sy_0 = ay_c_0;
    }
    var r_dot_d_0 : f32 = dot(R_0, ldir_0);
    return smoothstep01_0(0.5f - (cx_0 * abs(dot(R_0, lright_0)) - sx_0 * r_dot_d_0) * inv_2soft_0) * smoothstep01_0(0.5f - (cy_0 * abs(dot(R_0, lup_0)) - sy_0 * r_dot_d_0) * inv_2soft_0);
}

fn mat_linear_to_srgb_ch_0( c_7 : f32) -> f32
{
    var x_2 : f32 = clamp(c_7, 0.0f, 1.0f);
    var _S342 : f32;
    if((x_2 <= 0.0031308000907301903f))
    {
        _S342 = x_2 * 12.920000076293945f;
    }
    else
    {
        _S342 = 1.0549999475479126f * pow(x_2, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S342;
}

fn mat_linear_to_srgb_0( c_8 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_linear_to_srgb_ch_0(c_8.x), mat_linear_to_srgb_ch_0(c_8.y), mat_linear_to_srgb_ch_0(c_8.z));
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

fn eval_material_shadow_0( _S343 : u32,  _S344 : u32,  _S345 : Out_0) -> vec4<f32>
{
    var elev_1 : f32 = materials_0[_S343].depth_rim_0.x;
    var _S346 : vec4<f32> = instances_0[_S344].c0_0;
    var sa_base_0 : f32 = clamp(studio_0.lights_0.data_0[i32(0)].radiance_0.w * clamp(instances_0[_S344].c0_0.w, 0.0f, 1.0f), 0.0f, 1.0f);
    if(!(sa_base_0 > 9.9999997473787516e-06f))
    {
        return vec4<f32>(0.0f);
    }
    var offset_0 : vec2<f32> = vec2<f32>(studio_0.ambient_zenith_0.w, studio_0.ambient_horizon_0.w) * vec2<f32>(elev_1);
    var _S347 : bool;
    if(((abs(offset_0.x)) <= 3.4028234663852886e+38f))
    {
        _S347 = ((abs(offset_0.y)) <= 3.4028234663852886e+38f);
    }
    else
    {
        _S347 = false;
    }
    if(!_S347)
    {
        return vec4<f32>(0.0f);
    }
    var denom_0 : f32 = max(studio_0.ambient_nadir_0.w * elev_1, 1.0f) * 0.5f * 1.4142135381698608f;
    var cov_0 : f32;
    if((denom_0 <= 3.4028234663852886e+38f))
    {
        var p_13 : vec2<f32> = _S345.position_0.xy - offset_0;
        var _S348 : u32 = instances_0[_S344].meta_0.w;
        var p_14 : vec2<f32>;
        if(((_S348 & (u32(4)))) != u32(0))
        {
            var _S349 : vec2<f32> = instances_0[_S344].p2_0.zw;
            var v_4 : vec2<f32> = p_13 - _S349;
            var _S350 : f32 = instances_0[_S344].p2_0.x;
            var _S351 : f32 = v_4.x;
            var _S352 : f32 = instances_0[_S344].p2_0.y;
            var _S353 : f32 = v_4.y;
            p_14 = _S349 + vec2<f32>(_S350 * _S351 + _S352 * _S353, _S350 * _S353 - _S352 * _S351);
        }
        else
        {
            p_14 = p_13;
        }
        var half_size_15 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S344].box_0.zw;
        var centre_11 : vec2<f32> = instances_0[_S344].box_0.xy + half_size_15;
        var local_7 : vec2<f32> = p_14 - centre_11;
        if(((abs(local_7.x)) <= 3.4028234663852886e+38f))
        {
            _S347 = ((abs(local_7.y)) <= 3.4028234663852886e+38f);
        }
        else
        {
            _S347 = false;
        }
        if(!_S347)
        {
            return vec4<f32>(0.0f);
        }
        var _S354 : vec4<f32> = vec4<f32>(0.0f);
        var r_true_1 : vec4<f32> = clamp(instances_0[_S344].radii_0, _S354, vec4<f32>(min(half_size_15.x, half_size_15.y)));
        var d_14 : f32;
        if(((_S346.y) > 0.0f))
        {
            _S347 = ((_S346.z) > 0.0f);
        }
        else
        {
            _S347 = false;
        }
        if(_S347)
        {
            var d_box_check_0 : f32 = rounded_box_safe_0(local_7, half_size_15, r_true_1);
            if((d_box_check_0 >= (4.0f * denom_0)))
            {
                return _S354;
            }
            var _S355 : f32 = p_14.y;
            if(((abs(_S355)) < 6.5536e+04f))
            {
                _S347 = ((abs(_S346.x)) < 6.5536e+04f);
            }
            else
            {
                _S347 = false;
            }
            if(_S347)
            {
                _S347 = ((abs(_S355 - _S346.x)) >= (_S346.z + max(d_box_check_0, 0.0f) + 1.0f));
            }
            else
            {
                _S347 = false;
            }
            if(_S347)
            {
                d_14 = d_box_check_0;
            }
            else
            {
                var dummy_u_0 : vec2<f32>;
                var dummy_h_0 : f32;
                folded_outline_grad_0(local_7, centre_11, p_14, half_size_15, r_true_1, _S346, i32(2), ((_S348 & (u32(32)))) != u32(0), &(d_14), &(dummy_u_0), &(dummy_h_0));
            }
        }
        else
        {
            d_14 = rounded_box_safe_0(local_7, half_size_15, r_true_1);
        }
        cov_0 = clamp(0.5f - 0.5f * erf_of_0(d_14 / denom_0), 0.0f, 1.0f);
    }
    else
    {
        cov_0 = 0.5f;
    }
    var a_19 : f32 = sa_base_0 * cov_0;
    var _S356 : vec4<f32>;
    if((a_19 > 9.9999997473787516e-06f))
    {
        _S356 = vec4<f32>(0.0f, 0.0f, 0.0f, a_19);
    }
    else
    {
        _S356 = vec4<f32>(0.0f);
    }
    return _S356;
}

fn eval_material_rim_0( _S357 : u32,  _S358 : vec2<f32>,  _S359 : vec2<f32>,  _S360 : vec2<f32>,  _S361 : vec2<f32>,  _S362 : f32,  _S363 : vec4<f32>,  _S364 : vec4<f32>,  _S365 : bool,  _S366 : f32,  _S367 : bool,  _S368 : vec2<f32>,  _S369 : f32,  _S370 : ptr<function, vec2<f32>>,  _S371 : ptr<function, vec2<f32>>,  _S372 : ptr<function, vec2<f32>>,  _S373 : ptr<function, f32>,  _S374 : ptr<function, f32>)
{
    var _S375 : vec2<f32> = vec2<f32>(0.0f);
    (*_S370) = _S375;
    (*_S371) = _S375;
    (*_S372) = _S375;
    (*_S373) = 0.0f;
    (*_S374) = 0.0f;
    var _S376 : vec4<f32> = materials_0[_S357].optics_0;
    var _S377 : f32 = min(max(materials_0[_S357].optics_0.z, 0.0f), _S362);
    if((_S377 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var active_fold_0 : bool;
    if(_S365)
    {
        var _S378 : f32 = _S360.y;
        if(((abs(_S378)) < 6.5536e+04f))
        {
            active_fold_0 = ((abs(_S364.x)) < 6.5536e+04f);
        }
        else
        {
            active_fold_0 = false;
        }
        if(active_fold_0)
        {
            active_fold_0 = ((abs(_S378 - _S364.x)) >= (_S364.z + 0.50999999046325684f));
        }
        else
        {
            active_fold_0 = false;
        }
        active_fold_0 = !active_fold_0;
    }
    else
    {
        active_fold_0 = false;
    }
    var _S379 : bool;
    if(!active_fold_0)
    {
        _S379 = ((- _S366) >= _S377);
    }
    else
    {
        _S379 = false;
    }
    if(_S379)
    {
        var c_9 : f32 = clamp(_S376.w, 0.0f, 1.0f);
        (*_S373) = _S377 * ((1.0f - c_9) / 3.0f + c_9 / 4.0f);
        return;
    }
    var mitred_1 : bool = (((materials_0[_S357].meta_1.x) & (u32(16)))) != u32(0);
    var _S380 : vec4<f32> = min(max(_S363, vec4<f32>(_S377)), vec4<f32>(_S362));
    var in_smooth_corner_0 : bool = false;
    var q_corner_0 : vec2<f32> = _S375;
    var u_corner_0 : f32 = 1.0f;
    var p_corner_0 : f32 = 2.0f;
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    if(active_fold_0)
    {
        _S379 = _S367;
    }
    else
    {
        _S379 = false;
    }
    if(_S379)
    {
        _S379 = (_S366 <= 0.0f);
    }
    else
    {
        _S379 = false;
    }
    if(_S379)
    {
        if(mitred_1)
        {
            _S379 = true;
        }
        else
        {
            if(((_S363.x) >= _S377))
            {
                _S379 = ((_S363.y) >= _S377);
            }
            else
            {
                _S379 = false;
            }
            if(_S379)
            {
                _S379 = ((_S363.z) >= _S377);
            }
            else
            {
                _S379 = false;
            }
            if(_S379)
            {
                _S379 = ((_S363.w) >= _S377);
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
    var k_cap_0 : f32;
    if(_S379)
    {
        d_rim_0 = _S366;
        n_unit_1 = _S368;
        has_grad_0 = _S369;
    }
    else
    {
        var d_box_2 : f32;
        var g_box_2 : vec2<f32>;
        smooth_box_grad_0(_S358, _S361, _S363, _S380, _S377, mitred_1, &(d_box_2), &(g_box_2), &(in_smooth_corner_0), &(q_corner_0), &(u_corner_0), &(p_corner_0));
        if(active_fold_0)
        {
            apply_fold_rim_0(d_box_2, g_box_2, _S360.y, _S364, &(d_rim_0), &(n_unit_1), &(has_grad_0));
        }
        else
        {
            d_rim_0 = d_box_2;
            var n_rim_0 : f32 = length(g_box_2);
            var _S381 : bool = (n_rim_0 > 1.00000001168609742e-07f);
            var _S382 : vec2<f32>;
            if(_S381)
            {
                _S382 = g_box_2 / vec2<f32>(n_rim_0);
            }
            else
            {
                _S382 = _S375;
            }
            n_unit_1 = _S382;
            if(_S381)
            {
                k_cap_0 = 1.0f;
            }
            else
            {
                k_cap_0 = 0.0f;
            }
            has_grad_0 = k_cap_0;
        }
    }
    var s_rim_0 : f32 = - d_rim_0;
    var c_10 : f32 = clamp(_S376.w, 0.0f, 1.0f);
    if((s_rim_0 >= _S377))
    {
        (*_S373) = _S377 * ((1.0f - c_10) / 3.0f + c_10 / 4.0f);
        return;
    }
    var taper_1 : f32;
    if(in_smooth_corner_0)
    {
        var k_corner_0 : f32 = pow(2.0f, 1.0f / p_corner_0) * (1.0f - u_corner_0 + u_corner_0 * 0.70710676908493042f);
        var _S383 : f32 = 0.125f * _S377;
        if(((q_corner_0.x) >= _S383))
        {
            k_cap_0 = 1.0f;
        }
        else
        {
            k_cap_0 = smoothstep01_0(8.0f * q_corner_0.x / _S377);
        }
        if(((q_corner_0.y) >= _S383))
        {
            taper_1 = 1.0f;
        }
        else
        {
            taper_1 = smoothstep01_0(8.0f * q_corner_0.y / _S377);
        }
        k_cap_0 = 1.0f + k_cap_0 * taper_1 * (k_corner_0 - 1.0f);
    }
    else
    {
        k_cap_0 = 1.0f;
    }
    var k_9 : f32 = clamp(1.0f - s_rim_0 / _S377, 0.0f, k_cap_0);
    (*_S374) = k_9;
    if(in_smooth_corner_0)
    {
        k_cap_0 = rim_h_prof_0(k_9, c_10, _S377);
    }
    else
    {
        if((s_rim_0 >= 0.0f))
        {
            k_cap_0 = rim_h_prof_0(k_9, c_10, _S377);
        }
        else
        {
            k_cap_0 = s_rim_0;
        }
    }
    (*_S373) = k_cap_0;
    if((has_grad_0 <= 0.0f))
    {
        active_fold_0 = true;
    }
    else
    {
        active_fold_0 = (k_9 <= 0.0f);
    }
    if(active_fold_0)
    {
        return;
    }
    var _S384 : f32 = k_9 * k_9;
    (*_S370) = vec2<f32>(- mix(_S384, _S384 * k_9, c_10)) * n_unit_1;
    var _S385 : vec4<f32> = materials_0[_S357].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S357].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S358, _S361, _S380, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S371) = (*_S370) * vec2<f32>(taper_1);
    (*_S372) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S385.y) * vec2<f32>((mix(k_9, _S384, 0.5f * c_10) * taper_1));
    return;
}

fn eval_absorption_atten_0( _S386 : u32,  _S387 : f32,  _S388 : f32) -> vec3<f32>
{
    var _S389 : vec3<f32> = max(materials_0[_S386].absorption_glow_0.xyz, vec3<f32>(0.0f));
    var _S390 : f32 = _S389.x;
    var _S391 : bool;
    if((_S390 <= 0.0f))
    {
        _S391 = ((_S389.y) <= 0.0f);
    }
    else
    {
        _S391 = false;
    }
    if(_S391)
    {
        _S391 = ((_S389.z) <= 0.0f);
    }
    else
    {
        _S391 = false;
    }
    if(_S391)
    {
        return vec3<f32>(1.0f);
    }
    var _S392 : f32 = max(materials_0[_S386].depth_rim_0.x, 0.0f);
    var _S393 : f32 = max(_S387 + _S388, 0.0f);
    return vec3<f32>(eval_absorption_channel_0(_S390, _S392, _S393), eval_absorption_channel_0(_S389.y, _S392, _S393), eval_absorption_channel_0(_S389.z, _S392, _S393));
}

fn eval_studio_0( _S394 : u32,  _S395 : u32,  _S396 : Out_0,  _S397 : vec2<f32>,  _S398 : vec2<f32>,  _S399 : vec2<f32>) -> vec3<f32>
{
    var _S400 : f32 = materials_0[_S394].grade_0.w;
    if((_S400 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var _S401 : vec4<u32> = materials_0[_S394].meta_1;
    var elem_anchor_0 : bool = (((materials_0[_S394].meta_1.x) & (u32(2)))) != u32(0);
    var _S402 : bool;
    if((((instances_0[_S395].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S402 = !elem_anchor_0;
    }
    else
    {
        _S402 = false;
    }
    var g_7 : vec2<f32>;
    if(_S402)
    {
        var _S403 : f32 = instances_0[_S395].p2_0.x;
        var _S404 : f32 = _S399.x;
        var _S405 : f32 = instances_0[_S395].p2_0.y;
        var _S406 : f32 = _S399.y;
        g_7 = vec2<f32>(_S403 * _S404 - _S405 * _S406, _S405 * _S404 + _S403 * _S406);
    }
    else
    {
        g_7 = _S399;
    }
    var _S407 : f32 = g_7.x;
    var _S408 : f32 = g_7.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S407), abs(_S408))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_7, g_7);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S407 * inv_0, -2.0f * _S408 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S409 : f32 = clamp(2.0f * (_S397.y - _S398.y) / max(instances_0[_S395].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S397.x - _S398.x) / max(instances_0[_S395].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S409;
    }
    else
    {
        var _S410 : f32 = clamp(2.0f * _S396.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S396.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S410;
    }
    var _S411 : f32 = R_1.z;
    var out_rgb_0 : vec3<f32>;
    if((_S411 >= 0.0f))
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S411));
    }
    else
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S411));
    }
    var _S412 : f32 = materials_0[_S394].surface_0.y;
    var _S413 : u32 = min(studio_0.meta_2.x, u32(4));
    var _S414 : vec3<f32> = vec3<f32>(0.0f);
    var k_10 : u32 = u32(0);
    var spec_sum_0 : vec3<f32> = _S414;
    loop
    {
        if((k_10 < _S413))
        {
        }
        else
        {
            break;
        }
        var _S415 : u32 = k_10;
        var _S416 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S415];
        var _S417 : f32 = eval_softbox_vis_0(R_1, &(_S416), ax_1, ay_2, _S412);
        var spec_sum_1 : vec3<f32> = spec_sum_0 + vec3<f32>(_S417) * studio_0.lights_0.data_0[_S415].radiance_0.xyz;
        k_10 = k_10 + u32(1);
        spec_sum_0 = spec_sum_1;
    }
    return (out_rgb_0 + spec_sum_0 * vec3<f32>((bitcast<f32>((_S401.w))))) * vec3<f32>(_S400);
}

fn shade_material_surface_0( _S418 : u32,  _S419 : u32,  _S420 : Out_0,  _S421 : vec2<f32>,  _S422 : vec2<f32>,  _S423 : vec2<f32>,  _S424 : vec3<f32>,  _S425 : vec3<f32>,  _S426 : f32,  _S427 : f32) -> vec4<f32>
{
    var has_studio_0 : bool = ((materials_0[_S418].grade_0.w) > 0.0f);
    var _S428 : vec3<f32> = vec3<f32>(0.0f);
    var schlick_0 : f32;
    var f_d_0 : f32;
    var lstudio_0 : vec3<f32>;
    if(has_studio_0)
    {
        if(((max(abs(_S423.x), abs(_S423.y))) <= 9.99999986991104e+14f))
        {
            schlick_0 = 1.0f / sqrt(1.0f + dot(_S423, _S423));
        }
        else
        {
            schlick_0 = 0.0f;
        }
        var one_m_0 : f32 = 1.0f - schlick_0;
        var one_m2_0 : f32 = one_m_0 * one_m_0;
        var schlick_1 : f32 = one_m2_0 * one_m2_0 * one_m_0;
        var f0_d_0 : f32 = materials_0[_S418].optics_0.x;
        var _S429 : f32 = f0_d_0 + (1.0f - f0_d_0) * schlick_1;
        var _S430 : vec3<f32> = eval_studio_0(_S418, _S419, _S420, _S421, _S422, _S423);
        schlick_0 = schlick_1;
        f_d_0 = _S429;
        lstudio_0 = _S430;
    }
    else
    {
        schlick_0 = 0.0f;
        f_d_0 = 0.0f;
        lstudio_0 = _S428;
    }
    var metal_0 : f32 = clamp(materials_0[_S418].surface_0.x, 0.0f, 1.0f);
    var _S431 : f32 = max(materials_0[_S418].emission_0.w, 0.0f);
    var out_lin_0 : vec3<f32> = _S425 * vec3<f32>((1.0f - metal_0)) * vec3<f32>((1.0f - f_d_0)) + mix(vec3<f32>(f_d_0), _S424 + (vec3<f32>(1.0f) - _S424) * vec3<f32>(schlick_0), vec3<f32>(metal_0)) * lstudio_0 + materials_0[_S418].emission_0.xyz;
    var spec_a_0 : f32;
    if(has_studio_0)
    {
        spec_a_0 = clamp(f_d_0, 0.0f, 1.0f);
    }
    else
    {
        spec_a_0 = 0.0f;
    }
    var sa_0 : f32 = clamp(_S426 + (1.0f - _S426) * max(max(spec_a_0, metal_0), clamp(_S431, 0.0f, 1.0f)), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S432 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S432) * _S432;
    }
    else
    {
        enc_0 = _S428;
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S427 * sa_0)), _S428, vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S433 : u32,  _S434 : u32,  _S435 : Out_0,  _S436 : vec2<f32>,  _S437 : vec2<f32>,  _S438 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S434].c0_0.w, 0.0f, 1.0f);
    var _S439 : u32 = materials_0[_S433].meta_1.x;
    var _S440 : bool;
    if(((_S439 & (u32(65536)))) != u32(0))
    {
        _S440 = true;
    }
    else
    {
        _S440 = ((materials_0[_S433].depth_rim_0.z) <= 0.0f);
    }
    if(_S440)
    {
        _S440 = true;
    }
    else
    {
        _S440 = (op_0 <= 0.0f);
    }
    if(_S440)
    {
        _S440 = true;
    }
    else
    {
        if(((materials_0[_S433].rim_light_colour_0.w) <= 0.0f))
        {
            _S440 = ((materials_0[_S433].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S440 = false;
        }
    }
    if(_S440)
    {
        return vec4<f32>(0.0f);
    }
    var _S441 : vec4<f32> = instances_0[_S434].box_0;
    var _S442 : vec4<f32> = materials_0[_S433].depth_rim_0;
    var cov_1 : f32 = clamp(band_cover_0(- _S438, min(instances_0[_S434].box_0.z, instances_0[_S434].box_0.w), materials_0[_S433].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_1 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = ((_S439 & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S441.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S437;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S436;
    }
    else
    {
        d_dir_0 = _S435.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S442.w * 0.01745329238474369f;
    var _S443 : f32 = cos(rad_0);
    var _S444 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S443, _S444);
    var len_4 : f32 = abs(ref_size_0.x * _S443) + abs(ref_size_0.y * _S444);
    if((len_4 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_4);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_15 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S433].rim_light_colour_0, materials_0[_S433].rim_light_colour2_0, vec4<f32>(clamp(t_15 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S433].rim_light_colour2_0, materials_0[_S433].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S433].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_15 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_1 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S445 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S446 : Out_0 = Out_0( position_5, _S445.index_6, _S445.turned_5 );
    var _S447 : u32 = _S445.index_6;
    var _S448 : u32 = instances_0[_S447].meta_0.w;
    var _S449 : u32 = (_S448 >> (u32(8)));
    if(((_S448 & (u32(128)))) != u32(0))
    {
        var _S450 : pixelOutput_4 = pixelOutput_4( eval_material_shadow_0(_S449, _S445.index_6, _S446) );
        return _S450;
    }
    var _S451 : vec2<f32> = shape_pos_0(_S445.index_6, _S446);
    var _S452 : vec4<f32> = instances_0[_S447].box_0;
    var _S453 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S447].box_0.zw;
    var centre_12 : vec2<f32> = instances_0[_S447].box_0.xy + _S453;
    var _S454 : f32 = min(_S453.x, _S453.y);
    var _S455 : vec4<f32> = instances_0[_S447].c0_0;
    var op_1 : f32 = clamp(instances_0[_S447].c0_0.w, 0.0f, 1.0f);
    var folded_0 : bool;
    if(!(_S454 > 0.0f))
    {
        folded_0 = true;
    }
    else
    {
        folded_0 = !(op_1 > 0.0f);
    }
    if(folded_0)
    {
        var _S456 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S456;
    }
    if(((_S455.y) > 0.0f))
    {
        folded_0 = ((_S455.z) > 0.0f);
    }
    else
    {
        folded_0 = false;
    }
    var _S457 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S447].radii_0, _S457, vec4<f32>(_S454));
    var d_true_0 : f32;
    var _S458 : vec2<f32> = vec2<f32>(0.0f);
    var folded_u_0 : vec2<f32> = _S458;
    var folded_h_0 : f32 = 0.0f;
    var has_folded_grad_0 : bool;
    var cover_5 : f32;
    if(folded_0)
    {
        if((((materials_0[_S449].meta_1.x) & (u32(65536)))) != u32(0))
        {
            d_true_0 = lens_outline_0(_S445.index_6, _S451);
            const _S459 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S460 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_7 : f32 = length(vec2<f32>(lens_outline_0(_S445.index_6, _S451 + _S459) - lens_outline_0(_S445.index_6, _S451 - _S459), lens_outline_0(_S445.index_6, _S451 + _S460) - lens_outline_0(_S445.index_6, _S451 - _S460)));
            if((n_7 > 0.0f))
            {
                cover_5 = d_true_0 / n_7;
            }
            else
            {
                cover_5 = d_true_0;
            }
            d_true_0 = cover_5;
            has_folded_grad_0 = false;
        }
        else
        {
            var _S461 : f32 = _S451.y;
            if(((abs(_S461)) < 6.5536e+04f))
            {
                has_folded_grad_0 = ((abs(_S455.x)) < 6.5536e+04f);
            }
            else
            {
                has_folded_grad_0 = false;
            }
            if(has_folded_grad_0)
            {
                has_folded_grad_0 = ((abs(_S461 - _S455.x)) >= (_S455.z + 0.50999999046325684f));
            }
            else
            {
                has_folded_grad_0 = false;
            }
            if(has_folded_grad_0)
            {
                d_true_0 = rounded_box_0(_S451 - centre_12, _S453, r_true_2);
            }
            else
            {
                folded_outline_grad_0(_S451 - centre_12, centre_12, _S451, _S453, r_true_2, _S455, i32(1), ((_S448 & (u32(32)))) != u32(0), &(d_true_0), &(folded_u_0), &(folded_h_0));
            }
            has_folded_grad_0 = !has_folded_grad_0;
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S462 : f32 = min(_S452.z, _S452.w);
        var _S463 : f32 = rounded_box_0(_S451 - centre_12, _S453, r_true_2);
        d_true_0 = _S463;
        cover_5 = clamp(span_over_0(min(- _S463, _S462 * 0.5f), 0.0f, _S462), 0.0f, 1.0f);
        has_folded_grad_0 = false;
    }
    var cov_2 : f32 = cover_5 * op_1;
    if(!(cov_2 > 0.0f))
    {
        var _S464 : pixelOutput_4 = pixelOutput_4( _S457 );
        return _S464;
    }
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S447].p0_0.x / 255.0f;
    var force_fallback_0 : bool = ((_S448 & (u32(8)))) != u32(0);
    var _S465 : f32 = materials_0[_S449].grade_0.w;
    var has_studio_1 : bool = (_S465 > 0.0f);
    var _S466 : vec4<f32> = materials_0[_S449].surface_0;
    var metal_1 : f32 = clamp(materials_0[_S449].surface_0.x, 0.0f, 1.0f);
    var _S467 : f32 = max(materials_0[_S449].emission_0.w, 0.0f);
    var _S468 : vec4<f32> = materials_0[_S449].absorption_glow_0;
    var has_absorption_0 : bool;
    if(((materials_0[_S449].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S468.y) > 0.0f);
    }
    if(has_absorption_0)
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S468.z) > 0.0f);
    }
    var need_dome_0 : bool;
    if((((materials_0[_S449].meta_1.x) & (u32(65536)))) == u32(0))
    {
        if(has_studio_1)
        {
            need_dome_0 = true;
        }
        else
        {
            need_dome_0 = (metal_1 > 0.0f);
        }
        if(need_dome_0)
        {
            need_dome_0 = true;
        }
        else
        {
            need_dome_0 = (_S467 > 0.0f);
        }
        if(need_dome_0)
        {
            need_dome_0 = true;
        }
        else
        {
            if(force_fallback_0)
            {
                need_dome_0 = has_absorption_0;
            }
            else
            {
                need_dome_0 = false;
            }
        }
    }
    else
    {
        need_dome_0 = false;
    }
    var surface_premul_0 : vec4<f32>;
    if(need_dome_0)
    {
        var local_8 : vec2<f32> = _S451 - centre_12;
        var grad_rim_0 : vec2<f32> = _S458;
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        var h_rim_0 : f32 = 0.0f;
        var dummy_k_0 : f32 = 0.0f;
        if(((materials_0[_S449].optics_0.z) > 0.0f))
        {
            if(has_studio_1)
            {
                need_dome_0 = true;
            }
            else
            {
                if(force_fallback_0)
                {
                    need_dome_0 = has_absorption_0;
                }
                else
                {
                    need_dome_0 = false;
                }
            }
        }
        else
        {
            need_dome_0 = false;
        }
        if(need_dome_0)
        {
            eval_material_rim_0(_S449, local_8, centre_12, _S451, _S453, _S454, r_true_2, _S455, folded_0, d_true_0, has_folded_grad_0, folded_u_0, folded_h_0, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0), &(h_rim_0), &(dummy_k_0));
        }
        var _S469 : f32 = materials_0[_S449].depth_rim_0.y;
        if(_S469 != 0.0f)
        {
            if(has_studio_1)
            {
                folded_0 = true;
            }
            else
            {
                if(force_fallback_0)
                {
                    folded_0 = has_absorption_0;
                }
                else
                {
                    folded_0 = false;
                }
            }
            need_dome_0 = folded_0;
        }
        else
        {
            need_dome_0 = false;
        }
        var dome_n_0 : vec2<f32> = _S458;
        var dome_dm_0 : f32 = 0.0f;
        var dome_has_fold_0 : bool = false;
        var dome_fold_num_0 : f32 = 0.0f;
        var dome_ok_0 : bool;
        if(need_dome_0)
        {
            var _S470 : bool = eval_dome_terms_0(local_8, _S451.y, _S453, _S454, _S455, &(dome_n_0), &(dome_dm_0), &(dome_has_fold_0), &(dome_fold_num_0));
            dome_ok_0 = _S470;
        }
        else
        {
            dome_ok_0 = false;
        }
        if(has_studio_1)
        {
            folded_0 = dome_ok_0;
        }
        else
        {
            folded_0 = false;
        }
        var grad_dome_0 : vec2<f32>;
        if(folded_0)
        {
            grad_dome_0 = eval_dome_normal_terms_0(_S469, dome_n_0, dome_dm_0, dome_has_fold_0, dome_fold_num_0, _S454, _S455);
        }
        else
        {
            grad_dome_0 = _S458;
        }
        var grad_normal_0 : vec2<f32>;
        if(has_studio_1)
        {
            grad_normal_0 = grad_rim_0 + grad_dome_0;
        }
        else
        {
            grad_normal_0 = _S458;
        }
        var base_lin_0 : vec3<f32> = materials_0[_S449].base_colour_0.xyz;
        var base_a_0 : f32 = clamp(materials_0[_S449].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32>;
        if(has_studio_1)
        {
            diff_env_0 = studio_diffuse_env_0(_S465);
        }
        else
        {
            diff_env_0 = vec3<f32>(1.0f);
        }
        var body_a_0 : f32;
        var body_lin_0 : vec3<f32>;
        if(force_fallback_0)
        {
            if(has_absorption_0)
            {
                folded_0 = dome_ok_0;
            }
            else
            {
                folded_0 = false;
            }
            if(folded_0)
            {
                body_a_0 = eval_dome_height_terms_0(_S469, dome_dm_0, _S454);
            }
            else
            {
                body_a_0 = 0.0f;
            }
            if(has_absorption_0)
            {
                body_lin_0 = eval_absorption_atten_0(_S449, h_rim_0, body_a_0);
            }
            else
            {
                body_lin_0 = vec3<f32>(1.0f);
            }
            var f_a_0 : f32 = (1.0f - clamp(_S466.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * (materials_0[_S449].fallback_tail_0.xyz * body_lin_0);
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_material_surface_0(_S449, _S445.index_6, _S446, _S451, centre_12, grad_normal_0, base_lin_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_2);
    }
    else
    {
        if(force_fallback_0)
        {
            surface_premul_0 = vec4<f32>(materials_0[_S449].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S449].base_colour_0;
        }
        var a_20 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_2;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_20), a_20);
    }
    var _S471 : vec4<f32> = eval_rim_light_0(_S449, _S445.index_6, _S446, _S451, centre_12, d_true_0);
    var _S472 : pixelOutput_4 = pixelOutput_4( _S471 + vec4<f32>((1.0f - _S471.w)) * surface_premul_0 );
    return _S472;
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
fn material_glow_main( _S473 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S474 : Out_0 = Out_0( position_6, _S473.index_7, _S473.turned_6 );
    var _S475 : u32 = _S473.index_7;
    var _S476 : u32 = instances_0[_S475].meta_0.w;
    var glow_r_0 : f32 = materials_0[(_S476 >> (u32(8)))].absorption_glow_0.w;
    var _S477 : f32 = max(materials_0[(_S476 >> (u32(8)))].emission_0.w, 0.0f);
    var _S478 : vec4<f32> = instances_0[_S475].c0_0;
    var op_2 : f32 = clamp(instances_0[_S475].c0_0.w, 0.0f, 1.0f);
    var _S479 : vec3<f32> = max(materials_0[(_S476 >> (u32(8)))].emission_0.xyz, vec3<f32>(0.0f));
    var _S480 : bool;
    if(!(glow_r_0 > 0.0f))
    {
        _S480 = true;
    }
    else
    {
        _S480 = !(_S477 > 0.0f);
    }
    if(_S480)
    {
        _S480 = true;
    }
    else
    {
        _S480 = !(op_2 > 0.0f);
    }
    if(_S480)
    {
        _S480 = true;
    }
    else
    {
        _S480 = ((_S479.x + _S479.y + _S479.z) <= 0.0f);
    }
    if(_S480)
    {
        var _S481 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S481;
    }
    var _S482 : vec2<f32> = shape_pos_0(_S473.index_7, _S474);
    var _S483 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S475].box_0.zw;
    var centre_13 : vec2<f32> = instances_0[_S475].box_0.xy + _S483;
    var _S484 : f32 = min(_S483.x, _S483.y);
    if(!(_S484 > 0.0f))
    {
        var _S485 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S485;
    }
    var _S486 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_3 : vec4<f32> = clamp(instances_0[_S475].radii_0, _S486, vec4<f32>(_S484));
    var d_15 : f32;
    if(((_S478.y) > 0.0f))
    {
        _S480 = ((_S478.z) > 0.0f);
    }
    else
    {
        _S480 = false;
    }
    if(_S480)
    {
        var _S487 : vec2<f32> = _S482 - centre_13;
        var d_box_check_1 : f32 = rounded_box_0(_S487, _S483, r_true_3);
        var _S488 : f32 = _S482.y;
        if(((abs(_S488)) < 6.5536e+04f))
        {
            _S480 = ((abs(_S478.x)) < 6.5536e+04f);
        }
        else
        {
            _S480 = false;
        }
        if(_S480)
        {
            _S480 = ((abs(_S488 - _S478.x)) >= (_S478.z + max(d_box_check_1, 0.0f) + 1.0f));
        }
        else
        {
            _S480 = false;
        }
        if(_S480)
        {
            d_15 = d_box_check_1;
        }
        else
        {
            var dummy_u_1 : vec2<f32>;
            var dummy_h_1 : f32;
            folded_outline_grad_0(_S487, centre_13, _S482, _S483, r_true_3, _S478, i32(2), ((_S476 & (u32(32)))) != u32(0), &(d_15), &(dummy_u_1), &(dummy_h_1));
        }
    }
    else
    {
        d_15 = rounded_box_0(_S482 - centre_13, _S483, r_true_3);
    }
    var glow_cover_0 : f32 = clamp(0.5f - 0.5f * erf_of_0(d_15 / (glow_r_0 * 0.5f * 1.4142135381698608f)), 0.0f, 1.0f);
    if(!(glow_cover_0 > 0.0f))
    {
        var _S489 : pixelOutput_5 = pixelOutput_5( _S486 );
        return _S489;
    }
    var cov_op_0 : f32 = glow_cover_0 * op_2;
    var glow_val_0 : vec3<f32> = _S479 * vec3<f32>(cov_op_0);
    var glow_srgb_0 : vec3<f32> = mat_linear_to_srgb_0(glow_val_0);
    var _S490 : f32 = glow_srgb_0.x;
    var _S491 : f32 = glow_srgb_0.y;
    var _S492 : f32 = glow_srgb_0.z;
    var _S493 : f32 = max(clamp(_S477 * cov_op_0, 0.0f, 1.0f), max(_S490, max(_S491, _S492)));
    if((_S493 <= 9.9999997473787516e-06f))
    {
        var _S494 : pixelOutput_5 = pixelOutput_5( _S486 );
        return _S494;
    }
    var noise_1 : f32 = (ig_dither_noise_0(position_6.xy) - 0.5f) * instances_0[_S475].p0_0.x / 255.0f;
    var _S495 : f32;
    if(((glow_val_0.x) > 0.0f))
    {
        _S495 = clamp(_S490 + noise_1 * _S493, 0.0f, _S493);
    }
    else
    {
        _S495 = 0.0f;
    }
    var _S496 : f32;
    if(((glow_val_0.y) > 0.0f))
    {
        _S496 = clamp(_S491 + noise_1 * _S493, 0.0f, _S493);
    }
    else
    {
        _S496 = 0.0f;
    }
    var _S497 : f32;
    if(((glow_val_0.z) > 0.0f))
    {
        _S497 = clamp(_S492 + noise_1 * _S493, 0.0f, _S493);
    }
    else
    {
        _S497 = 0.0f;
    }
    var _S498 : pixelOutput_5 = pixelOutput_5( vec4<f32>(vec3<f32>(_S495, _S496, _S497), _S493) );
    return _S498;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S499 : u32 = input_0.index_0;
    var _S500 : u32 = instances_0[_S499].meta_0.w;
    var _S501 : u32 = (_S500 >> (u32(8)));
    var _S502 : vec2<f32> = shape_pos_0(input_0.index_0, input_0);
    var _S503 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S499].box_0.zw;
    var centre_14 : vec2<f32> = instances_0[_S499].box_0.xy + _S503;
    var _S504 : f32 = min(_S503.x, _S503.y);
    var _S505 : bool;
    if(!(_S504 > 0.0f))
    {
        _S505 = true;
    }
    else
    {
        _S505 = !((instances_0[_S499].c0_0.w) > 0.0f);
    }
    if(_S505)
    {
        return 0.0f;
    }
    var d_16 : f32;
    if((((materials_0[_S501].meta_1.x) & (u32(65536)))) != u32(0))
    {
        var _S506 : vec4<f32> = instances_0[_S499].c0_0;
        if(((instances_0[_S499].c0_0.y) > 0.0f))
        {
            d_16 = lens_outline_0(input_0.index_0, _S502);
            const _S507 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S508 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_8 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, _S502 + _S507) - lens_outline_0(input_0.index_0, _S502 - _S507), lens_outline_0(input_0.index_0, _S502 + _S508) - lens_outline_0(input_0.index_0, _S502 - _S508)));
            var _S509 : f32;
            if((n_8 > 0.0f))
            {
                _S509 = d_16 / n_8;
            }
            else
            {
                _S509 = d_16;
            }
            d_16 = _S509;
        }
        else
        {
            d_16 = rounded_box_0(_S502 - centre_14, _S503, instances_0[_S499].radii_0);
        }
        return clamp(0.5f - d_16, 0.0f, 1.0f) * _S506.w;
    }
    var local_9 : vec2<f32> = _S502 - centre_14;
    var r_true_4 : vec4<f32> = clamp(instances_0[_S499].radii_0, vec4<f32>(0.0f), vec4<f32>(_S504));
    var _S510 : vec4<f32> = instances_0[_S499].c0_0;
    if(((instances_0[_S499].c0_0.y) > 0.0f))
    {
        _S505 = ((_S510.z) > 0.0f);
    }
    else
    {
        _S505 = false;
    }
    if(_S505)
    {
        var _S511 : f32 = _S502.y;
        if(((abs(_S511)) < 6.5536e+04f))
        {
            _S505 = ((abs(_S510.x)) < 6.5536e+04f);
        }
        else
        {
            _S505 = false;
        }
        if(_S505)
        {
            _S505 = ((abs(_S511 - _S510.x)) >= (_S510.z + 0.50999999046325684f));
        }
        else
        {
            _S505 = false;
        }
        _S505 = !_S505;
    }
    else
    {
        _S505 = false;
    }
    if(_S505)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(local_9, centre_14, _S502, _S503, r_true_4, _S510, i32(1), ((_S500 & (u32(32)))) != u32(0), &(d_16), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_16 = rounded_box_0(local_9, _S503, r_true_4);
    }
    var cover_6 : f32 = clamp(0.5f - d_16, 0.0f, 1.0f) * clamp(_S510.w, 0.0f, 1.0f);
    if(!(cover_6 > 0.0f))
    {
        return 0.0f;
    }
    var rim_a_1 : f32 = eval_rim_light_0(_S501, input_0.index_0, input_0, _S502, centre_14, d_16).w;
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
fn material_glass_punch_main( _S512 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S513 : Out_0 = Out_0( position_7, _S512.index_8, _S512.turned_7 );
    var _S514 : pixelOutput_6 = pixelOutput_6( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S513)) );
    return _S514;
}

fn eval_dome_disp_terms_0( rb_0 : f32,  n_9 : vec2<f32>,  dm_2 : f32,  has_fold_t_1 : bool,  fold_num_1 : f32,  rho0_3 : f32,  fold_info_17 : vec4<f32>) -> vec2<f32>
{
    if(rb_0 == 0.0f)
    {
        return vec2<f32>(0.0f);
    }
    var s_13 : f32 = -2.0f * rb_0 * dm_2;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_13)) * n_9;
    var _S515 : bool;
    if(has_fold_t_1)
    {
        _S515 = fold_num_1 != 0.0f;
    }
    else
    {
        _S515 = false;
    }
    if(_S515)
    {
        disp_dome_0[i32(1)] = disp_dome_0[i32(1)] + s_13 * rho0_3 * fold_num_1 / fold_info_17.z;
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

fn mat_srgb_to_linear_ch_0( c_11 : f32) -> f32
{
    var x_3 : f32 = clamp(c_11, 0.0f, 1.0f);
    var _S516 : f32;
    if((x_3 <= 0.040449999272823334f))
    {
        _S516 = x_3 / 12.920000076293945f;
    }
    else
    {
        _S516 = pow((x_3 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S516;
}

fn mat_srgb_to_linear_0( c_12 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_12.x), mat_srgb_to_linear_ch_0(c_12.y), mat_srgb_to_linear_ch_0(c_12.z));
}

fn glass_screen_vector_0( _S517 : u32,  _S518 : vec2<f32>) -> vec2<f32>
{
    var _S519 : f32 = instances_0[_S517].p2_0.x;
    var _S520 : f32 = _S518.x;
    var _S521 : f32 = instances_0[_S517].p2_0.y;
    var _S522 : f32 = _S518.y;
    return vec2<f32>(_S519 * _S520 - _S521 * _S522, _S521 * _S520 + _S519 * _S522);
}

fn sample_material_backdrop_0( _S523 : u32,  _S524 : vec2<f32>,  _S525 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S523].meta_0.y + frame_0.lens_base_0);
    var _S526 : vec2<f32> = instances_0[_S523].p1_0.xy;
    var _S527 : vec2<f32> = instances_0[_S523].p1_0.zw;
    var _S528 : vec4<f32> = sample_lens_page_0(slot_1, (_S524 - _S526) / _S527);
    var c_13 : vec4<f32>;
    if(((dot(_S525, _S525)) > 0.0f))
    {
        var s_14 : i32 = i32(1);
        c_13 = _S528;
        loop
        {
            if((s_14 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_14 : vec4<f32> = c_13 + sample_lens_page_0(slot_1, (_S524 + _S525 * vec2<f32>((f32(s_14) / 7.0f)) - _S526) / _S527);
            s_14 = s_14 + i32(1);
            c_13 = c_14;
        }
        c_13 = c_13 / vec4<f32>(8.0f);
    }
    else
    {
        c_13 = _S528;
    }
    return c_13;
}

fn sample_material_rim_backdrop_0( _S529 : u32,  _S530 : vec2<f32>,  _S531 : vec2<f32>) -> vec4<f32>
{
    var slot_2 : u32 = find_page_0(instances_0[_S529].meta_0.y + frame_0.lens_base_0 + u32(64));
    var _S532 : vec2<f32> = instances_0[_S529].c1_0.xy;
    var _S533 : vec2<f32> = instances_0[_S529].c1_0.zw;
    var _S534 : vec4<f32> = sample_lens_page_0(slot_2, (_S530 - _S532) / _S533);
    var c_15 : vec4<f32>;
    if(((dot(_S531, _S531)) > 0.0f))
    {
        var s_15 : i32 = i32(1);
        c_15 = _S534;
        loop
        {
            if((s_15 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_16 : vec4<f32> = c_15 + sample_lens_page_0(slot_2, (_S530 + _S531 * vec2<f32>((f32(s_15) / 7.0f)) - _S532) / _S533);
            s_15 = s_15 + i32(1);
            c_15 = c_16;
        }
        c_15 = c_15 / vec4<f32>(8.0f);
    }
    else
    {
        c_15 = _S534;
    }
    return c_15;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S535 : u32 = input_1.index_0;
    var _S536 : u32 = instances_0[_S535].meta_0.w;
    var _S537 : u32 = (_S536 >> (u32(8)));
    var _S538 : vec2<f32> = shape_pos_0(input_1.index_0, input_1);
    var _S539 : vec4<f32> = instances_0[_S535].c0_0;
    var opacity_1 : f32 = instances_0[_S535].c0_0.w;
    var dither_1 : f32 = instances_0[_S535].p0_0.x;
    var _S540 : vec4<f32> = materials_0[_S537].grade_0;
    var vivid_1 : f32 = materials_0[_S537].grade_0.z;
    var _S541 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S535].box_0.zw;
    var centre_15 : vec2<f32> = instances_0[_S535].box_0.xy + _S541;
    var _S542 : f32 = min(_S541.x, _S541.y);
    var rim_active_1 : bool;
    if(!(_S542 > 0.0f))
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = !(opacity_1 > 0.0f);
    }
    if(rim_active_1)
    {
        (*out_premul_0) = vec4<f32>(0.0f);
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S543 : vec4<u32> = materials_0[_S537].meta_1;
    var _S544 : u32 = materials_0[_S537].meta_1.x;
    var in_fold_0 : bool;
    var g_8 : vec2<f32>;
    var q_10 : vec2<f32>;
    var smear_1 : vec2<f32>;
    var d_17 : f32;
    var n_10 : f32;
    if(((_S544 & (u32(65536)))) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S537].optics_0.y;
        var band_1 : f32 = materials_0[_S537].optics_0.z;
        var scatter_1 : f32 = _S540.y;
        var rim_curve_1 : f32 = materials_0[_S537].optics_0.w;
        var _S545 : vec2<f32> = vec2<f32>(0.0f);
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
        var _S546 : bool = ((_S539.y) > 0.0f);
        if(_S546)
        {
            var _S547 : f32 = lens_outline_0(input_1.index_0, _S538);
            const _S548 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S549 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_9 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, _S538 + _S548) - lens_outline_0(input_1.index_0, _S538 - _S548), lens_outline_0(input_1.index_0, _S538 + _S549) - lens_outline_0(input_1.index_0, _S538 - _S549));
            var n_11 : f32 = length(g_9);
            if((n_11 > 0.0f))
            {
                d_17 = _S547 / n_11;
            }
            else
            {
                d_17 = _S547;
            }
            n_10 = n_11;
            g_8 = g_9;
        }
        else
        {
            d_17 = rounded_box_0(_S538 - centre_15, _S541, instances_0[_S535].radii_0);
            n_10 = 0.0f;
            g_8 = _S545;
        }
        var coverage_1 : f32 = clamp(0.5f - d_17, 0.0f, 1.0f) * opacity_1;
        if(!(coverage_1 > 0.0f))
        {
            (*out_premul_0) = vec4<f32>(0.0f);
            (*out_cover_0) = 0.0f;
            return;
        }
        if(!_S546)
        {
            in_fold_0 = rim_active_1;
        }
        else
        {
            in_fold_0 = false;
        }
        if(in_fold_0)
        {
            in_fold_0 = ((- d_17) < band_1);
        }
        else
        {
            in_fold_0 = false;
        }
        if(in_fold_0)
        {
            const _S550 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S551 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_10 : vec2<f32> = vec2<f32>(rounded_box_0(_S538 + _S550 - centre_15, _S541, instances_0[_S535].radii_0) - rounded_box_0(_S538 - _S550 - centre_15, _S541, instances_0[_S535].radii_0), rounded_box_0(_S538 + _S551 - centre_15, _S541, instances_0[_S535].radii_0) - rounded_box_0(_S538 - _S551 - centre_15, _S541, instances_0[_S535].radii_0));
            n_10 = length(g_10);
            g_8 = g_10;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_17) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var k_11 : f32 = clamp(1.0f - - d_17 / band_1, 0.0f, 1.0f);
            if((n_10 > 0.0f))
            {
                rim_active_1 = (k_11 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_10 : vec2<f32> = _S538 - centre_15;
                    var _S552 : f32 = local_10.x;
                    var r_corner_1 : f32;
                    if((_S552 < 0.0f))
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_17 = instances_0[_S535].radii_0.x;
                        }
                        else
                        {
                            d_17 = instances_0[_S535].radii_0.w;
                        }
                        r_corner_1 = d_17;
                    }
                    else
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_17 = instances_0[_S535].radii_0.y;
                        }
                        else
                        {
                            d_17 = instances_0[_S535].radii_0.z;
                        }
                        r_corner_1 = d_17;
                    }
                    var _S553 : vec2<f32> = max(_S541 - vec2<f32>(min(r_corner_1, _S542)), _S545);
                    var _S554 : f32 = _S553.x;
                    var _S555 : f32 = _S553.y;
                    var edge_pos_1 : f32;
                    if((_S554 >= _S555))
                    {
                        if((_S554 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S552)) < _S554);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S552) / max(_S554, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S555 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_10.y)) < _S555);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_10.y) / max(_S555, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S556 : f32 = k_11 * k_11;
                    var _S557 : vec2<f32> = (vec2<f32>(0) - g_8) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_11, _S556, 0.5f * rim_curve_1) * taper_2));
                    q_10 = _S538 + g_8 / vec2<f32>(n_10) * vec2<f32>(reach_1) * vec2<f32>((mix(_S556, _S556 * k_11, rim_curve_1) * taper_2));
                    smear_1 = _S557;
                }
                else
                {
                    var _S558 : vec2<f32> = vec2<f32>(k_11);
                    var _S559 : vec2<f32> = (vec2<f32>(0) - g_8) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * _S558;
                    q_10 = _S538 + g_8 / vec2<f32>(n_10) * vec2<f32>(reach_1) * _S558 * _S558;
                    smear_1 = _S559;
                }
            }
            else
            {
                q_10 = _S538;
                smear_1 = _S545;
            }
        }
        else
        {
            q_10 = _S538;
            smear_1 = _S545;
        }
        if(((_S536 & (u32(4)))) != u32(0))
        {
            var _S560 : vec2<f32> = glass_screen_vector_0(input_1.index_0, smear_1);
            q_10 = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, q_10 - _S538);
            smear_1 = _S560;
        }
        var c_17 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_10, smear_1).xyz;
        var _S561 : vec3<f32> = vec3<f32>(dot(c_17, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_18 : vec3<f32> = mix(clamp(_S561 + (c_17 - _S561) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S537].tint_0.xyz, vec3<f32>(materials_0[_S537].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(input_1.position_0.xy) - 0.5f) * dither_1 / 255.0f));
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_18 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_11 : vec2<f32> = _S538 - centre_15;
    var _S562 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_5 : vec4<f32> = clamp(instances_0[_S535].radii_0, _S562, vec4<f32>(_S542));
    if(((_S539.y) > 0.0f))
    {
        rim_active_1 = ((_S539.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        var _S563 : f32 = _S538.y;
        if(((abs(_S563)) < 6.5536e+04f))
        {
            in_fold_0 = ((abs(_S539.x)) < 6.5536e+04f);
        }
        else
        {
            in_fold_0 = false;
        }
        if(in_fold_0)
        {
            in_fold_0 = ((abs(_S563 - _S539.x)) >= (_S539.z + 0.50999999046325684f));
        }
        else
        {
            in_fold_0 = false;
        }
        in_fold_0 = !in_fold_0;
    }
    else
    {
        in_fold_0 = false;
    }
    var d_18 : f32;
    var _S564 : vec2<f32> = vec2<f32>(0.0f);
    var folded_u_1 : vec2<f32> = _S564;
    var folded_h_1 : f32 = 0.0f;
    if(in_fold_0)
    {
        folded_outline_grad_0(local_11, centre_15, _S538, _S541, r_true_5, _S539, i32(1), ((_S536 & (u32(32)))) != u32(0), &(d_18), &(folded_u_1), &(folded_h_1));
    }
    else
    {
        d_18 = rounded_box_0(local_11, _S541, r_true_5);
    }
    var cover_7 : f32 = clamp(0.5f - d_18, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    if(!(cover_7 > 0.0f))
    {
        (*out_premul_0) = _S562;
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S565 : f32 = _S540.w;
    var has_studio_2 : bool = (_S565 > 0.0f);
    var _S566 : vec4<f32> = materials_0[_S537].surface_0;
    var metal_2 : f32 = clamp(materials_0[_S537].surface_0.x, 0.0f, 1.0f);
    var _S567 : f32 = max(materials_0[_S537].emission_0.w, 0.0f);
    var _S568 : vec4<f32> = materials_0[_S537].absorption_glow_0;
    var has_absorption_1 : bool;
    if(((materials_0[_S537].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S568.y) > 0.0f);
    }
    if(has_absorption_1)
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S568.z) > 0.0f);
    }
    var grad_rim_1 : vec2<f32> = _S564;
    var disp_rim_0 : vec2<f32> = _S564;
    var smear_2 : vec2<f32> = _S564;
    var h_rim_1 : f32 = 0.0f;
    var rim_k_0 : f32 = 0.0f;
    var rim_soft_0 : f32 = (bitcast<f32>((_S543.y)));
    var rim_soft_active_0 : bool;
    if(((_S536 & (u32(2)))) != u32(0))
    {
        rim_soft_active_0 = (rim_soft_0 > 0.0f);
    }
    else
    {
        rim_soft_active_0 = false;
    }
    var _S569 : vec4<f32> = materials_0[_S537].optics_0;
    var need_dome_1 : bool;
    if(((materials_0[_S537].optics_0.z) > 0.0f))
    {
        if((_S569.y) != 0.0f)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = ((_S540.y) > 0.0f);
        }
        if(need_dome_1)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = has_studio_2;
        }
        if(need_dome_1)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = has_absorption_1;
        }
        if(need_dome_1)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = rim_soft_active_0;
        }
    }
    else
    {
        need_dome_1 = false;
    }
    if(need_dome_1)
    {
        eval_material_rim_0(_S537, local_11, centre_15, _S538, _S541, _S542, r_true_5, _S539, rim_active_1, d_18, in_fold_0, folded_u_1, folded_h_1, &(grad_rim_1), &(disp_rim_0), &(smear_2), &(h_rim_1), &(rim_k_0));
    }
    var dome_rb_0 : f32 = (bitcast<f32>((_S543.z)));
    if(dome_rb_0 != 0.0f)
    {
        need_dome_1 = true;
    }
    else
    {
        if((materials_0[_S537].depth_rim_0.y) != 0.0f)
        {
            if(has_studio_2)
            {
                rim_active_1 = true;
            }
            else
            {
                rim_active_1 = has_absorption_1;
            }
        }
        else
        {
            rim_active_1 = false;
        }
        need_dome_1 = rim_active_1;
    }
    var dome_n_1 : vec2<f32> = _S564;
    var dome_dm_1 : f32 = 0.0f;
    var dome_has_fold_1 : bool = false;
    var dome_fold_num_1 : f32 = 0.0f;
    var dome_ok_1 : bool;
    if(need_dome_1)
    {
        var _S570 : bool = eval_dome_terms_0(local_11, _S538.y, _S541, _S542, _S539, &(dome_n_1), &(dome_dm_1), &(dome_has_fold_1), &(dome_fold_num_1));
        dome_ok_1 = _S570;
    }
    else
    {
        dome_ok_1 = false;
    }
    if(dome_ok_1)
    {
        g_8 = eval_dome_disp_terms_0(dome_rb_0, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S542, _S539);
    }
    else
    {
        g_8 = _S564;
    }
    var _S571 : vec2<f32> = vec2<f32>(_S569.y);
    var _S572 : vec2<f32> = _S538 + _S571 * disp_rim_0 + g_8;
    if(((_S536 & (u32(4)))) != u32(0))
    {
        var _S573 : vec2<f32> = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, _S571 * disp_rim_0 + g_8);
        smear_2 = glass_screen_vector_0(input_1.index_0, smear_2);
        q_10 = _S573;
    }
    else
    {
        q_10 = _S572;
    }
    if(rim_soft_active_0)
    {
        rim_active_1 = (rim_k_0 > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    var sample_0 : vec4<f32>;
    if(rim_active_1)
    {
        var soft_w_0 : f32 = smoothstep01_0(2.0f * rim_k_0) * clamp(rim_soft_0 * 2.0f, 0.0f, 1.0f);
        if((soft_w_0 >= 1.0f))
        {
            sample_0 = sample_material_rim_backdrop_0(input_1.index_0, q_10, smear_2);
        }
        else
        {
            if((soft_w_0 > 0.0f))
            {
                sample_0 = mix(sample_material_backdrop_0(input_1.index_0, q_10, smear_2), sample_material_rim_backdrop_0(input_1.index_0, q_10, smear_2), vec4<f32>(soft_w_0));
            }
            else
            {
                sample_0 = sample_material_backdrop_0(input_1.index_0, q_10, smear_2);
            }
        }
    }
    else
    {
        sample_0 = sample_material_backdrop_0(input_1.index_0, q_10, smear_2);
    }
    var tra_0 : f32 = clamp(sample_0.w, 0.0f, 1.0f);
    var _S574 : vec3<f32> = vec3<f32>(0.0f);
    var _S575 : vec3<f32> = vec3<f32>(1.0f);
    var tint_premul_0 : vec3<f32> = clamp(materials_0[_S537].tint_0.xyz, _S574, _S575);
    var ta_0 : f32 = clamp(materials_0[_S537].tint_0.w, 0.0f, 1.0f);
    var is_exact_0 : bool = ((_S544 & (u32(1)))) != u32(0);
    var _S576 : vec4<f32> = materials_0[_S537].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(_S566.z, 0.0f, 1.0f)) * clamp(materials_0[_S537].base_colour_0.w, 0.0f, 1.0f);
    var noise_2 : f32 = (ig_dither_noise_0(input_1.position_0.xy) - 0.5f) * dither_1 / 255.0f;
    if(has_studio_2)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = (metal_2 > 0.0f);
    }
    var full_shade_0 : bool;
    if(rim_active_1)
    {
        full_shade_0 = true;
    }
    else
    {
        full_shade_0 = (_S567 > 0.0f);
    }
    if(is_exact_0)
    {
        rim_active_1 = !full_shade_0;
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        rim_active_1 = !has_absorption_1;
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
    var surface_premul_1 : vec4<f32>;
    var srgb_0 : vec3<f32>;
    if(rim_active_1)
    {
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S577 : vec3<f32> = vec3<f32>(tra_0);
            var st_0 : vec3<f32> = clamp(sample_0.xyz / _S577, _S574, _S575);
            var _S578 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S578 + (st_0 - _S578) * vec3<f32>((1.0f + vivid_1)), _S574, _S575) * _S577;
        }
        else
        {
            srgb_0 = _S574;
        }
        var _S579 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S579, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_premul_0 + srgb_0 * vec3<f32>(_S579) + vec3<f32>((noise_2 * tra_1)), _S574, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
    }
    else
    {
        if(has_absorption_1)
        {
            rim_active_1 = dome_ok_1;
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            rim_active_1 = (materials_0[_S537].depth_rim_0.y) != 0.0f;
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            d_17 = eval_dome_height_terms_0(materials_0[_S537].depth_rim_0.y, dome_dm_1, _S542);
        }
        else
        {
            d_17 = 0.0f;
        }
        var atten_0 : vec3<f32>;
        if(has_absorption_1)
        {
            atten_0 = eval_absorption_atten_0(_S537, h_rim_1, d_17);
        }
        else
        {
            atten_0 = _S575;
        }
        if(is_exact_0)
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S580 : vec3<f32> = vec3<f32>(tra_0);
                var st_1 : vec3<f32> = clamp(sample_0.xyz / _S580, _S574, _S575);
                var _S581 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S581 + (st_1 - _S581) * vec3<f32>((1.0f + vivid_1)), _S574, _S575) * _S580;
            }
            else
            {
                srgb_0 = _S574;
            }
            var _S582 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_premul_0 + srgb_0 * vec3<f32>(_S582);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S582, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S583 : vec3<f32> = vec3<f32>(tra_2);
                atten_0 = mat_srgb_to_linear_0(srgb_1 / _S583) * atten_0 * _S583;
            }
            else
            {
                atten_0 = _S574;
            }
            srgb_0 = atten_0;
            n_10 = tra_2;
        }
        else
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S584 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = sample_0.xyz / _S584;
                var _S585 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S585 + (st_2 - _S585) * vec3<f32>((1.0f + vivid_1)), _S574) * atten_0 * _S584;
            }
            else
            {
                srgb_0 = _S574;
            }
            var _S586 : f32 = 1.0f - ta_0;
            var _S587 : f32 = clamp(ta_0 + tra_0 * _S586, 0.0f, 1.0f);
            srgb_0 = tint_premul_0 + srgb_0 * vec3<f32>(_S586);
            n_10 = _S587;
        }
        var base_lin_1 : vec3<f32> = _S576.xyz;
        var diff_env_1 : vec3<f32>;
        if(has_studio_2)
        {
            diff_env_1 = studio_diffuse_env_0(_S565);
        }
        else
        {
            diff_env_1 = _S575;
        }
        if((f_a_1 > 0.0f))
        {
            atten_0 = base_lin_1 * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            atten_0 = _S574;
        }
        var _S588 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = atten_0 + vec3<f32>(_S588) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S588 * n_10, 0.0f, 1.0f);
        if(full_shade_0)
        {
            if(has_studio_2)
            {
                rim_active_1 = dome_ok_1;
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                rim_active_1 = (materials_0[_S537].depth_rim_0.y) != 0.0f;
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                smear_1 = eval_dome_normal_terms_0(materials_0[_S537].depth_rim_0.y, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S542, _S539);
            }
            else
            {
                smear_1 = _S564;
            }
            var grad_normal_1 : vec2<f32>;
            if(has_studio_2)
            {
                grad_normal_1 = grad_rim_1 + smear_1;
            }
            else
            {
                grad_normal_1 = _S564;
            }
            surface_premul_1 = shade_material_surface_0(_S537, input_1.index_0, input_1, _S538, centre_15, grad_normal_1, base_lin_1, body_lin_1, body_a_1, noise_2) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S589 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S589) * _S589;
            }
            else
            {
                enc_1 = _S574;
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_2 * body_a_1)), _S574, vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S590 : vec4<f32> = eval_rim_light_0(_S537, input_1.index_0, input_1, _S538, centre_15, d_18);
    var _S591 : f32 = _S590.w;
    (*out_premul_0) = _S590 + vec4<f32>((1.0f - _S591)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S591 - cover_7 * _S591;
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
fn material_glass_main( _S592 : pixelInput_7, @builtin(position) position_8 : vec4<f32>) -> pixelOutput_7
{
    var _S593 : Out_0 = Out_0( position_8, _S592.index_9, _S592.turned_8 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S593, &(premul_0), &(cover_8));
    var _S594 : pixelOutput_7 = pixelOutput_7( premul_0 );
    return _S594;
}
