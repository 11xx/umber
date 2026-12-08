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

fn rounded_box_grad_0( local_1 : vec2<f32>,  half_size_1 : vec2<f32>,  radii_2 : vec4<f32>,  out_d_0 : ptr<function, f32>,  out_g_0 : ptr<function, vec2<f32>>)
{
    var _S105 : f32 = max(min(half_size_1.x, half_size_1.y), 0.0f);
    var _S106 : bool = ((local_1.x) < 0.0f);
    var r_1 : f32;
    if(_S106)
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
    var r_2 : f32 = clamp(r_1, 0.0f, _S105);
    if(_S106)
    {
        r_1 = -1.0f;
    }
    else
    {
        r_1 = 1.0f;
    }
    var _S107 : f32;
    if(((local_1.y) < 0.0f))
    {
        _S107 = -1.0f;
    }
    else
    {
        _S107 = 1.0f;
    }
    var s_4 : vec2<f32> = vec2<f32>(r_1, _S107);
    var q_3 : vec2<f32> = abs(local_1) - half_size_1 + vec2<f32>(r_2);
    var _S108 : f32 = q_3.x;
    var _S109 : bool;
    if((_S108 > 0.0f))
    {
        _S109 = ((q_3.y) > 0.0f);
    }
    else
    {
        _S109 = false;
    }
    if(_S109)
    {
        var _S110 : f32 = max(_S108, q_3.y);
        if((_S110 > 9.9999998430674944e+17f))
        {
            var unit_scale_0 : vec2<f32> = q_3 / vec2<f32>(_S110);
            var len_0 : f32 = length(unit_scale_0);
            (*out_d_0) = _S110 * len_0 - r_2;
            (*out_g_0) = s_4 * (unit_scale_0 / vec2<f32>(len_0));
        }
        else
        {
            var len_1 : f32 = length(q_3);
            (*out_d_0) = len_1 - r_2;
            var _S111 : vec2<f32>;
            if((len_1 > 1.00000001168609742e-07f))
            {
                _S111 = s_4 * (q_3 / vec2<f32>(len_1));
            }
            else
            {
                _S111 = s_4 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_0) = _S111;
        }
    }
    else
    {
        var _S112 : f32 = q_3.y;
        if((_S108 > _S112))
        {
            (*out_d_0) = _S108 - r_2;
            (*out_g_0) = vec2<f32>(r_1, 0.0f);
        }
        else
        {
            if((_S112 > _S108))
            {
                (*out_d_0) = _S112 - r_2;
                (*out_g_0) = vec2<f32>(0.0f, _S107);
            }
            else
            {
                (*out_d_0) = _S108 - r_2;
                (*out_g_0) = s_4 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn dd_fold_safe_0( y_1 : f32,  fold_info_0 : vec4<f32>) -> bool
{
    var _S113 : f32 = fold_info_0.z;
    var _S114 : bool;
    if(((max(max(abs(y_1), abs(fold_info_0.x)), max(fold_info_0.y, _S113))) < 9.99999961690316245e+35f))
    {
        _S114 = (_S113 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S114 = false;
    }
    return _S114;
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
    var _S115 : f32 = a_8.x;
    var _S116 : bool;
    if((_S115 > 0.0f))
    {
        _S116 = true;
    }
    else
    {
        if(_S115 == 0.0f)
        {
            _S116 = ((a_8.y) > 0.0f);
        }
        else
        {
            _S116 = false;
        }
    }
    return _S116;
}

fn dd_two_prod_0( a_9 : f32,  b_5 : f32) -> vec2<f32>
{
    var p_2 : f32 = a_9 * b_5;
    return vec2<f32>(p_2, fma(a_9, b_5, - p_2));
}

fn dd_mul_0( a_10 : vec2<f32>,  b_6 : vec2<f32>) -> vec2<f32>
{
    var _S117 : f32 = a_10.x;
    var _S118 : f32 = b_6.x;
    var p_3 : vec2<f32> = dd_two_prod_0(_S117, _S118);
    return dd_quick_two_sum_0(p_3.x, p_3.y + fma(_S117, b_6.y, a_10.y * _S118));
}

fn dd_div_0( a_11 : vec2<f32>,  b_7 : vec2<f32>) -> vec2<f32>
{
    var _S119 : f32 = b_7.x;
    var q1_0 : f32 = a_11.x / _S119;
    var r_3 : vec2<f32> = dd_sub_0(a_11, dd_mul_0(dd_from_0(q1_0), b_7));
    var q2_0 : f32 = r_3.x / _S119;
    return dd_add_0(dd_quick_two_sum_0(q1_0, q2_0), dd_from_0(dd_sub_0(r_3, dd_mul_0(dd_from_0(q2_0), b_7)).x / _S119));
}

fn dd_fold_eval_0( y_2 : f32,  fold_info_1 : vec4<f32>,  out_w_0 : ptr<function, vec2<f32>>,  out_w1_0 : ptr<function, vec2<f32>>,  out_omt2_0 : ptr<function, vec2<f32>>,  out_abs_t_0 : ptr<function, f32>,  out_sgn_0 : ptr<function, f32>) -> bool
{
    var _S120 : vec2<f32> = vec2<f32>(0.0f);
    (*out_w_0) = _S120;
    (*out_w1_0) = _S120;
    (*out_omt2_0) = _S120;
    (*out_abs_t_0) = 0.0f;
    (*out_sgn_0) = 1.0f;
    var df_0 : vec2<f32> = dd_sub_0(dd_from_0(y_2), dd_from_0(fold_info_1.x));
    var _S121 : f32 = df_0.x;
    var neg_0 : bool;
    if((_S121 < 0.0f))
    {
        neg_0 = true;
    }
    else
    {
        if(_S121 == 0.0f)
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
        adf_0 = vec2<f32>(- _S121, - df_0.y);
    }
    else
    {
        adf_0 = df_0;
    }
    var _S122 : f32 = fold_info_1.z;
    var _S123 : vec2<f32> = dd_from_0(_S122);
    var rem_0 : vec2<f32> = dd_sub_0(_S123, adf_0);
    if(!dd_gt_zero_0(rem_0))
    {
        return false;
    }
    var om_t_0 : vec2<f32> = dd_div_0(rem_0, _S123);
    var _S124 : vec2<f32> = dd_mul_0(om_t_0, dd_sub_0(dd_from_0(2.0f), om_t_0));
    (*out_omt2_0) = _S124;
    var _S125 : vec2<f32> = dd_mul_0(dd_from_0(fold_info_1.y), _S124);
    (*out_w1_0) = _S125;
    (*out_w_0) = dd_mul_0(_S125, (*out_omt2_0));
    (*out_abs_t_0) = clamp(adf_0.x / _S122, 0.0f, 1.0f);
    var _S126 : f32;
    if(neg_0)
    {
        _S126 = -1.0f;
    }
    else
    {
        _S126 = 1.0f;
    }
    (*out_sgn_0) = _S126;
    return true;
}

fn folded_peak_s_dd_0( span_0 : f32,  waist_0 : f32) -> vec2<f32>
{
    const s_max_0 : vec2<f32> = vec2<f32>(0.42264974117279053f, -1.03624167024918279e-08f);
    const g_max_0 : vec2<f32> = vec2<f32>(0.38490018248558044f, -3.02582980893362219e-09f);
    var _S127 : bool;
    if(((max(span_0, waist_0)) < 9.99999961690316245e+35f))
    {
        _S127 = ((min(span_0, waist_0)) >= 1.00000000317107685e-30f);
    }
    else
    {
        _S127 = false;
    }
    var i_0 : i32;
    if(!_S127)
    {
        var target_0 : f32 = 0.25f * span_0 / waist_0;
        if((target_0 > 0.0f))
        {
            _S127 = (target_0 < 0.38490018248558044f);
        }
        else
        {
            _S127 = false;
        }
        if(!_S127)
        {
            return dd_from_0(0.0f);
        }
        var _S128 : f32 = min(1.125f * target_0, 0.42264974117279053f);
        var lo_2 : f32 = 0.5f * target_0;
        var hi_2 : f32 = _S128;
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
        _S127 = true;
    }
    else
    {
        _S127 = !dd_gt_zero_0(dd_sub_0(g_max_0, target_1));
    }
    if(_S127)
    {
        return dd_from_0(0.0f);
    }
    var _S129 : vec2<f32> = vec2<f32>(0.5f);
    var _S130 : vec2<f32> = _S129 * target_1;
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
    var lo_3 : vec2<f32> = _S130;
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
        var mid_1 : vec2<f32> = _S129 * dd_add_0(lo_3, hi_4);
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
    return _S129 * dd_add_0(lo_3, hi_4);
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

fn folded_build_crit_0( p_4 : vec2<f32>,  lo_4 : f32,  hi_5 : f32,  centre_2 : vec2<f32>,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  fold_info_2 : vec4<f32>) -> FoldedCrit_0
{
    var _S131 : f32 = half_size_2.x;
    var _S132 : f32 = half_size_2.y;
    var r_4 : vec4<f32> = clamp(radii_3, vec4<f32>(0.0f), vec4<f32>(min(_S131, _S132)));
    var _S133 : f32 = fold_info_2.z;
    var _S134 : f32 = fold_info_2.y;
    var s_peak_0 : vec2<f32>;
    if(((0.25f * _S133) < (0.38490018248558044f * _S134)))
    {
        s_peak_0 = folded_peak_s_dd_0(_S133, _S134);
    }
    else
    {
        s_peak_0 = dd_from_0(0.0f);
    }
    var _S135 : bool;
    if((_S134 > _S131))
    {
        _S135 = (_S131 >= 0.0f);
    }
    else
    {
        _S135 = false;
    }
    var s_width_0 : f32;
    if(_S135)
    {
        var u_0 : f32 = sqrt(_S131 / _S134);
        s_width_0 = u_0 / (1.0f + sqrt(max(1.0f - u_0, 0.0f)));
    }
    else
    {
        s_width_0 = 0.0f;
    }
    var rem_x_0 : f32 = _S131 - abs(p_4.x - centre_2.x);
    if((rem_x_0 > 0.0f))
    {
        _S135 = (rem_x_0 < _S134);
    }
    else
    {
        _S135 = false;
    }
    var s_dx0_0 : f32;
    if(_S135)
    {
        var u_1 : f32 = sqrt(rem_x_0 / _S134);
        s_dx0_0 = u_1 / (1.0f + sqrt(max(1.0f - u_1, 0.0f)));
    }
    else
    {
        s_dx0_0 = 0.0f;
    }
    var _S136 : f32 = fold_info_2.x;
    var edge_lo_f_0 : f32 = _S136 - _S133;
    var edge_hi_f_0 : f32 = _S136 + _S133;
    var _S137 : f32 = _S133 * s_peak_0.x;
    var _S138 : f32 = edge_lo_f_0 + _S137;
    var _S139 : f32 = edge_hi_f_0 - _S137;
    var _S140 : f32 = _S133 * s_width_0;
    var _S141 : f32 = edge_lo_f_0 + _S140;
    var _S142 : f32 = edge_hi_f_0 - _S140;
    var _S143 : f32 = _S133 * s_dx0_0;
    var _S144 : f32 = edge_lo_f_0 + _S143;
    var _S145 : f32 = edge_hi_f_0 - _S143;
    if(((max(abs(_S136), _S133)) < 9.99999961690316245e+35f))
    {
        _S135 = (_S133 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S135 = false;
    }
    var edge_lo_f_1 : f32;
    var edge_hi_f_1 : f32;
    var peak_lo_0 : f32;
    var peak_hi_0 : f32;
    var width_lo_0 : f32;
    var width_hi_0 : f32;
    var dx0_lo_0 : f32;
    var dx0_hi_0 : f32;
    if(_S135)
    {
        var _S146 : vec2<f32> = dd_from_0(_S136);
        var _S147 : vec2<f32> = dd_from_0(_S133);
        var edge_lo_0 : vec2<f32> = dd_sub_0(_S146, _S147);
        var edge_hi_0 : vec2<f32> = dd_add_0(_S146, _S147);
        var d_peak_0 : vec2<f32> = dd_mul_0(_S147, s_peak_0);
        var d_width_0 : vec2<f32> = dd_mul_0(_S147, dd_from_0(s_width_0));
        var d_dx0_0 : vec2<f32> = dd_mul_0(_S147, dd_from_0(s_dx0_0));
        var _S148 : f32 = edge_hi_0.x;
        var _S149 : f32 = dd_add_0(edge_lo_0, d_peak_0).x;
        var _S150 : f32 = dd_sub_0(edge_hi_0, d_peak_0).x;
        var _S151 : f32 = dd_add_0(edge_lo_0, d_width_0).x;
        var _S152 : f32 = dd_sub_0(edge_hi_0, d_width_0).x;
        var _S153 : f32 = dd_add_0(edge_lo_0, d_dx0_0).x;
        var _S154 : f32 = dd_sub_0(edge_hi_0, d_dx0_0).x;
        edge_lo_f_1 = edge_lo_0.x;
        edge_hi_f_1 = _S148;
        peak_lo_0 = _S149;
        peak_hi_0 = _S150;
        width_lo_0 = _S151;
        width_hi_0 = _S152;
        dx0_lo_0 = _S153;
        dx0_hi_0 = _S154;
    }
    else
    {
        edge_lo_f_1 = edge_lo_f_0;
        edge_hi_f_1 = edge_hi_f_0;
        peak_lo_0 = _S138;
        peak_hi_0 = _S139;
        width_lo_0 = _S141;
        width_hi_0 = _S142;
        dx0_lo_0 = _S144;
        dx0_hi_0 = _S145;
    }
    var sh_y_0 : f32;
    if((_S132 > _S131))
    {
        sh_y_0 = _S132 - _S131;
    }
    else
    {
        sh_y_0 = 0.0f;
    }
    var cr_0 : FoldedCrit_0;
    cr_0.c0_2 = p_4.y;
    var _S155 : f32 = centre_2.y;
    cr_0.c1_2 = _S155;
    cr_0.c2_0 = _S155 - sh_y_0;
    cr_0.c3_0 = _S155 + sh_y_0;
    cr_0.c4_0 = _S136;
    cr_0.c5_0 = edge_lo_f_1;
    cr_0.c6_0 = edge_hi_f_1;
    var _S156 : f32 = _S133 * 0.57735025882720947f;
    cr_0.c7_0 = _S136 - _S156;
    cr_0.c8_0 = _S136 + _S156;
    cr_0.c9_0 = peak_lo_0;
    cr_0.c10_0 = peak_hi_0;
    cr_0.c11_0 = width_lo_0;
    cr_0.c12_0 = width_hi_0;
    cr_0.c13_0 = dx0_lo_0;
    cr_0.c14_0 = dx0_hi_0;
    cr_0.c15_0 = _S155 - (_S132 - r_4.x);
    cr_0.c16_0 = _S155 - (_S132 - r_4.y);
    cr_0.c17_0 = _S155 + (_S132 - r_4.z);
    cr_0.c18_0 = _S155 + (_S132 - r_4.w);
    cr_0.c19_0 = lo_4;
    cr_0.c20_0 = hi_5;
    return cr_0;
}

fn folded_crit_at_0( cr_1 : FoldedCrit_0,  idx_0 : i32) -> f32
{
    var _S157 : f32;
    if((idx_0 < i32(10)))
    {
        if((idx_0 < i32(5)))
        {
            if(idx_0 == i32(0))
            {
                _S157 = cr_1.c0_2;
            }
            else
            {
                if(idx_0 == i32(1))
                {
                    _S157 = cr_1.c1_2;
                }
                else
                {
                    if(idx_0 == i32(2))
                    {
                        _S157 = cr_1.c2_0;
                    }
                    else
                    {
                        if(idx_0 == i32(3))
                        {
                            _S157 = cr_1.c3_0;
                        }
                        else
                        {
                            _S157 = cr_1.c4_0;
                        }
                    }
                }
            }
            return _S157;
        }
        if(idx_0 == i32(5))
        {
            _S157 = cr_1.c5_0;
        }
        else
        {
            if(idx_0 == i32(6))
            {
                _S157 = cr_1.c6_0;
            }
            else
            {
                if(idx_0 == i32(7))
                {
                    _S157 = cr_1.c7_0;
                }
                else
                {
                    if(idx_0 == i32(8))
                    {
                        _S157 = cr_1.c8_0;
                    }
                    else
                    {
                        _S157 = cr_1.c9_0;
                    }
                }
            }
        }
        return _S157;
    }
    if((idx_0 < i32(15)))
    {
        if(idx_0 == i32(10))
        {
            _S157 = cr_1.c10_0;
        }
        else
        {
            if(idx_0 == i32(11))
            {
                _S157 = cr_1.c11_0;
            }
            else
            {
                if(idx_0 == i32(12))
                {
                    _S157 = cr_1.c12_0;
                }
                else
                {
                    if(idx_0 == i32(13))
                    {
                        _S157 = cr_1.c13_0;
                    }
                    else
                    {
                        _S157 = cr_1.c14_0;
                    }
                }
            }
        }
        return _S157;
    }
    if((idx_0 < i32(18)))
    {
        if(idx_0 == i32(15))
        {
            _S157 = cr_1.c15_0;
        }
        else
        {
            if(idx_0 == i32(16))
            {
                _S157 = cr_1.c16_0;
            }
            else
            {
                _S157 = cr_1.c17_0;
            }
        }
        return _S157;
    }
    if(idx_0 == i32(18))
    {
        _S157 = cr_1.c18_0;
    }
    else
    {
        if(idx_0 == i32(19))
        {
            _S157 = cr_1.c19_0;
        }
        else
        {
            _S157 = cr_1.c20_0;
        }
    }
    return _S157;
}

fn dd_ge_zero_0( a_12 : vec2<f32>) -> bool
{
    var _S158 : f32 = a_12.x;
    var _S159 : bool;
    if((_S158 > 0.0f))
    {
        _S159 = true;
    }
    else
    {
        if(_S158 == 0.0f)
        {
            _S159 = ((a_12.y) >= 0.0f);
        }
        else
        {
            _S159 = false;
        }
    }
    return _S159;
}

fn folded_side_ext_dd_0( ay_dd_0 : vec2<f32>,  half_x_0 : f32,  half_y_0 : f32,  r_s_0 : f32,  w_dd_0 : vec2<f32>) -> f32
{
    var _S160 : vec2<f32> = dd_from_0(r_s_0);
    var qy_dd_0 : vec2<f32> = dd_sub_0(ay_dd_0, dd_sub_0(dd_from_0(half_y_0), _S160));
    if(!dd_gt_zero_0(qy_dd_0))
    {
        var slack_0 : vec2<f32> = dd_sub_0(dd_from_0(half_x_0), w_dd_0);
        var _S161 : f32;
        if(dd_ge_zero_0(slack_0))
        {
            _S161 = max(slack_0.x, 0.0f);
        }
        else
        {
            _S161 = -1.0f;
        }
        return _S161;
    }
    var rw_dd_0 : vec2<f32> = dd_sub_0(_S160, w_dd_0);
    var slack_1 : vec2<f32> = dd_sub_0(rw_dd_0, qy_dd_0);
    if(!dd_ge_zero_0(slack_1))
    {
        return -1.0f;
    }
    return half_x_0 - r_s_0 + sqrt(max(slack_1.x, 0.0f) * max(dd_add_0(rw_dd_0, qy_dd_0).x, 0.0f));
}

fn folded_row_dist_0( px_0 : f32,  py_0 : f32,  y_3 : f32,  centre_3 : vec2<f32>,  half_size_3 : vec2<f32>,  radii_4 : vec4<f32>,  fold_info_3 : vec4<f32>) -> f32
{
    var _S162 : f32 = half_size_3.x;
    var _S163 : f32 = half_size_3.y;
    var _S164 : f32 = min(_S162, _S163);
    var use_dd_0 : bool;
    if(dd_fold_safe_0(y_3, fold_info_3))
    {
        use_dd_0 = ((max(max(abs(centre_3.y), _S163), _S162)) <= 9.99999986991104e+14f);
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
        var _S165 : bool = dd_fold_eval_0(y_3, fold_info_3, &(w_dd_1), &(dummy_w1_0), &(dummy_omt2_0), &(dummy_abs_t_0), &(dummy_sgn_0));
        var ly_dd_0 : vec2<f32> = dd_sub_0(dd_from_0(y_3), dd_from_0(centre_3.y));
        var _S166 : f32 = ly_dd_0.x;
        var neg_ly_0 : bool;
        if((_S166 < 0.0f))
        {
            neg_ly_0 = true;
        }
        else
        {
            if(_S166 == 0.0f)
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
            ay_dd_1 = vec2<f32>(- _S166, - ly_dd_0.y);
        }
        else
        {
            ay_dd_1 = ly_dd_0;
        }
        if(!dd_ge_zero_0(dd_sub_0(dd_sub_0(dd_from_0(_S163), ay_dd_1), w_dd_1)))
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
        var r_l_0 : f32 = clamp(dx_0, 0.0f, _S164);
        if(neg_ly_0)
        {
            dx_0 = radii_4.y;
        }
        else
        {
            dx_0 = radii_4.z;
        }
        var _S167 : f32 = folded_side_ext_dd_0(ay_dd_1, _S162, _S163, clamp(dx_0, 0.0f, _S164), w_dd_1);
        ext_l_0 = folded_side_ext_dd_0(ay_dd_1, _S162, _S163, r_l_0, w_dd_1);
        ext_r_0 = _S167;
    }
    else
    {
        var df_1 : f32 = y_3 - fold_info_3.x;
        var _S168 : f32 = fold_info_3.z;
        if(((abs(df_1)) < _S168))
        {
            var dt_0 : f32 = df_1 / _S168;
            var omt2_0 : f32 = 1.0f - dt_0 * dt_0;
            dx_0 = fold_info_3.y * omt2_0 * omt2_0;
        }
        else
        {
            dx_0 = 0.0f;
        }
        var ly_0 : f32 = y_3 - centre_3.y;
        var ay_0 : f32 = abs(ly_0);
        if((ay_0 > (_S163 - dx_0)))
        {
            return 1.0e+09f;
        }
        var _S169 : bool = (ly_0 < 0.0f);
        if(_S169)
        {
            ext_l_0 = radii_4.x;
        }
        else
        {
            ext_l_0 = radii_4.w;
        }
        var r_l_1 : f32 = clamp(ext_l_0, 0.0f, _S164);
        if(_S169)
        {
            ext_l_0 = radii_4.y;
        }
        else
        {
            ext_l_0 = radii_4.z;
        }
        var r_r_0 : f32 = clamp(ext_l_0, 0.0f, _S164);
        var _S170 : f32 = _S163 - r_l_1;
        if((ay_0 <= _S170))
        {
            if((_S162 >= dx_0))
            {
                ext_l_0 = _S162 - dx_0;
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        else
        {
            var qy_0 : f32 = ay_0 - _S170;
            var rw_0 : f32 = r_l_1 - dx_0;
            if((rw_0 >= qy_0))
            {
                ext_l_0 = _S162 - r_l_1 + sqrt(max((rw_0 - qy_0) * (rw_0 + qy_0), 0.0f));
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        var _S171 : f32 = _S163 - r_r_0;
        if((ay_0 <= _S171))
        {
            if((_S162 >= dx_0))
            {
                ext_r_0 = _S162 - dx_0;
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
        else
        {
            var qy_1 : f32 = ay_0 - _S171;
            var rw_1 : f32 = r_r_0 - dx_0;
            if((rw_1 >= qy_1))
            {
                ext_r_0 = _S162 - r_r_0 + sqrt(max((rw_1 - qy_1) * (rw_1 + qy_1), 0.0f));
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
        var _S172 : f32 = - ext_l_0;
        if((lx_0 < _S172))
        {
            dx_0 = _S172 - lx_0;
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
    var _S173 : f32 = b_8 - a_13;
    if((_S173 <= 9.99999997475242708e-07f))
    {
        return min(fa_0, fb_0);
    }
    var _S174 : f32 = 0.6180340051651001f * _S173;
    var c_3 : f32 = b_8 - _S174;
    var d_7 : f32 = a_13 + _S174;
    var fc_0 : f32 = folded_row_dist_0(px_1, py_1, c_3, centre_4, half_size_4, radii_5, fold_info_4);
    var fd_0 : f32 = folded_row_dist_0(px_1, py_1, d_7, centre_4, half_size_4, radii_5, fold_info_4);
    var _S175 : f32 = min(min(fa_0, fb_0), min(fc_0, fd_0));
    var fc_1 : f32 = fc_0;
    var fd_1 : f32 = fd_0;
    var _S176 : f32 = fa_0;
    var _S177 : f32 = fb_0;
    var d_8 : f32 = d_7;
    var c_4 : f32 = c_3;
    var _S178 : f32 = a_13;
    var _S179 : f32 = b_8;
    var best_0 : f32 = _S175;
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
            var _S180 : bool;
            if(go_left_0)
            {
                _S180 = (_S176 < _S177);
            }
            else
            {
                _S180 = false;
            }
            go_left_0 = _S180;
        }
        var y_next_0 : f32;
        var fc_2 : f32;
        if(go_left_0)
        {
            var c_5 : f32 = d_8 - 0.6180340051651001f * (d_8 - _S178);
            var _S181 : f32 = d_8;
            y_next_0 = c_5;
            fc_2 = fc_1;
            _S177 = fd_1;
            d_8 = c_4;
            c_4 = c_5;
            _S179 = _S181;
        }
        else
        {
            var d_9 : f32 = c_4 + 0.6180340051651001f * (_S179 - c_4);
            var _S182 : f32 = d_8;
            var _S183 : f32 = c_4;
            y_next_0 = d_9;
            fc_2 = fd_1;
            _S176 = fc_1;
            d_8 = d_9;
            c_4 = _S182;
            _S178 = _S183;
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
        var _S184 : f32 = min(best_0, f_next_0);
        var _S185 : i32 = it_0 + i32(1);
        best_0 = _S184;
        it_0 = _S185;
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
        var _S186 : bool = side_0 == i32(0);
        var ya_0 : f32;
        if(_S186)
        {
            ya_0 = left_y_0;
        }
        else
        {
            ya_0 = best_y_0;
        }
        var yb_0 : f32;
        if(_S186)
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
            if(_S186)
            {
                y_end_0 = left_y_0;
            }
            else
            {
                y_end_0 = right_y_0;
            }
            var _S187 : f32 = p_5.x;
            var _S188 : f32 = p_5.y;
            var f_end_0 : f32 = folded_row_dist_0(_S187, _S188, y_end_0, centre_5, half_size_5, radii_6, fold_info_5);
            var fa_1 : f32;
            if(_S186)
            {
                fa_1 = f_end_0;
            }
            else
            {
                fa_1 = best_d_0;
            }
            var fb_1 : f32;
            if(_S186)
            {
                fb_1 = best_d_0;
            }
            else
            {
                fb_1 = f_end_0;
            }
            best_1 = min(best_1, folded_refine_bracket_0(ya_0, yb_0, fa_1, fb_1, _S187, _S188, centre_5, half_size_5, radii_6, fold_info_5));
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
    var _S189 : bool;
    var _S190 : bool;
    var bd_0 : f32;
    var ly_1 : f32;
    var ry_0 : f32;
    var _S191 : f32 = centre_6.y;
    var _S192 : f32 = half_size_6.y;
    var _S193 : f32 = p_6.y;
    var _S194 : f32 = max(_S191 - _S192, _S193 - 0.5f);
    var _S195 : f32 = min(_S191 + _S192, _S193 + 0.5f);
    if((_S195 < _S194))
    {
        return 1.0e+09f;
    }
    var _S196 : FoldedCrit_0 = folded_build_crit_0(p_6, _S194, _S195, centre_6, half_size_6, radii_7, fold_info_6);
    var best_lo_d_1 : f32 = 1.0e+09f;
    var best_hi_d_1 : f32 = 1.0e+09f;
    var best_lo_y_1 : f32 = _S194;
    var best_hi_y_1 : f32 = _S195;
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
            y_4 = _S194 + (_S195 - _S194) * (f32(k_5) / 16.0f);
        }
        else
        {
            y_4 = folded_crit_at_0(_S196, k_5 - i32(17));
        }
        if((y_4 >= _S194))
        {
            run_s_0 = (y_4 <= _S195);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            var d_10 : f32 = folded_row_dist_0(p_6.x, _S193, y_4, centre_6, half_size_6, radii_7, fold_info_6);
            var _S197 : f32 = fold_info_6.x;
            if((y_4 <= _S197))
            {
                _S189 = (d_10 < best_lo_d_1);
            }
            else
            {
                _S189 = false;
            }
            if(_S189)
            {
                best_lo_d_0 = d_10;
                best_lo_y_0 = y_4;
            }
            else
            {
                best_lo_d_0 = best_lo_d_1;
                best_lo_y_0 = best_lo_y_1;
            }
            if((y_4 >= _S197))
            {
                _S190 = (d_10 < best_hi_d_1);
            }
            else
            {
                _S190 = false;
            }
            if(_S190)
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
        k_5 = k_5 + i32(1);
    }
    var _S198 : f32 = min(best_lo_d_1, best_hi_d_1);
    var _S199 : f32 = fold_info_6.z;
    if((_S199 < 1.00000000362749373e-15f))
    {
        run_s_0 = (_S192 > _S199);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((abs(_S193 - fold_info_6.x)) < _S199);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) >= _S194);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) <= _S195);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        var _S200 : f32 = fold_info_6.x;
        var dx_1 : f32 = folded_row_dist_0(p_6.x, _S200, _S200, centre_6, half_size_6, radii_7, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_1 < 1.0e+08f))
        {
            best_lo_d_0 = min(_S198, length(vec2<f32>(dx_1, _S199 - abs(_S193 - _S200))));
        }
        else
        {
            best_lo_d_0 = _S198;
        }
    }
    else
    {
        best_lo_d_0 = _S198;
    }
    best_lo_y_0 = _S194;
    best_hi_d_0 = _S195;
    best_hi_y_0 = _S194;
    var right_hi_0 : f32 = _S195;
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
            y_4 = _S194 + (_S195 - _S194) * (f32(k_5) / 16.0f);
        }
        else
        {
            y_4 = folded_crit_at_0(_S196, k_5 - i32(17));
        }
        if((y_4 >= _S194))
        {
            run_s_0 = (y_4 <= _S195);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            if((y_4 < best_lo_y_1))
            {
                _S189 = (y_4 > best_lo_y_0);
            }
            else
            {
                _S189 = false;
            }
            if(_S189)
            {
                bd_0 = y_4;
            }
            else
            {
                bd_0 = best_lo_y_0;
            }
            if((y_4 > best_lo_y_1))
            {
                _S190 = (y_4 < best_hi_d_0);
            }
            else
            {
                _S190 = false;
            }
            if(_S190)
            {
                ly_1 = y_4;
            }
            else
            {
                ly_1 = best_hi_d_0;
            }
            var _S201 : bool;
            if((y_4 < best_hi_y_1))
            {
                _S201 = (y_4 > best_hi_y_0);
            }
            else
            {
                _S201 = false;
            }
            if(_S201)
            {
                ry_0 = y_4;
            }
            else
            {
                ry_0 = best_hi_y_0;
            }
            var _S202 : bool;
            if((y_4 > best_hi_y_1))
            {
                _S202 = (y_4 < right_hi_0);
            }
            else
            {
                _S202 = false;
            }
            var _S203 : f32;
            if(_S202)
            {
                _S203 = y_4;
            }
            else
            {
                _S203 = right_hi_0;
            }
            best_lo_y_0 = bd_0;
            best_hi_d_0 = ly_1;
            best_hi_y_0 = ry_0;
            right_hi_0 = _S203;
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
        var _S204 : bool = s_8 == i32(0);
        if(_S204)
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
            if(_S204)
            {
                y_4 = best_lo_y_1;
            }
            else
            {
                y_4 = best_hi_y_1;
            }
            if(_S204)
            {
                bd_0 = best_lo_d_1;
            }
            else
            {
                bd_0 = best_hi_d_1;
            }
            if(_S204)
            {
                ly_1 = best_lo_y_0;
            }
            else
            {
                ly_1 = best_hi_y_0;
            }
            if(_S204)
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
    var _S205 : bool;
    var _S206 : bool;
    var bd_1 : f32;
    var ly_2 : f32;
    var ry_1 : f32;
    var _S207 : f32 = centre_7.y;
    var _S208 : f32 = half_size_7.y;
    var y_min_0 : f32 = _S207 - _S208;
    var y_max_0 : f32 = _S207 + _S208;
    if((y_max_0 < y_min_0))
    {
        return 1.0e+09f;
    }
    var _S209 : FoldedCrit_0 = folded_build_crit_0(p_7, y_min_0, y_max_0, centre_7, half_size_7, radii_8, fold_info_7);
    var bound_0 : f32 = 1.0e+09f;
    var k_6 : i32 = i32(0);
    loop
    {
        if((k_6 < i32(21)))
        {
        }
        else
        {
            break;
        }
        var y_6 : f32 = folded_crit_at_0(_S209, k_6);
        if((y_6 >= y_min_0))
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
        k_6 = k_6 + i32(1);
    }
    var _S210 : bool = (bound_0 < 1.0e+08f);
    var lo_5 : f32;
    if(_S210)
    {
        lo_5 = max(y_min_0, p_7.y - bound_0);
    }
    else
    {
        lo_5 = y_min_0;
    }
    var hi_6 : f32;
    if(_S210)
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
    k_6 = i32(0);
    loop
    {
        if((k_6 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_6 <= i32(24)))
        {
            y_5 = lo_5 + (hi_6 - lo_5) * (f32(k_6) / 24.0f);
        }
        else
        {
            y_5 = folded_crit_at_0(_S209, k_6 - i32(25));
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
            var _S211 : f32 = fold_info_7.x;
            if((y_5 <= _S211))
            {
                _S205 = (d_11 < best_lo_d_3);
            }
            else
            {
                _S205 = false;
            }
            if(_S205)
            {
                best_lo_d_2 = d_11;
                best_lo_y_2 = y_5;
            }
            else
            {
                best_lo_d_2 = best_lo_d_3;
                best_lo_y_2 = best_lo_y_3;
            }
            if((y_5 >= _S211))
            {
                _S206 = (d_11 < best_hi_d_3);
            }
            else
            {
                _S206 = false;
            }
            if(_S206)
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
        k_6 = k_6 + i32(1);
    }
    var _S212 : f32 = min(bound_0, min(best_lo_d_3, best_hi_d_3));
    var _S213 : f32 = fold_info_7.z;
    if((_S213 < 1.00000000362749373e-15f))
    {
        run_s_1 = (_S208 > _S213);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((abs(p_7.y - fold_info_7.x)) < _S213);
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
        var _S214 : f32 = fold_info_7.x;
        var dx_2 : f32 = folded_row_dist_0(p_7.x, _S214, _S214, centre_7, half_size_7, radii_8, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_2 < 1.0e+08f))
        {
            best_lo_d_2 = min(_S212, length(vec2<f32>(dx_2, _S213 - abs(p_7.y - _S214))));
        }
        else
        {
            best_lo_d_2 = _S212;
        }
    }
    else
    {
        best_lo_d_2 = _S212;
    }
    best_lo_y_2 = lo_5;
    best_hi_d_2 = hi_6;
    best_hi_y_2 = lo_5;
    var right_hi_1 : f32 = hi_6;
    k_6 = i32(0);
    loop
    {
        if((k_6 < i32(46)))
        {
        }
        else
        {
            break;
        }
        if((k_6 <= i32(24)))
        {
            y_5 = lo_5 + (hi_6 - lo_5) * (f32(k_6) / 24.0f);
        }
        else
        {
            y_5 = folded_crit_at_0(_S209, k_6 - i32(25));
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
                _S205 = (y_5 > best_lo_y_2);
            }
            else
            {
                _S205 = false;
            }
            if(_S205)
            {
                bound_0 = y_5;
            }
            else
            {
                bound_0 = best_lo_y_2;
            }
            if((y_5 > best_lo_y_3))
            {
                _S206 = (y_5 < best_hi_d_2);
            }
            else
            {
                _S206 = false;
            }
            if(_S206)
            {
                bd_1 = y_5;
            }
            else
            {
                bd_1 = best_hi_d_2;
            }
            var _S215 : bool;
            if((y_5 < best_hi_y_3))
            {
                _S215 = (y_5 > best_hi_y_2);
            }
            else
            {
                _S215 = false;
            }
            if(_S215)
            {
                ly_2 = y_5;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            var _S216 : bool;
            if((y_5 > best_hi_y_3))
            {
                _S216 = (y_5 < right_hi_1);
            }
            else
            {
                _S216 = false;
            }
            if(_S216)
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
        k_6 = k_6 + i32(1);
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
        var _S217 : bool = s_9 == i32(0);
        if(_S217)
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
            if(_S217)
            {
                y_5 = best_lo_y_3;
            }
            else
            {
                y_5 = best_hi_y_3;
            }
            if(_S217)
            {
                bd_1 = best_lo_d_3;
            }
            else
            {
                bd_1 = best_hi_d_3;
            }
            if(_S217)
            {
                ly_2 = best_lo_y_2;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            if(_S217)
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
    var _S218 : bool = (d_box_0 > 0.0f);
    var _S219 : f32 = fold_info_8.y;
    var has_fold_0 : bool;
    if((_S219 > 0.0f))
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
        var _S220 : f32 = p_8.y;
        if(dd_fold_safe_0(_S220, fold_info_8))
        {
            var w_0 : vec2<f32>;
            var w1_0 : vec2<f32>;
            var omt2_1 : vec2<f32>;
            var abs_t_0 : f32;
            var sgn_0 : f32;
            var _S221 : bool = dd_fold_eval_0(_S220, fold_info_8, &(w_0), &(w1_0), &(omt2_1), &(abs_t_0), &(sgn_0));
            if(_S221)
            {
                if(((abs(d_box_0)) < 9.99999961690316245e+35f))
                {
                    var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), w_0);
                    var _S222 : f32 = d_fold_dd_0.x;
                    d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                    d_fold_1 = _S222;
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
                    var _S223 : bool = !(q_4 < 9.9999998430674944e+17f);
                    if(_S223)
                    {
                        huge_sign_0 = - sgn_0;
                    }
                    else
                    {
                        g_3[i32(1)] = g_3[i32(1)] + - sgn_0 * q_4;
                        huge_sign_0 = 0.0f;
                    }
                    huge_gy_0 = _S223;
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
                d_fold_pos_0 = _S218;
                d_fold_1 = d_fold_0;
            }
        }
        else
        {
            var df_2 : f32 = _S220 - fold_info_8.x;
            var _S224 : f32 = fold_info_8.z;
            if(((abs(df_2)) < _S224))
            {
                var t_8 : f32 = df_2 / _S224;
                var omt2_2 : f32 = 1.0f - t_8 * t_8;
                var w1_1 : f32 = _S219 * omt2_2;
                var d_fold_3 : f32 = d_fold_0 + w1_1 * omt2_2;
                var _S225 : bool = (d_fold_3 > 0.0f);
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
                    var q_5 : f32 = w1_1 / _S224 * (4.0f * abs(t_8));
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
                d_fold_pos_0 = _S225;
                d_fold_1 = d_fold_3;
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S218;
                d_fold_1 = d_fold_0;
            }
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S218;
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
        var _S226 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S226;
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
                var _S227 : f32 = p_8.y;
                var _S228 : f32 = fold_info_8.x;
                var adf_1 : f32 = abs(_S227 - _S228);
                var _S229 : f32 = fold_info_8.z;
                var l_w_0 : f32 = 1.5396007299423218f * (_S219 / _S229);
                if(((abs(_S227)) < 6.5536e+04f))
                {
                    has_fold_0 = ((abs(_S228)) < 6.5536e+04f);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    has_fold_0 = (adf_1 > _S229);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    has_fold_0 = ((adf_1 - _S229) >= 0.50499999523162842f);
                }
                else
                {
                    has_fold_0 = false;
                }
                if(has_fold_0)
                {
                    (*out_d_1) = d_box_0;
                }
                else
                {
                    if((d_fold_1 >= (0.50050002336502075f * (1.0f + l_w_0))))
                    {
                        (*out_d_1) = 1.0f;
                    }
                    else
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
                }
            }
            else
            {
                if((d_box_0 >= 1.0e+08f))
                {
                    (*out_d_1) = max(d_norm_0, d_box_0);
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
    }
    else
    {
        (*out_d_1) = d_norm_0;
    }
    return;
}

fn safe_hypot_0( v_1 : vec2<f32>) -> f32
{
    var _S230 : f32 = max(abs(v_1.x), abs(v_1.y));
    var _S231 : f32;
    if((_S230 > 0.0f))
    {
        _S231 = _S230 * length(v_1 / vec2<f32>(_S230));
    }
    else
    {
        _S231 = 0.0f;
    }
    return _S231;
}

fn rounded_box_safe_0( local_3 : vec2<f32>,  half_size_9 : vec2<f32>,  radii_10 : vec4<f32>) -> f32
{
    var r_5 : f32;
    if(((local_3.x) < 0.0f))
    {
        if(((local_3.y) < 0.0f))
        {
            r_5 = radii_10.x;
        }
        else
        {
            r_5 = radii_10.w;
        }
    }
    else
    {
        if(((local_3.y) < 0.0f))
        {
            r_5 = radii_10.y;
        }
        else
        {
            r_5 = radii_10.z;
        }
    }
    var q_6 : vec2<f32> = abs(local_3) - half_size_9 + vec2<f32>(r_5);
    return safe_hypot_0(max(q_6, vec2<f32>(0.0f))) + min(max(q_6.x, q_6.y), 0.0f) - r_5;
}

fn ig_dither_noise_0( p_9 : vec2<f32>) -> f32
{
    return fract(52.982917785644531f * fract(dot(floor(p_9), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f))));
}

fn smooth_box_grad_0( local_4 : vec2<f32>,  half_size_10 : vec2<f32>,  r_true_0 : vec4<f32>,  r_opt_0 : vec4<f32>,  band_eff_0 : f32,  mitred_0 : bool,  out_d_2 : ptr<function, f32>,  out_g_1 : ptr<function, vec2<f32>>,  out_smooth_0 : ptr<function, bool>,  out_q_0 : ptr<function, vec2<f32>>,  out_u_0 : ptr<function, f32>,  out_p_0 : ptr<function, f32>)
{
    var _S232 : bool = ((local_4.x) < 0.0f);
    var r_q_true_0 : f32;
    if(_S232)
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
    if(_S232)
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
    if(_S232)
    {
        r_q_opt_0 = -1.0f;
    }
    else
    {
        r_q_opt_0 = 1.0f;
    }
    var _S233 : f32;
    if(((local_4.y) < 0.0f))
    {
        _S233 = -1.0f;
    }
    else
    {
        _S233 = 1.0f;
    }
    var s_10 : vec2<f32> = vec2<f32>(r_q_opt_0, _S233);
    var q_7 : vec2<f32> = abs(local_4) - half_size_10 + vec2<f32>(r_use_0);
    (*out_smooth_0) = false;
    (*out_q_0) = q_7;
    (*out_u_0) = 1.0f;
    (*out_p_0) = 2.0f;
    var _S234 : f32 = q_7.x;
    var _S235 : bool;
    if((_S234 > 0.0f))
    {
        _S235 = ((q_7.y) > 0.0f);
    }
    else
    {
        _S235 = false;
    }
    if(_S235)
    {
        if(!mitred_0)
        {
            _S235 = (r_q_true_0 < band_eff_0);
        }
        else
        {
            _S235 = false;
        }
        if(_S235)
        {
            var u_2 : f32 = clamp(r_q_true_0 / band_eff_0, 0.0f, 1.0f);
            var p_10 : f32 = 4.0f - 2.0f * u_2;
            var _S236 : f32 = q_7.y;
            var _S237 : f32 = max(_S234, _S236);
            var rx_0 : f32 = _S234 / _S237;
            var ry_2 : f32 = _S236 / _S237;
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
            (*out_d_2) = _S237 * norm_s_0 - r_use_0;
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
            var _S238 : f32 = r_q_opt_0 * r_q_true_0;
            if((uy_0 > 0.0f))
            {
                r_q_true_0 = pow(uy_0, p_10 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            (*out_g_1) = vec2<f32>(_S238, _S233 * r_q_true_0);
            (*out_smooth_0) = true;
            (*out_u_0) = u_2;
            (*out_p_0) = p_10;
        }
        else
        {
            var len_2 : f32 = length(q_7);
            (*out_d_2) = len_2 - r_use_0;
            var _S239 : vec2<f32>;
            if((len_2 > 1.00000001168609742e-07f))
            {
                _S239 = s_10 * (q_7 / vec2<f32>(len_2));
            }
            else
            {
                _S239 = s_10 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_1) = _S239;
        }
    }
    else
    {
        var _S240 : f32 = q_7.y;
        if((_S234 > _S240))
        {
            (*out_d_2) = _S234 - r_use_0;
            (*out_g_1) = vec2<f32>(r_q_opt_0, 0.0f);
        }
        else
        {
            if((_S240 > _S234))
            {
                (*out_d_2) = _S240 - r_use_0;
                (*out_g_1) = vec2<f32>(0.0f, _S233);
            }
            else
            {
                (*out_d_2) = _S234 - r_use_0;
                (*out_g_1) = s_10 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn apply_fold_rim_0( d_box_1 : f32,  g_box_0 : vec2<f32>,  py_2 : f32,  fold_info_9 : vec4<f32>,  out_d_3 : ptr<function, f32>,  out_unit_1 : ptr<function, vec2<f32>>,  out_has_grad_1 : ptr<function, f32>)
{
    var g_4 : vec2<f32> = g_box_0;
    var _S241 : bool = (d_box_1 > 0.0f);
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
        var _S242 : bool = dd_fold_eval_0(py_2, fold_info_9, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
        if(_S242)
        {
            if(((abs(d_box_1)) < 9.99999961690316245e+35f))
            {
                var d_fold_dd_1 : vec2<f32> = dd_add_0(dd_from_0(d_box_1), w_1);
                var _S243 : f32 = d_fold_dd_1.x;
                d_fold_pos_1 = dd_gt_zero_0(d_fold_dd_1);
                d_fold_4 = _S243;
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
                var q_8 : f32 = w1_2.x / fold_info_9.z * (4.0f * abs_t_1);
                var _S244 : bool = !(q_8 < 9.9999998430674944e+17f);
                if(_S244)
                {
                    huge_sign_1 = - sgn_1;
                }
                else
                {
                    g_4[i32(1)] = g_4[i32(1)] + - sgn_1 * q_8;
                    huge_sign_1 = 0.0f;
                }
                huge_gy_1 = _S244;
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
            d_fold_pos_1 = _S241;
            d_fold_4 = d_box_1;
        }
    }
    else
    {
        var df_3 : f32 = py_2 - fold_info_9.x;
        var _S245 : f32 = fold_info_9.z;
        if(((abs(df_3)) < _S245))
        {
            var t_9 : f32 = df_3 / _S245;
            var omt2_4 : f32 = 1.0f - t_9 * t_9;
            var w1_3 : f32 = fold_info_9.y * omt2_4;
            var d_fold_6 : f32 = d_box_1 + w1_3 * omt2_4;
            var _S246 : bool = (d_fold_6 > 0.0f);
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
                var q_9 : f32 = w1_3 / _S245 * (4.0f * abs(t_9));
                if(!(q_9 < 9.9999998430674944e+17f))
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
                    g_4[i32(1)] = g_4[i32(1)] + huge_sign_1 * q_9;
                    huge_gy_1 = false;
                    huge_sign_1 = 0.0f;
                }
            }
            else
            {
                huge_gy_1 = false;
                huge_sign_1 = 0.0f;
            }
            d_fold_pos_1 = _S246;
            d_fold_4 = d_fold_6;
        }
        else
        {
            huge_gy_1 = false;
            huge_sign_1 = 0.0f;
            d_fold_pos_1 = _S241;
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
        var _S247 : f32 = d_fold_4 / max(n_3, 1.0f);
        if((n_3 > 1.00000001168609742e-07f))
        {
            (*out_unit_1) = g_4 / vec2<f32>(n_3);
            (*out_has_grad_1) = 1.0f;
        }
        d_norm_1 = _S247;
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

fn rim_h_prof_0( k_7 : f32,  c_6 : f32,  b_9 : f32) -> f32
{
    var k3_0 : f32 = k_7 * k_7 * k_7;
    return b_9 * ((1.0f - c_6) * (1.0f - k3_0) / 3.0f + c_6 * (1.0f - k3_0 * k_7) / 4.0f);
}

fn side_edge_pos_0( coord_0 : f32,  lo_6 : f32,  hi_7 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_7 - lo_6);
    var _S248 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S248 = true;
    }
    else
    {
        _S248 = (coord_0 <= lo_6);
    }
    if(_S248)
    {
        _S248 = true;
    }
    else
    {
        _S248 = (coord_0 >= hi_7);
    }
    if(_S248)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_6 + hi_7)) / half_span_0, 0.0f, 1.0f);
}

fn continuous_edge_taper_0( local_5 : vec2<f32>,  half_size_11 : vec2<f32>,  r_6 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S249 : f32 = local_5.x;
    var _S250 : f32 = half_size_11.x;
    var _S251 : f32 = - _S250;
    var _S252 : f32 = r_6.x;
    var _S253 : f32 = r_6.y;
    var _S254 : f32 = r_6.w;
    var _S255 : f32 = r_6.z;
    var _S256 : f32 = local_5.y;
    var _S257 : f32 = half_size_11.y;
    var _S258 : f32 = - _S257;
    var _S259 : f32 = n_unit_0.y;
    var _S260 : f32 = max(- _S259, 0.0f);
    var _S261 : f32 = max(_S259, 0.0f);
    var _S262 : f32 = n_unit_0.x;
    var _S263 : f32 = max(- _S262, 0.0f);
    var _S264 : f32 = max(_S262, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S260 * _S260 * smoothstep01_0(side_edge_pos_0(_S249, _S251 + _S252, _S250 - _S253)) + _S261 * _S261 * smoothstep01_0(side_edge_pos_0(_S249, _S251 + _S254, _S250 - _S255)) + _S263 * _S263 * smoothstep01_0(side_edge_pos_0(_S256, _S258 + _S252, _S257 - _S254)) + _S264 * _S264 * smoothstep01_0(side_edge_pos_0(_S256, _S258 + _S253, _S257 - _S255)), 0.0f, 1.0f);
}

fn eval_dome_terms_0( local_6 : vec2<f32>,  py_3 : f32,  half_size_12 : vec2<f32>,  rho0_0 : f32,  fold_info_10 : vec4<f32>,  out_n_0 : ptr<function, vec2<f32>>,  out_dm_0 : ptr<function, f32>,  out_has_fold_t_0 : ptr<function, bool>,  out_fold_num_0 : ptr<function, f32>) -> bool
{
    (*out_n_0) = vec2<f32>(0.0f);
    (*out_dm_0) = 0.0f;
    (*out_has_fold_t_0) = false;
    (*out_fold_num_0) = 0.0f;
    if(!(rho0_0 > 0.0f))
    {
        return false;
    }
    var d_12 : vec2<f32> = local_6;
    var _S265 : f32 = half_size_12.x;
    var _S266 : f32 = half_size_12.y;
    if((_S265 >= _S266))
    {
        var half_spine_0 : f32 = _S265 - _S266;
        d_12[i32(0)] = d_12[i32(0)] - clamp(d_12.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S266 - _S265;
        d_12[i32(1)] = d_12[i32(1)] - clamp(d_12.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_12 / vec2<f32>(rho0_0);
    var u_3 : f32 = dot(n_4, n_4);
    var _S267 : f32 = fold_info_10.y;
    var _S268 : bool;
    if((_S267 > 0.0f))
    {
        _S268 = ((fold_info_10.z) > 0.0f);
    }
    else
    {
        _S268 = false;
    }
    var u_4 : f32;
    if(_S268)
    {
        var wr_0 : f32 = clamp(_S267 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_3, fold_info_10))
        {
            var w_2 : vec2<f32>;
            var w1_4 : vec2<f32>;
            var omt2_5 : vec2<f32>;
            var abs_t_2 : f32;
            var sgn_2 : f32;
            var _S269 : bool = dd_fold_eval_0(py_3, fold_info_10, &(w_2), &(w1_4), &(omt2_5), &(abs_t_2), &(sgn_2));
            if(_S269)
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
            var _S270 : f32 = fold_info_10.z;
            if(((abs(df_4)) < _S270))
            {
                var t_11 : f32 = df_4 / _S270;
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
    var _S271 : f32 = max(1.0f - u_4, 0.0f);
    if((_S271 <= 0.0f))
    {
        return false;
    }
    (*out_n_0) = n_4;
    (*out_dm_0) = _S271;
    return true;
}

fn eval_dome_normal_terms_0( bulge_0 : f32,  n_5 : vec2<f32>,  dm_0 : f32,  has_fold_t_0 : bool,  fold_num_0 : f32,  rho0_1 : f32,  fold_info_11 : vec4<f32>) -> vec2<f32>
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
            var _S272 : f32 = max(abs(gx_0), abs(gy_0));
            if((_S272 >= 1.0000000272564224e+16f))
            {
                return vec2<f32>(gx_0, gy_0) * vec2<f32>((1.0000000272564224e+16f / _S272));
            }
            return vec2<f32>(gx_0, gy_0);
        }
        v_2[i32(1)] = v_2[i32(1)] + rho0_1 / span_1 * fold_num_0;
    }
    var _S273 : f32 = max(abs(v_2.x), abs(v_2.y));
    if(!(_S273 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    if((_S273 >= 1.0f))
    {
        safe_rs_0 = (abd_0 >= (5.000000136282112e+15f / _S273));
    }
    else
    {
        if((abd_0 >= 5.000000136282112e+15f))
        {
            safe_rs_0 = ((abd_0 * _S273) >= 5.000000136282112e+15f);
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
        return v_2 / vec2<f32>(_S273) * vec2<f32>((sgn_3 * 1.0000000272564224e+16f));
    }
    var _S274 : vec2<f32>;
    if((abd_0 >= 1.00000001504746622e+30f))
    {
        _S274 = vec2<f32>(-2.0f) * (vec2<f32>(bd_2) * v_2);
    }
    else
    {
        _S274 = vec2<f32>((-2.0f * bd_2)) * v_2;
    }
    return _S274;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    var _S275 : vec3<f32>;
    if((studio_gain_0 > 0.0f))
    {
        _S275 = (bitcast<vec3<f32>>((studio_0.meta_2.yzw))) * vec3<f32>(studio_gain_0);
    }
    else
    {
        _S275 = vec3<f32>(1.0f);
    }
    return _S275;
}

fn eval_dome_height_terms_0( bulge_1 : f32,  dm_1 : f32,  rho0_2 : f32) -> f32
{
    var h_0 : f32 = bulge_1 * dm_1 * (rho0_2 * dm_1);
    var _S276 : f32;
    if(((abs(h_0)) <= 3.4028234663852886e+38f))
    {
        _S276 = h_0;
    }
    else
    {
        _S276 = 0.0f;
    }
    return _S276;
}

fn eval_absorption_channel_0( a_14 : f32,  elev_0 : f32,  h_pos_0 : f32) -> f32
{
    if(!(a_14 > 0.0f))
    {
        return 1.0f;
    }
    var prod_0 : f32 = a_14 * elev_0 + a_14 * h_pos_0;
    var _S277 : f32;
    if((prod_0 < 88.0f))
    {
        _S277 = exp(- prod_0);
    }
    else
    {
        _S277 = 0.0f;
    }
    return _S277;
}

fn mat_norm3_0( v_3 : vec3<f32>) -> vec3<f32>
{
    var _S278 : f32 = max(max(abs(v_3.x), abs(v_3.y)), abs(v_3.z));
    var _S279 : vec3<f32>;
    if((_S278 > 9.99999986991104e+14f))
    {
        _S279 = v_3 / vec3<f32>(_S278);
    }
    else
    {
        _S279 = v_3;
    }
    var len_3 : f32 = length(_S279);
    if((len_3 > 1.00000001168609742e-07f))
    {
        _S279 = _S279 / vec3<f32>(len_3);
    }
    else
    {
        _S279 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S279;
}

fn duff_onb_0( n_6 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S280 : f32 = n_6.z;
    var s_11 : f32;
    if((_S280 >= 0.0f))
    {
        s_11 = 1.0f;
    }
    else
    {
        s_11 = -1.0f;
    }
    var a_15 : f32 = -1.0f / (s_11 + _S280);
    var _S281 : f32 = n_6.x;
    var _S282 : f32 = n_6.y;
    var b_10 : f32 = _S281 * _S282 * a_15;
    (*right_0) = vec3<f32>(1.0f + s_11 * _S281 * _S281 * a_15, s_11 * b_10, - s_11 * _S281);
    (*up_0) = vec3<f32>(b_10, s_11 + _S282 * _S282 * a_15, - _S282);
    return;
}

fn dd_sqrt_0( a_16 : vec2<f32>) -> vec2<f32>
{
    var _S283 : f32 = a_16.x;
    if(!(_S283 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var x0_0 : vec2<f32> = dd_from_0(sqrt(_S283));
    var s_12 : vec2<f32> = dd_add_0(x0_0, dd_div_0(a_16, x0_0));
    return vec2<f32>(0.5f * s_12.x, 0.5f * s_12.y);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  inv_2soft_0 : f32) -> f32
{
    var _S284 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S285 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var _S286 : f32 = rh_0.x;
    var _S287 : f32 = rh_0.y;
    var _S288 : f32 = rh_0.z;
    if(!((max(max(abs(_S286), abs(_S287)), abs(_S288))) > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var rlen_0 : vec2<f32> = dd_sqrt_0(dd_add_0(dd_add_0(dd_two_prod_0(_S286, _S286), dd_two_prod_0(_S287, _S287)), dd_two_prod_0(_S288, _S288)));
        var ux_1 : vec2<f32> = dd_div_0(dd_from_0(_S286), rlen_0);
        var uy_1 : vec2<f32> = dd_div_0(dd_from_0(_S287), rlen_0);
        var uz_0 : vec2<f32> = dd_div_0(dd_from_0(_S288), rlen_0);
        var _S289 : vec2<f32> = dd_from_0(ldir_0.x);
        var _S290 : vec2<f32> = dd_from_0(ldir_0.y);
        var _S291 : vec2<f32> = dd_from_0(ldir_0.z);
        var proj_0 : vec2<f32> = dd_add_0(dd_add_0(dd_mul_0(ux_1, _S289), dd_mul_0(uy_1, _S290)), dd_mul_0(uz_0, _S291));
        var ox_0 : vec2<f32> = dd_sub_0(ux_1, dd_mul_0(proj_0, _S289));
        var oy_0 : vec2<f32> = dd_sub_0(uy_1, dd_mul_0(proj_0, _S290));
        var oz_0 : vec2<f32> = dd_sub_0(uz_0, dd_mul_0(proj_0, _S291));
        var olen_0 : f32 = sqrt(max(dd_add_0(dd_add_0(dd_mul_0(ox_0, ox_0), dd_mul_0(oy_0, oy_0)), dd_mul_0(oz_0, oz_0)).x, 0.0f));
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S292 : vec3<f32> = vec3<f32>(ox_0.x, oy_0.x, oz_0.x) / vec3<f32>(olen_0);
            lright_0 = _S292;
            lup_0 = cross(ldir_0, _S292);
        }
    }
    var _S293 : f32 = _S284.w;
    var ax_v_0 : f32 = abs(_S293);
    var ax_c_0 : f32 = sqrt(max(1.0f - ax_v_0 * ax_v_0, 0.0f));
    var _S294 : bool = (_S293 >= 0.0f);
    var cx_0 : f32;
    if(_S294)
    {
        cx_0 = ax_c_0;
    }
    else
    {
        cx_0 = ax_v_0;
    }
    var sx_0 : f32;
    if(_S294)
    {
        sx_0 = ax_v_0;
    }
    else
    {
        sx_0 = ax_c_0;
    }
    var _S295 : f32 = _S285.w;
    var ay_v_0 : f32 = abs(_S295);
    var ay_c_0 : f32 = sqrt(max(1.0f - ay_v_0 * ay_v_0, 0.0f));
    var _S296 : bool = (_S295 >= 0.0f);
    var cy_0 : f32;
    if(_S296)
    {
        cy_0 = ay_c_0;
    }
    else
    {
        cy_0 = ay_v_0;
    }
    var sy_0 : f32;
    if(_S296)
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
    var _S297 : f32;
    if((x_2 <= 0.0031308000907301903f))
    {
        _S297 = x_2 * 12.920000076293945f;
    }
    else
    {
        _S297 = 1.0549999475479126f * pow(x_2, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S297;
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

fn eval_material_shadow_0( _S298 : u32,  _S299 : u32,  _S300 : Out_0) -> vec4<f32>
{
    var elev_1 : f32 = materials_0[_S298].depth_rim_0.x;
    var _S301 : vec4<f32> = instances_0[_S299].c0_0;
    var sa_base_0 : f32 = clamp(studio_0.lights_0.data_0[i32(0)].radiance_0.w * clamp(instances_0[_S299].c0_0.w, 0.0f, 1.0f), 0.0f, 1.0f);
    if(!(sa_base_0 > 9.9999997473787516e-06f))
    {
        return vec4<f32>(0.0f);
    }
    var offset_0 : vec2<f32> = vec2<f32>(studio_0.ambient_zenith_0.w, studio_0.ambient_horizon_0.w) * vec2<f32>(elev_1);
    var _S302 : bool;
    if(((abs(offset_0.x)) <= 3.4028234663852886e+38f))
    {
        _S302 = ((abs(offset_0.y)) <= 3.4028234663852886e+38f);
    }
    else
    {
        _S302 = false;
    }
    if(!_S302)
    {
        return vec4<f32>(0.0f);
    }
    var denom_0 : f32 = max(studio_0.ambient_nadir_0.w * elev_1, 1.0f) * 0.5f * 1.4142135381698608f;
    var cov_0 : f32;
    if((denom_0 <= 3.4028234663852886e+38f))
    {
        var p_11 : vec2<f32> = _S300.position_0.xy - offset_0;
        var _S303 : u32 = instances_0[_S299].meta_0.w;
        var p_12 : vec2<f32>;
        if(((_S303 & (u32(4)))) != u32(0))
        {
            var _S304 : vec2<f32> = instances_0[_S299].p2_0.zw;
            var v_4 : vec2<f32> = p_11 - _S304;
            var _S305 : f32 = instances_0[_S299].p2_0.x;
            var _S306 : f32 = v_4.x;
            var _S307 : f32 = instances_0[_S299].p2_0.y;
            var _S308 : f32 = v_4.y;
            p_12 = _S304 + vec2<f32>(_S305 * _S306 + _S307 * _S308, _S305 * _S308 - _S307 * _S306);
        }
        else
        {
            p_12 = p_11;
        }
        var half_size_13 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S299].box_0.zw;
        var centre_9 : vec2<f32> = instances_0[_S299].box_0.xy + half_size_13;
        var local_7 : vec2<f32> = p_12 - centre_9;
        if(((abs(local_7.x)) <= 3.4028234663852886e+38f))
        {
            _S302 = ((abs(local_7.y)) <= 3.4028234663852886e+38f);
        }
        else
        {
            _S302 = false;
        }
        if(!_S302)
        {
            return vec4<f32>(0.0f);
        }
        var r_true_1 : vec4<f32> = clamp(instances_0[_S299].radii_0, vec4<f32>(0.0f), vec4<f32>(min(half_size_13.x, half_size_13.y)));
        var d_13 : f32;
        if(((_S301.y) > 0.0f))
        {
            _S302 = ((_S301.z) > 0.0f);
        }
        else
        {
            _S302 = false;
        }
        if(_S302)
        {
            var dummy_u_0 : vec2<f32>;
            var dummy_h_0 : f32;
            folded_outline_grad_0(local_7, centre_9, p_12, half_size_13, r_true_1, _S301, i32(2), ((_S303 & (u32(32)))) != u32(0), &(d_13), &(dummy_u_0), &(dummy_h_0));
        }
        else
        {
            d_13 = rounded_box_safe_0(local_7, half_size_13, r_true_1);
        }
        cov_0 = clamp(0.5f - 0.5f * erf_of_0(d_13 / denom_0), 0.0f, 1.0f);
    }
    else
    {
        cov_0 = 0.5f;
    }
    var a_17 : f32 = sa_base_0 * cov_0;
    var _S309 : vec4<f32>;
    if((a_17 > 9.9999997473787516e-06f))
    {
        _S309 = vec4<f32>(0.0f, 0.0f, 0.0f, a_17);
    }
    else
    {
        _S309 = vec4<f32>(0.0f);
    }
    return _S309;
}

fn eval_material_rim_0( _S310 : u32,  _S311 : vec2<f32>,  _S312 : vec2<f32>,  _S313 : vec2<f32>,  _S314 : vec2<f32>,  _S315 : f32,  _S316 : vec4<f32>,  _S317 : vec4<f32>,  _S318 : bool,  _S319 : f32,  _S320 : ptr<function, vec2<f32>>,  _S321 : ptr<function, vec2<f32>>,  _S322 : ptr<function, vec2<f32>>,  _S323 : ptr<function, f32>,  _S324 : ptr<function, f32>)
{
    var _S325 : vec2<f32> = vec2<f32>(0.0f);
    (*_S320) = _S325;
    (*_S321) = _S325;
    (*_S322) = _S325;
    (*_S323) = 0.0f;
    (*_S324) = 0.0f;
    var _S326 : vec4<f32> = materials_0[_S310].optics_0;
    var _S327 : f32 = min(max(materials_0[_S310].optics_0.z, 0.0f), _S315);
    if((_S327 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S328 : bool;
    if(!_S318)
    {
        _S328 = ((- _S319) >= _S327);
    }
    else
    {
        _S328 = false;
    }
    if(_S328)
    {
        var c_9 : f32 = clamp(_S326.w, 0.0f, 1.0f);
        (*_S323) = _S327 * ((1.0f - c_9) / 3.0f + c_9 / 4.0f);
        return;
    }
    var _S329 : vec4<f32> = min(max(_S316, vec4<f32>(_S327)), vec4<f32>(_S315));
    var d_box_2 : f32;
    var g_box_1 : vec2<f32>;
    var in_smooth_corner_0 : bool;
    var q_corner_0 : vec2<f32>;
    var u_corner_0 : f32;
    var p_corner_0 : f32;
    smooth_box_grad_0(_S311, _S314, _S316, _S329, _S327, (((materials_0[_S310].meta_1.x) & (u32(16)))) != u32(0), &(d_box_2), &(g_box_1), &(in_smooth_corner_0), &(q_corner_0), &(u_corner_0), &(p_corner_0));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    if(((_S317.y) > 0.0f))
    {
        _S328 = ((_S317.z) > 0.0f);
    }
    else
    {
        _S328 = false;
    }
    var k_cap_0 : f32;
    if(_S328)
    {
        apply_fold_rim_0(d_box_2, g_box_1, _S313.y, _S317, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        d_rim_0 = d_box_2;
        var n_rim_0 : f32 = length(g_box_1);
        var _S330 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S331 : vec2<f32>;
        if(_S330)
        {
            _S331 = g_box_1 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S331 = _S325;
        }
        n_unit_1 = _S331;
        if(_S330)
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
    var c_10 : f32 = clamp(_S326.w, 0.0f, 1.0f);
    if((s_rim_0 >= _S327))
    {
        (*_S323) = _S327 * ((1.0f - c_10) / 3.0f + c_10 / 4.0f);
        return;
    }
    var taper_1 : f32;
    if(in_smooth_corner_0)
    {
        var k_corner_0 : f32 = pow(2.0f, 1.0f / p_corner_0) * (1.0f - u_corner_0 + u_corner_0 * 0.70710676908493042f);
        var _S332 : f32 = 0.125f * _S327;
        if(((q_corner_0.x) >= _S332))
        {
            k_cap_0 = 1.0f;
        }
        else
        {
            k_cap_0 = smoothstep01_0(8.0f * q_corner_0.x / _S327);
        }
        if(((q_corner_0.y) >= _S332))
        {
            taper_1 = 1.0f;
        }
        else
        {
            taper_1 = smoothstep01_0(8.0f * q_corner_0.y / _S327);
        }
        k_cap_0 = 1.0f + k_cap_0 * taper_1 * (k_corner_0 - 1.0f);
    }
    else
    {
        k_cap_0 = 1.0f;
    }
    var k_8 : f32 = clamp(1.0f - s_rim_0 / _S327, 0.0f, k_cap_0);
    (*_S324) = k_8;
    if(in_smooth_corner_0)
    {
        k_cap_0 = rim_h_prof_0(k_8, c_10, _S327);
    }
    else
    {
        if((s_rim_0 >= 0.0f))
        {
            k_cap_0 = rim_h_prof_0(k_8, c_10, _S327);
        }
        else
        {
            k_cap_0 = s_rim_0;
        }
    }
    (*_S323) = k_cap_0;
    if((has_grad_0 <= 0.0f))
    {
        _S328 = true;
    }
    else
    {
        _S328 = (k_8 <= 0.0f);
    }
    if(_S328)
    {
        return;
    }
    var _S333 : f32 = k_8 * k_8;
    (*_S320) = vec2<f32>(- mix(_S333, _S333 * k_8, c_10)) * n_unit_1;
    var _S334 : vec4<f32> = materials_0[_S310].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S310].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S311, _S314, _S329, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S321) = (*_S320) * vec2<f32>(taper_1);
    (*_S322) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S334.y) * vec2<f32>((mix(k_8, _S333, 0.5f * c_10) * taper_1));
    return;
}

fn eval_absorption_atten_0( _S335 : u32,  _S336 : f32,  _S337 : f32) -> vec3<f32>
{
    var _S338 : vec3<f32> = max(materials_0[_S335].absorption_glow_0.xyz, vec3<f32>(0.0f));
    var _S339 : f32 = _S338.x;
    var _S340 : bool;
    if((_S339 <= 0.0f))
    {
        _S340 = ((_S338.y) <= 0.0f);
    }
    else
    {
        _S340 = false;
    }
    if(_S340)
    {
        _S340 = ((_S338.z) <= 0.0f);
    }
    else
    {
        _S340 = false;
    }
    if(_S340)
    {
        return vec3<f32>(1.0f);
    }
    var _S341 : f32 = max(materials_0[_S335].depth_rim_0.x, 0.0f);
    var _S342 : f32 = max(_S336 + _S337, 0.0f);
    return vec3<f32>(eval_absorption_channel_0(_S339, _S341, _S342), eval_absorption_channel_0(_S338.y, _S341, _S342), eval_absorption_channel_0(_S338.z, _S341, _S342));
}

fn eval_studio_0( _S343 : u32,  _S344 : u32,  _S345 : Out_0,  _S346 : vec2<f32>,  _S347 : vec2<f32>,  _S348 : vec2<f32>) -> vec3<f32>
{
    var _S349 : f32 = materials_0[_S343].grade_0.w;
    if((_S349 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var _S350 : vec4<u32> = materials_0[_S343].meta_1;
    var elem_anchor_0 : bool = (((materials_0[_S343].meta_1.x) & (u32(2)))) != u32(0);
    var _S351 : bool;
    if((((instances_0[_S344].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S351 = !elem_anchor_0;
    }
    else
    {
        _S351 = false;
    }
    var g_5 : vec2<f32>;
    if(_S351)
    {
        var _S352 : f32 = instances_0[_S344].p2_0.x;
        var _S353 : f32 = _S348.x;
        var _S354 : f32 = instances_0[_S344].p2_0.y;
        var _S355 : f32 = _S348.y;
        g_5 = vec2<f32>(_S352 * _S353 - _S354 * _S355, _S354 * _S353 + _S352 * _S355);
    }
    else
    {
        g_5 = _S348;
    }
    var _S356 : f32 = g_5.x;
    var _S357 : f32 = g_5.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S356), abs(_S357))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_5, g_5);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S356 * inv_0, -2.0f * _S357 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S358 : f32 = clamp(2.0f * (_S346.y - _S347.y) / max(instances_0[_S344].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S346.x - _S347.x) / max(instances_0[_S344].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S358;
    }
    else
    {
        var _S359 : f32 = clamp(2.0f * _S345.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S345.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S359;
    }
    var _S360 : f32 = R_1.z;
    var out_rgb_0 : vec3<f32>;
    if((_S360 >= 0.0f))
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S360));
    }
    else
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S360));
    }
    var _S361 : f32 = materials_0[_S343].surface_0.y;
    var _S362 : u32 = min(studio_0.meta_2.x, u32(4));
    var _S363 : vec3<f32> = vec3<f32>(0.0f);
    var k_9 : u32 = u32(0);
    var spec_sum_0 : vec3<f32> = _S363;
    loop
    {
        if((k_9 < _S362))
        {
        }
        else
        {
            break;
        }
        var _S364 : u32 = k_9;
        var _S365 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S364];
        var _S366 : f32 = eval_softbox_vis_0(R_1, &(_S365), ax_1, ay_2, _S361);
        var spec_sum_1 : vec3<f32> = spec_sum_0 + vec3<f32>(_S366) * studio_0.lights_0.data_0[_S364].radiance_0.xyz;
        k_9 = k_9 + u32(1);
        spec_sum_0 = spec_sum_1;
    }
    return (out_rgb_0 + spec_sum_0 * vec3<f32>((bitcast<f32>((_S350.w))))) * vec3<f32>(_S349);
}

fn shade_material_surface_0( _S367 : u32,  _S368 : u32,  _S369 : Out_0,  _S370 : vec2<f32>,  _S371 : vec2<f32>,  _S372 : vec2<f32>,  _S373 : vec3<f32>,  _S374 : vec3<f32>,  _S375 : f32,  _S376 : f32) -> vec4<f32>
{
    var has_studio_0 : bool = ((materials_0[_S367].grade_0.w) > 0.0f);
    var _S377 : vec3<f32> = vec3<f32>(0.0f);
    var schlick_0 : f32;
    var f_d_0 : f32;
    var lstudio_0 : vec3<f32>;
    if(has_studio_0)
    {
        if(((max(abs(_S372.x), abs(_S372.y))) <= 9.99999986991104e+14f))
        {
            schlick_0 = 1.0f / sqrt(1.0f + dot(_S372, _S372));
        }
        else
        {
            schlick_0 = 0.0f;
        }
        var one_m_0 : f32 = 1.0f - schlick_0;
        var one_m2_0 : f32 = one_m_0 * one_m_0;
        var schlick_1 : f32 = one_m2_0 * one_m2_0 * one_m_0;
        var f0_d_0 : f32 = materials_0[_S367].optics_0.x;
        var _S378 : f32 = f0_d_0 + (1.0f - f0_d_0) * schlick_1;
        var _S379 : vec3<f32> = eval_studio_0(_S367, _S368, _S369, _S370, _S371, _S372);
        schlick_0 = schlick_1;
        f_d_0 = _S378;
        lstudio_0 = _S379;
    }
    else
    {
        schlick_0 = 0.0f;
        f_d_0 = 0.0f;
        lstudio_0 = _S377;
    }
    var metal_0 : f32 = clamp(materials_0[_S367].surface_0.x, 0.0f, 1.0f);
    var _S380 : f32 = max(materials_0[_S367].emission_0.w, 0.0f);
    var out_lin_0 : vec3<f32> = _S374 * vec3<f32>((1.0f - metal_0)) * vec3<f32>((1.0f - f_d_0)) + mix(vec3<f32>(f_d_0), _S373 + (vec3<f32>(1.0f) - _S373) * vec3<f32>(schlick_0), vec3<f32>(metal_0)) * lstudio_0 + materials_0[_S367].emission_0.xyz;
    var spec_a_0 : f32;
    if(has_studio_0)
    {
        spec_a_0 = clamp(f_d_0, 0.0f, 1.0f);
    }
    else
    {
        spec_a_0 = 0.0f;
    }
    var sa_0 : f32 = clamp(_S375 + (1.0f - _S375) * max(max(spec_a_0, metal_0), clamp(_S380, 0.0f, 1.0f)), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S381 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S381) * _S381;
    }
    else
    {
        enc_0 = _S377;
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S376 * sa_0)), _S377, vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S382 : u32,  _S383 : u32,  _S384 : Out_0,  _S385 : vec2<f32>,  _S386 : vec2<f32>,  _S387 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S383].c0_0.w, 0.0f, 1.0f);
    var _S388 : u32 = materials_0[_S382].meta_1.x;
    var _S389 : bool;
    if(((_S388 & (u32(65536)))) != u32(0))
    {
        _S389 = true;
    }
    else
    {
        _S389 = ((materials_0[_S382].depth_rim_0.z) <= 0.0f);
    }
    if(_S389)
    {
        _S389 = true;
    }
    else
    {
        _S389 = (op_0 <= 0.0f);
    }
    if(_S389)
    {
        _S389 = true;
    }
    else
    {
        if(((materials_0[_S382].rim_light_colour_0.w) <= 0.0f))
        {
            _S389 = ((materials_0[_S382].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S389 = false;
        }
    }
    if(_S389)
    {
        return vec4<f32>(0.0f);
    }
    var _S390 : vec4<f32> = instances_0[_S383].box_0;
    var _S391 : vec4<f32> = materials_0[_S382].depth_rim_0;
    var cov_1 : f32 = clamp(band_cover_0(- _S387, min(instances_0[_S383].box_0.z, instances_0[_S383].box_0.w), materials_0[_S382].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_1 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = ((_S388 & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S390.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S386;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S385;
    }
    else
    {
        d_dir_0 = _S384.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S391.w * 0.01745329238474369f;
    var _S392 : f32 = cos(rad_0);
    var _S393 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S392, _S393);
    var len_4 : f32 = abs(ref_size_0.x * _S392) + abs(ref_size_0.y * _S393);
    if((len_4 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_4);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_12 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S382].rim_light_colour_0, materials_0[_S382].rim_light_colour2_0, vec4<f32>(clamp(t_12 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S382].rim_light_colour2_0, materials_0[_S382].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S382].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_12 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_1 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S394 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S395 : Out_0 = Out_0( position_5, _S394.index_6, _S394.turned_5 );
    var _S396 : u32 = _S394.index_6;
    var _S397 : u32 = instances_0[_S396].meta_0.w;
    var _S398 : u32 = (_S397 >> (u32(8)));
    if(((_S397 & (u32(128)))) != u32(0))
    {
        var _S399 : pixelOutput_4 = pixelOutput_4( eval_material_shadow_0(_S398, _S394.index_6, _S395) );
        return _S399;
    }
    var _S400 : vec2<f32> = shape_pos_0(_S394.index_6, _S395);
    var _S401 : vec4<f32> = instances_0[_S396].box_0;
    var _S402 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S396].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S396].box_0.xy + _S402;
    var _S403 : f32 = min(_S402.x, _S402.y);
    var _S404 : vec4<f32> = instances_0[_S396].c0_0;
    var op_1 : f32 = clamp(instances_0[_S396].c0_0.w, 0.0f, 1.0f);
    var folded_0 : bool;
    if(!(_S403 > 0.0f))
    {
        folded_0 = true;
    }
    else
    {
        folded_0 = !(op_1 > 0.0f);
    }
    if(folded_0)
    {
        var _S405 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S405;
    }
    if(((_S404.y) > 0.0f))
    {
        folded_0 = ((_S404.z) > 0.0f);
    }
    else
    {
        folded_0 = false;
    }
    var _S406 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S396].radii_0, _S406, vec4<f32>(_S403));
    var d_true_0 : f32;
    var cover_5 : f32;
    if(folded_0)
    {
        if((((materials_0[_S398].meta_1.x) & (u32(65536)))) != u32(0))
        {
            d_true_0 = lens_outline_0(_S394.index_6, _S400);
            const _S407 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S408 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_7 : f32 = length(vec2<f32>(lens_outline_0(_S394.index_6, _S400 + _S407) - lens_outline_0(_S394.index_6, _S400 - _S407), lens_outline_0(_S394.index_6, _S400 + _S408) - lens_outline_0(_S394.index_6, _S400 - _S408)));
            if((n_7 > 0.0f))
            {
                cover_5 = d_true_0 / n_7;
            }
            else
            {
                cover_5 = d_true_0;
            }
            d_true_0 = cover_5;
        }
        else
        {
            var dummy_u_1 : vec2<f32>;
            var dummy_h_1 : f32;
            folded_outline_grad_0(_S400 - centre_10, centre_10, _S400, _S402, r_true_2, _S404, i32(1), ((_S397 & (u32(32)))) != u32(0), &(d_true_0), &(dummy_u_1), &(dummy_h_1));
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S409 : f32 = min(_S401.z, _S401.w);
        var _S410 : f32 = rounded_box_0(_S400 - centre_10, _S402, r_true_2);
        d_true_0 = _S410;
        cover_5 = clamp(span_over_0(min(- _S410, _S409 * 0.5f), 0.0f, _S409), 0.0f, 1.0f);
    }
    var cov_2 : f32 = cover_5 * op_1;
    if(!(cov_2 > 0.0f))
    {
        var _S411 : pixelOutput_4 = pixelOutput_4( _S406 );
        return _S411;
    }
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S396].p0_0.x / 255.0f;
    var force_fallback_0 : bool = ((_S397 & (u32(8)))) != u32(0);
    var _S412 : f32 = materials_0[_S398].grade_0.w;
    var has_studio_1 : bool = (_S412 > 0.0f);
    var _S413 : vec4<f32> = materials_0[_S398].surface_0;
    var metal_1 : f32 = clamp(materials_0[_S398].surface_0.x, 0.0f, 1.0f);
    var _S414 : f32 = max(materials_0[_S398].emission_0.w, 0.0f);
    var _S415 : vec4<f32> = materials_0[_S398].absorption_glow_0;
    var has_absorption_0 : bool;
    if(((materials_0[_S398].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S415.y) > 0.0f);
    }
    if(has_absorption_0)
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S415.z) > 0.0f);
    }
    var need_dome_0 : bool;
    if((((materials_0[_S398].meta_1.x) & (u32(65536)))) == u32(0))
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
            need_dome_0 = (_S414 > 0.0f);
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
        var local_8 : vec2<f32> = _S400 - centre_10;
        var _S416 : vec2<f32> = vec2<f32>(0.0f);
        var grad_rim_0 : vec2<f32> = _S416;
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        var h_rim_0 : f32 = 0.0f;
        var dummy_k_0 : f32 = 0.0f;
        if(((materials_0[_S398].optics_0.z) > 0.0f))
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
            eval_material_rim_0(_S398, local_8, centre_10, _S400, _S402, _S403, r_true_2, _S404, folded_0, d_true_0, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0), &(h_rim_0), &(dummy_k_0));
        }
        var _S417 : f32 = materials_0[_S398].depth_rim_0.y;
        if(_S417 != 0.0f)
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
        var dome_n_0 : vec2<f32> = _S416;
        var dome_dm_0 : f32 = 0.0f;
        var dome_has_fold_0 : bool = false;
        var dome_fold_num_0 : f32 = 0.0f;
        var dome_ok_0 : bool;
        if(need_dome_0)
        {
            var _S418 : bool = eval_dome_terms_0(local_8, _S400.y, _S402, _S403, _S404, &(dome_n_0), &(dome_dm_0), &(dome_has_fold_0), &(dome_fold_num_0));
            dome_ok_0 = _S418;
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
            grad_dome_0 = eval_dome_normal_terms_0(_S417, dome_n_0, dome_dm_0, dome_has_fold_0, dome_fold_num_0, _S403, _S404);
        }
        else
        {
            grad_dome_0 = _S416;
        }
        var grad_normal_0 : vec2<f32>;
        if(has_studio_1)
        {
            grad_normal_0 = grad_rim_0 + grad_dome_0;
        }
        else
        {
            grad_normal_0 = _S416;
        }
        var base_lin_0 : vec3<f32> = materials_0[_S398].base_colour_0.xyz;
        var base_a_0 : f32 = clamp(materials_0[_S398].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32>;
        if(has_studio_1)
        {
            diff_env_0 = studio_diffuse_env_0(_S412);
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
                body_a_0 = eval_dome_height_terms_0(_S417, dome_dm_0, _S403);
            }
            else
            {
                body_a_0 = 0.0f;
            }
            if(has_absorption_0)
            {
                body_lin_0 = eval_absorption_atten_0(_S398, h_rim_0, body_a_0);
            }
            else
            {
                body_lin_0 = vec3<f32>(1.0f);
            }
            var f_a_0 : f32 = (1.0f - clamp(_S413.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * (materials_0[_S398].fallback_tail_0.xyz * body_lin_0);
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_material_surface_0(_S398, _S394.index_6, _S395, _S400, centre_10, grad_normal_0, base_lin_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_2);
    }
    else
    {
        if(force_fallback_0)
        {
            surface_premul_0 = vec4<f32>(materials_0[_S398].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S398].base_colour_0;
        }
        var a_18 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_2;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_18), a_18);
    }
    var _S419 : vec4<f32> = eval_rim_light_0(_S398, _S394.index_6, _S395, _S400, centre_10, d_true_0);
    var _S420 : pixelOutput_4 = pixelOutput_4( _S419 + vec4<f32>((1.0f - _S419.w)) * surface_premul_0 );
    return _S420;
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
fn material_glow_main( _S421 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S422 : Out_0 = Out_0( position_6, _S421.index_7, _S421.turned_6 );
    var _S423 : u32 = _S421.index_7;
    var _S424 : u32 = instances_0[_S423].meta_0.w;
    var glow_r_0 : f32 = materials_0[(_S424 >> (u32(8)))].absorption_glow_0.w;
    var _S425 : f32 = max(materials_0[(_S424 >> (u32(8)))].emission_0.w, 0.0f);
    var _S426 : vec4<f32> = instances_0[_S423].c0_0;
    var op_2 : f32 = clamp(instances_0[_S423].c0_0.w, 0.0f, 1.0f);
    var _S427 : vec3<f32> = max(materials_0[(_S424 >> (u32(8)))].emission_0.xyz, vec3<f32>(0.0f));
    var _S428 : bool;
    if(!(glow_r_0 > 0.0f))
    {
        _S428 = true;
    }
    else
    {
        _S428 = !(_S425 > 0.0f);
    }
    if(_S428)
    {
        _S428 = true;
    }
    else
    {
        _S428 = !(op_2 > 0.0f);
    }
    if(_S428)
    {
        _S428 = true;
    }
    else
    {
        _S428 = ((_S427.x + _S427.y + _S427.z) <= 0.0f);
    }
    if(_S428)
    {
        var _S429 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S429;
    }
    var _S430 : vec2<f32> = shape_pos_0(_S421.index_7, _S422);
    var _S431 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S423].box_0.zw;
    var centre_11 : vec2<f32> = instances_0[_S423].box_0.xy + _S431;
    var _S432 : f32 = min(_S431.x, _S431.y);
    if(!(_S432 > 0.0f))
    {
        var _S433 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S433;
    }
    var _S434 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_3 : vec4<f32> = clamp(instances_0[_S423].radii_0, _S434, vec4<f32>(_S432));
    var d_14 : f32;
    if(((_S426.y) > 0.0f))
    {
        _S428 = ((_S426.z) > 0.0f);
    }
    else
    {
        _S428 = false;
    }
    if(_S428)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(_S430 - centre_11, centre_11, _S430, _S431, r_true_3, _S426, i32(2), ((_S424 & (u32(32)))) != u32(0), &(d_14), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_14 = rounded_box_0(_S430 - centre_11, _S431, r_true_3);
    }
    var glow_cover_0 : f32 = clamp(0.5f - 0.5f * erf_of_0(d_14 / (glow_r_0 * 0.5f * 1.4142135381698608f)), 0.0f, 1.0f);
    if(!(glow_cover_0 > 0.0f))
    {
        var _S435 : pixelOutput_5 = pixelOutput_5( _S434 );
        return _S435;
    }
    var cov_op_0 : f32 = glow_cover_0 * op_2;
    var glow_val_0 : vec3<f32> = _S427 * vec3<f32>(cov_op_0);
    var glow_srgb_0 : vec3<f32> = mat_linear_to_srgb_0(glow_val_0);
    var _S436 : f32 = glow_srgb_0.x;
    var _S437 : f32 = glow_srgb_0.y;
    var _S438 : f32 = glow_srgb_0.z;
    var _S439 : f32 = max(clamp(_S425 * cov_op_0, 0.0f, 1.0f), max(_S436, max(_S437, _S438)));
    if((_S439 <= 9.9999997473787516e-06f))
    {
        var _S440 : pixelOutput_5 = pixelOutput_5( _S434 );
        return _S440;
    }
    var noise_1 : f32 = (ig_dither_noise_0(position_6.xy) - 0.5f) * instances_0[_S423].p0_0.x / 255.0f;
    var _S441 : f32;
    if(((glow_val_0.x) > 0.0f))
    {
        _S441 = clamp(_S436 + noise_1 * _S439, 0.0f, _S439);
    }
    else
    {
        _S441 = 0.0f;
    }
    var _S442 : f32;
    if(((glow_val_0.y) > 0.0f))
    {
        _S442 = clamp(_S437 + noise_1 * _S439, 0.0f, _S439);
    }
    else
    {
        _S442 = 0.0f;
    }
    var _S443 : f32;
    if(((glow_val_0.z) > 0.0f))
    {
        _S443 = clamp(_S438 + noise_1 * _S439, 0.0f, _S439);
    }
    else
    {
        _S443 = 0.0f;
    }
    var _S444 : pixelOutput_5 = pixelOutput_5( vec4<f32>(vec3<f32>(_S441, _S442, _S443), _S439) );
    return _S444;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S445 : u32 = input_0.index_0;
    var _S446 : u32 = instances_0[_S445].meta_0.w;
    var _S447 : u32 = (_S446 >> (u32(8)));
    var _S448 : vec2<f32> = shape_pos_0(input_0.index_0, input_0);
    var _S449 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S445].box_0.zw;
    var centre_12 : vec2<f32> = instances_0[_S445].box_0.xy + _S449;
    var _S450 : f32 = min(_S449.x, _S449.y);
    var _S451 : bool;
    if(!(_S450 > 0.0f))
    {
        _S451 = true;
    }
    else
    {
        _S451 = !((instances_0[_S445].c0_0.w) > 0.0f);
    }
    if(_S451)
    {
        return 0.0f;
    }
    var d_15 : f32;
    if((((materials_0[_S447].meta_1.x) & (u32(65536)))) != u32(0))
    {
        var _S452 : vec4<f32> = instances_0[_S445].c0_0;
        if(((instances_0[_S445].c0_0.y) > 0.0f))
        {
            d_15 = lens_outline_0(input_0.index_0, _S448);
            const _S453 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S454 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_8 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, _S448 + _S453) - lens_outline_0(input_0.index_0, _S448 - _S453), lens_outline_0(input_0.index_0, _S448 + _S454) - lens_outline_0(input_0.index_0, _S448 - _S454)));
            var _S455 : f32;
            if((n_8 > 0.0f))
            {
                _S455 = d_15 / n_8;
            }
            else
            {
                _S455 = d_15;
            }
            d_15 = _S455;
        }
        else
        {
            d_15 = rounded_box_0(_S448 - centre_12, _S449, instances_0[_S445].radii_0);
        }
        return clamp(0.5f - d_15, 0.0f, 1.0f) * _S452.w;
    }
    var local_9 : vec2<f32> = _S448 - centre_12;
    var r_true_4 : vec4<f32> = clamp(instances_0[_S445].radii_0, vec4<f32>(0.0f), vec4<f32>(_S450));
    var _S456 : vec4<f32> = instances_0[_S445].c0_0;
    if(((instances_0[_S445].c0_0.y) > 0.0f))
    {
        _S451 = ((_S456.z) > 0.0f);
    }
    else
    {
        _S451 = false;
    }
    if(_S451)
    {
        var dummy_u_3 : vec2<f32>;
        var dummy_h_3 : f32;
        folded_outline_grad_0(local_9, centre_12, _S448, _S449, r_true_4, _S456, i32(1), ((_S446 & (u32(32)))) != u32(0), &(d_15), &(dummy_u_3), &(dummy_h_3));
    }
    else
    {
        d_15 = rounded_box_0(local_9, _S449, r_true_4);
    }
    var cover_6 : f32 = clamp(0.5f - d_15, 0.0f, 1.0f) * clamp(_S456.w, 0.0f, 1.0f);
    if(!(cover_6 > 0.0f))
    {
        return 0.0f;
    }
    var rim_a_1 : f32 = eval_rim_light_0(_S447, input_0.index_0, input_0, _S448, centre_12, d_15).w;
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
fn material_glass_punch_main( _S457 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S458 : Out_0 = Out_0( position_7, _S457.index_8, _S457.turned_7 );
    var _S459 : pixelOutput_6 = pixelOutput_6( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S458)) );
    return _S459;
}

fn eval_dome_disp_terms_0( rb_0 : f32,  n_9 : vec2<f32>,  dm_2 : f32,  has_fold_t_1 : bool,  fold_num_1 : f32,  rho0_3 : f32,  fold_info_12 : vec4<f32>) -> vec2<f32>
{
    if(rb_0 == 0.0f)
    {
        return vec2<f32>(0.0f);
    }
    var s_13 : f32 = -2.0f * rb_0 * dm_2;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_13)) * n_9;
    var _S460 : bool;
    if(has_fold_t_1)
    {
        _S460 = fold_num_1 != 0.0f;
    }
    else
    {
        _S460 = false;
    }
    if(_S460)
    {
        disp_dome_0[i32(1)] = disp_dome_0[i32(1)] + s_13 * rho0_3 * fold_num_1 / fold_info_12.z;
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
    var _S461 : f32;
    if((x_3 <= 0.040449999272823334f))
    {
        _S461 = x_3 / 12.920000076293945f;
    }
    else
    {
        _S461 = pow((x_3 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S461;
}

fn mat_srgb_to_linear_0( c_12 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_12.x), mat_srgb_to_linear_ch_0(c_12.y), mat_srgb_to_linear_ch_0(c_12.z));
}

fn glass_screen_vector_0( _S462 : u32,  _S463 : vec2<f32>) -> vec2<f32>
{
    var _S464 : f32 = instances_0[_S462].p2_0.x;
    var _S465 : f32 = _S463.x;
    var _S466 : f32 = instances_0[_S462].p2_0.y;
    var _S467 : f32 = _S463.y;
    return vec2<f32>(_S464 * _S465 - _S466 * _S467, _S466 * _S465 + _S464 * _S467);
}

fn sample_material_backdrop_0( _S468 : u32,  _S469 : vec2<f32>,  _S470 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S468].meta_0.y + frame_0.lens_base_0);
    var _S471 : vec2<f32> = instances_0[_S468].p1_0.xy;
    var _S472 : vec2<f32> = instances_0[_S468].p1_0.zw;
    var _S473 : vec4<f32> = sample_lens_page_0(slot_1, (_S469 - _S471) / _S472);
    var c_13 : vec4<f32>;
    if(((dot(_S470, _S470)) > 0.0f))
    {
        var s_14 : i32 = i32(1);
        c_13 = _S473;
        loop
        {
            if((s_14 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_14 : vec4<f32> = c_13 + sample_lens_page_0(slot_1, (_S469 + _S470 * vec2<f32>((f32(s_14) / 7.0f)) - _S471) / _S472);
            s_14 = s_14 + i32(1);
            c_13 = c_14;
        }
        c_13 = c_13 / vec4<f32>(8.0f);
    }
    else
    {
        c_13 = _S473;
    }
    return c_13;
}

fn sample_material_rim_backdrop_0( _S474 : u32,  _S475 : vec2<f32>,  _S476 : vec2<f32>) -> vec4<f32>
{
    var slot_2 : u32 = find_page_0(instances_0[_S474].meta_0.y + frame_0.lens_base_0 + u32(64));
    var _S477 : vec2<f32> = instances_0[_S474].c1_0.xy;
    var _S478 : vec2<f32> = instances_0[_S474].c1_0.zw;
    var _S479 : vec4<f32> = sample_lens_page_0(slot_2, (_S475 - _S477) / _S478);
    var c_15 : vec4<f32>;
    if(((dot(_S476, _S476)) > 0.0f))
    {
        var s_15 : i32 = i32(1);
        c_15 = _S479;
        loop
        {
            if((s_15 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_16 : vec4<f32> = c_15 + sample_lens_page_0(slot_2, (_S475 + _S476 * vec2<f32>((f32(s_15) / 7.0f)) - _S477) / _S478);
            s_15 = s_15 + i32(1);
            c_15 = c_16;
        }
        c_15 = c_15 / vec4<f32>(8.0f);
    }
    else
    {
        c_15 = _S479;
    }
    return c_15;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S480 : u32 = input_1.index_0;
    var _S481 : u32 = instances_0[_S480].meta_0.w;
    var _S482 : u32 = (_S481 >> (u32(8)));
    var _S483 : vec2<f32> = shape_pos_0(input_1.index_0, input_1);
    var _S484 : vec4<f32> = instances_0[_S480].c0_0;
    var opacity_1 : f32 = instances_0[_S480].c0_0.w;
    var dither_1 : f32 = instances_0[_S480].p0_0.x;
    var _S485 : vec4<f32> = materials_0[_S482].grade_0;
    var vivid_1 : f32 = materials_0[_S482].grade_0.z;
    var _S486 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S480].box_0.zw;
    var centre_13 : vec2<f32> = instances_0[_S480].box_0.xy + _S486;
    var _S487 : f32 = min(_S486.x, _S486.y);
    var rim_active_1 : bool;
    if(!(_S487 > 0.0f))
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
    var _S488 : vec4<u32> = materials_0[_S482].meta_1;
    var _S489 : u32 = materials_0[_S482].meta_1.x;
    var has_absorption_1 : bool;
    var g_6 : vec2<f32>;
    var q_10 : vec2<f32>;
    var smear_1 : vec2<f32>;
    var d_16 : f32;
    var n_10 : f32;
    if(((_S489 & (u32(65536)))) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S482].optics_0.y;
        var band_1 : f32 = materials_0[_S482].optics_0.z;
        var scatter_1 : f32 = _S485.y;
        var rim_curve_1 : f32 = materials_0[_S482].optics_0.w;
        var _S490 : vec2<f32> = vec2<f32>(0.0f);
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
        var _S491 : bool = ((_S484.y) > 0.0f);
        if(_S491)
        {
            var _S492 : f32 = lens_outline_0(input_1.index_0, _S483);
            const _S493 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S494 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_7 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, _S483 + _S493) - lens_outline_0(input_1.index_0, _S483 - _S493), lens_outline_0(input_1.index_0, _S483 + _S494) - lens_outline_0(input_1.index_0, _S483 - _S494));
            var n_11 : f32 = length(g_7);
            if((n_11 > 0.0f))
            {
                d_16 = _S492 / n_11;
            }
            else
            {
                d_16 = _S492;
            }
            n_10 = n_11;
            g_6 = g_7;
        }
        else
        {
            d_16 = rounded_box_0(_S483 - centre_13, _S486, instances_0[_S480].radii_0);
            n_10 = 0.0f;
            g_6 = _S490;
        }
        var coverage_1 : f32 = clamp(0.5f - d_16, 0.0f, 1.0f) * opacity_1;
        if(!(coverage_1 > 0.0f))
        {
            (*out_premul_0) = vec4<f32>(0.0f);
            (*out_cover_0) = 0.0f;
            return;
        }
        if(!_S491)
        {
            has_absorption_1 = rim_active_1;
        }
        else
        {
            has_absorption_1 = false;
        }
        if(has_absorption_1)
        {
            has_absorption_1 = ((- d_16) < band_1);
        }
        else
        {
            has_absorption_1 = false;
        }
        if(has_absorption_1)
        {
            const _S495 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S496 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_8 : vec2<f32> = vec2<f32>(rounded_box_0(_S483 + _S495 - centre_13, _S486, instances_0[_S480].radii_0) - rounded_box_0(_S483 - _S495 - centre_13, _S486, instances_0[_S480].radii_0), rounded_box_0(_S483 + _S496 - centre_13, _S486, instances_0[_S480].radii_0) - rounded_box_0(_S483 - _S496 - centre_13, _S486, instances_0[_S480].radii_0));
            n_10 = length(g_8);
            g_6 = g_8;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_16) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var k_10 : f32 = clamp(1.0f - - d_16 / band_1, 0.0f, 1.0f);
            if((n_10 > 0.0f))
            {
                rim_active_1 = (k_10 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_10 : vec2<f32> = _S483 - centre_13;
                    var _S497 : f32 = local_10.x;
                    var r_corner_1 : f32;
                    if((_S497 < 0.0f))
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_16 = instances_0[_S480].radii_0.x;
                        }
                        else
                        {
                            d_16 = instances_0[_S480].radii_0.w;
                        }
                        r_corner_1 = d_16;
                    }
                    else
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_16 = instances_0[_S480].radii_0.y;
                        }
                        else
                        {
                            d_16 = instances_0[_S480].radii_0.z;
                        }
                        r_corner_1 = d_16;
                    }
                    var _S498 : vec2<f32> = max(_S486 - vec2<f32>(min(r_corner_1, _S487)), _S490);
                    var _S499 : f32 = _S498.x;
                    var _S500 : f32 = _S498.y;
                    var edge_pos_1 : f32;
                    if((_S499 >= _S500))
                    {
                        if((_S499 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S497)) < _S499);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S497) / max(_S499, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S500 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_10.y)) < _S500);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_10.y) / max(_S500, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S501 : f32 = k_10 * k_10;
                    var _S502 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_10, _S501, 0.5f * rim_curve_1) * taper_2));
                    q_10 = _S483 + g_6 / vec2<f32>(n_10) * vec2<f32>(reach_1) * vec2<f32>((mix(_S501, _S501 * k_10, rim_curve_1) * taper_2));
                    smear_1 = _S502;
                }
                else
                {
                    var _S503 : vec2<f32> = vec2<f32>(k_10);
                    var _S504 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * _S503;
                    q_10 = _S483 + g_6 / vec2<f32>(n_10) * vec2<f32>(reach_1) * _S503 * _S503;
                    smear_1 = _S504;
                }
            }
            else
            {
                q_10 = _S483;
                smear_1 = _S490;
            }
        }
        else
        {
            q_10 = _S483;
            smear_1 = _S490;
        }
        if(((_S481 & (u32(4)))) != u32(0))
        {
            var _S505 : vec2<f32> = glass_screen_vector_0(input_1.index_0, smear_1);
            q_10 = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, q_10 - _S483);
            smear_1 = _S505;
        }
        var c_17 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_10, smear_1).xyz;
        var _S506 : vec3<f32> = vec3<f32>(dot(c_17, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_18 : vec3<f32> = mix(clamp(_S506 + (c_17 - _S506) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S482].tint_0.xyz, vec3<f32>(materials_0[_S482].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(input_1.position_0.xy) - 0.5f) * dither_1 / 255.0f));
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_18 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_11 : vec2<f32> = _S483 - centre_13;
    var _S507 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_5 : vec4<f32> = clamp(instances_0[_S480].radii_0, _S507, vec4<f32>(_S487));
    if(((_S484.y) > 0.0f))
    {
        rim_active_1 = ((_S484.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    var d_17 : f32;
    if(rim_active_1)
    {
        var dummy_u_4 : vec2<f32>;
        var dummy_h_4 : f32;
        folded_outline_grad_0(local_11, centre_13, _S483, _S486, r_true_5, _S484, i32(1), ((_S481 & (u32(32)))) != u32(0), &(d_17), &(dummy_u_4), &(dummy_h_4));
    }
    else
    {
        d_17 = rounded_box_0(local_11, _S486, r_true_5);
    }
    var cover_7 : f32 = clamp(0.5f - d_17, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    if(!(cover_7 > 0.0f))
    {
        (*out_premul_0) = _S507;
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S508 : f32 = _S485.w;
    var has_studio_2 : bool = (_S508 > 0.0f);
    var _S509 : vec4<f32> = materials_0[_S482].surface_0;
    var metal_2 : f32 = clamp(materials_0[_S482].surface_0.x, 0.0f, 1.0f);
    var _S510 : f32 = max(materials_0[_S482].emission_0.w, 0.0f);
    var _S511 : vec4<f32> = materials_0[_S482].absorption_glow_0;
    if(((materials_0[_S482].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S511.y) > 0.0f);
    }
    if(has_absorption_1)
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S511.z) > 0.0f);
    }
    var _S512 : vec2<f32> = vec2<f32>(0.0f);
    var grad_rim_1 : vec2<f32> = _S512;
    var disp_rim_0 : vec2<f32> = _S512;
    var smear_2 : vec2<f32> = _S512;
    var h_rim_1 : f32 = 0.0f;
    var rim_k_0 : f32 = 0.0f;
    var rim_soft_0 : f32 = (bitcast<f32>((_S488.y)));
    var rim_soft_active_0 : bool;
    if(((_S481 & (u32(2)))) != u32(0))
    {
        rim_soft_active_0 = (rim_soft_0 > 0.0f);
    }
    else
    {
        rim_soft_active_0 = false;
    }
    var _S513 : vec4<f32> = materials_0[_S482].optics_0;
    var need_dome_1 : bool;
    if(((materials_0[_S482].optics_0.z) > 0.0f))
    {
        if((_S513.y) != 0.0f)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = ((_S485.y) > 0.0f);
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
        eval_material_rim_0(_S482, local_11, centre_13, _S483, _S486, _S487, r_true_5, _S484, rim_active_1, d_17, &(grad_rim_1), &(disp_rim_0), &(smear_2), &(h_rim_1), &(rim_k_0));
    }
    var dome_rb_0 : f32 = (bitcast<f32>((_S488.z)));
    if(dome_rb_0 != 0.0f)
    {
        need_dome_1 = true;
    }
    else
    {
        if((materials_0[_S482].depth_rim_0.y) != 0.0f)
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
    var dome_n_1 : vec2<f32> = _S512;
    var dome_dm_1 : f32 = 0.0f;
    var dome_has_fold_1 : bool = false;
    var dome_fold_num_1 : f32 = 0.0f;
    var dome_ok_1 : bool;
    if(need_dome_1)
    {
        var _S514 : bool = eval_dome_terms_0(local_11, _S483.y, _S486, _S487, _S484, &(dome_n_1), &(dome_dm_1), &(dome_has_fold_1), &(dome_fold_num_1));
        dome_ok_1 = _S514;
    }
    else
    {
        dome_ok_1 = false;
    }
    if(dome_ok_1)
    {
        g_6 = eval_dome_disp_terms_0(dome_rb_0, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S487, _S484);
    }
    else
    {
        g_6 = _S512;
    }
    var _S515 : vec2<f32> = vec2<f32>(_S513.y);
    var _S516 : vec2<f32> = _S483 + _S515 * disp_rim_0 + g_6;
    if(((_S481 & (u32(4)))) != u32(0))
    {
        var _S517 : vec2<f32> = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, _S515 * disp_rim_0 + g_6);
        smear_2 = glass_screen_vector_0(input_1.index_0, smear_2);
        q_10 = _S517;
    }
    else
    {
        q_10 = _S516;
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
    var _S518 : vec3<f32> = vec3<f32>(0.0f);
    var _S519 : vec3<f32> = vec3<f32>(1.0f);
    var tint_premul_0 : vec3<f32> = clamp(materials_0[_S482].tint_0.xyz, _S518, _S519);
    var ta_0 : f32 = clamp(materials_0[_S482].tint_0.w, 0.0f, 1.0f);
    var is_exact_0 : bool = ((_S489 & (u32(1)))) != u32(0);
    var _S520 : vec4<f32> = materials_0[_S482].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(_S509.z, 0.0f, 1.0f)) * clamp(materials_0[_S482].base_colour_0.w, 0.0f, 1.0f);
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
        full_shade_0 = (_S510 > 0.0f);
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
            var _S521 : vec3<f32> = vec3<f32>(tra_0);
            var st_0 : vec3<f32> = clamp(sample_0.xyz / _S521, _S518, _S519);
            var _S522 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S522 + (st_0 - _S522) * vec3<f32>((1.0f + vivid_1)), _S518, _S519) * _S521;
        }
        else
        {
            srgb_0 = _S518;
        }
        var _S523 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S523, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_premul_0 + srgb_0 * vec3<f32>(_S523) + vec3<f32>((noise_2 * tra_1)), _S518, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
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
            rim_active_1 = (materials_0[_S482].depth_rim_0.y) != 0.0f;
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            d_16 = eval_dome_height_terms_0(materials_0[_S482].depth_rim_0.y, dome_dm_1, _S487);
        }
        else
        {
            d_16 = 0.0f;
        }
        var atten_0 : vec3<f32>;
        if(has_absorption_1)
        {
            atten_0 = eval_absorption_atten_0(_S482, h_rim_1, d_16);
        }
        else
        {
            atten_0 = _S519;
        }
        if(is_exact_0)
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S524 : vec3<f32> = vec3<f32>(tra_0);
                var st_1 : vec3<f32> = clamp(sample_0.xyz / _S524, _S518, _S519);
                var _S525 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S525 + (st_1 - _S525) * vec3<f32>((1.0f + vivid_1)), _S518, _S519) * _S524;
            }
            else
            {
                srgb_0 = _S518;
            }
            var _S526 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_premul_0 + srgb_0 * vec3<f32>(_S526);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S526, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S527 : vec3<f32> = vec3<f32>(tra_2);
                atten_0 = mat_srgb_to_linear_0(srgb_1 / _S527) * atten_0 * _S527;
            }
            else
            {
                atten_0 = _S518;
            }
            srgb_0 = atten_0;
            n_10 = tra_2;
        }
        else
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S528 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = sample_0.xyz / _S528;
                var _S529 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S529 + (st_2 - _S529) * vec3<f32>((1.0f + vivid_1)), _S518) * atten_0 * _S528;
            }
            else
            {
                srgb_0 = _S518;
            }
            var _S530 : f32 = 1.0f - ta_0;
            var _S531 : f32 = clamp(ta_0 + tra_0 * _S530, 0.0f, 1.0f);
            srgb_0 = tint_premul_0 + srgb_0 * vec3<f32>(_S530);
            n_10 = _S531;
        }
        var base_lin_1 : vec3<f32> = _S520.xyz;
        var diff_env_1 : vec3<f32>;
        if(has_studio_2)
        {
            diff_env_1 = studio_diffuse_env_0(_S508);
        }
        else
        {
            diff_env_1 = _S519;
        }
        if((f_a_1 > 0.0f))
        {
            atten_0 = base_lin_1 * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            atten_0 = _S518;
        }
        var _S532 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = atten_0 + vec3<f32>(_S532) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S532 * n_10, 0.0f, 1.0f);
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
                rim_active_1 = (materials_0[_S482].depth_rim_0.y) != 0.0f;
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                smear_1 = eval_dome_normal_terms_0(materials_0[_S482].depth_rim_0.y, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S487, _S484);
            }
            else
            {
                smear_1 = _S512;
            }
            var grad_normal_1 : vec2<f32>;
            if(has_studio_2)
            {
                grad_normal_1 = grad_rim_1 + smear_1;
            }
            else
            {
                grad_normal_1 = _S512;
            }
            surface_premul_1 = shade_material_surface_0(_S482, input_1.index_0, input_1, _S483, centre_13, grad_normal_1, base_lin_1, body_lin_1, body_a_1, noise_2) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S533 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S533) * _S533;
            }
            else
            {
                enc_1 = _S518;
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_2 * body_a_1)), _S518, vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S534 : vec4<f32> = eval_rim_light_0(_S482, input_1.index_0, input_1, _S483, centre_13, d_17);
    var _S535 : f32 = _S534.w;
    (*out_premul_0) = _S534 + vec4<f32>((1.0f - _S535)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S535 - cover_7 * _S535;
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
fn material_glass_main( _S536 : pixelInput_7, @builtin(position) position_8 : vec4<f32>) -> pixelOutput_7
{
    var _S537 : Out_0 = Out_0( position_8, _S536.index_9, _S536.turned_8 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S537, &(premul_0), &(cover_8));
    var _S538 : pixelOutput_7 = pixelOutput_7( premul_0 );
    return _S538;
}
