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

fn rim_w_prof_0( k_4 : f32,  c_6 : f32) -> f32
{
    var _S193 : f32 = k_4 * k_4;
    return mix(_S193, _S193 * k_4, c_6);
}

fn rim_scat_prof_0( k_5 : f32,  c_7 : f32) -> f32
{
    return mix(k_5, k_5 * k_5, 0.5f * c_7);
}

fn side_edge_pos_0( coord_0 : f32,  lo_5 : f32,  hi_6 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_6 - lo_5);
    var _S194 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S194 = true;
    }
    else
    {
        _S194 = (coord_0 <= lo_5);
    }
    if(_S194)
    {
        _S194 = true;
    }
    else
    {
        _S194 = (coord_0 >= hi_6);
    }
    if(_S194)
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
    var _S195 : f32 = local_3.x;
    var _S196 : f32 = half_size_8.x;
    var _S197 : f32 = - _S196;
    var _S198 : f32 = r_5.x;
    var _S199 : f32 = r_5.y;
    var _S200 : f32 = r_5.w;
    var _S201 : f32 = r_5.z;
    var _S202 : f32 = local_3.y;
    var _S203 : f32 = half_size_8.y;
    var _S204 : f32 = - _S203;
    var _S205 : f32 = n_unit_0.y;
    var _S206 : f32 = max(- _S205, 0.0f);
    var _S207 : f32 = max(_S205, 0.0f);
    var _S208 : f32 = n_unit_0.x;
    var _S209 : f32 = max(- _S208, 0.0f);
    var _S210 : f32 = max(_S208, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S206 * _S206 * smoothstep01_0(side_edge_pos_0(_S195, _S197 + _S198, _S196 - _S199)) + _S207 * _S207 * smoothstep01_0(side_edge_pos_0(_S195, _S197 + _S200, _S196 - _S201)) + _S209 * _S209 * smoothstep01_0(side_edge_pos_0(_S202, _S204 + _S198, _S203 - _S200)) + _S210 * _S210 * smoothstep01_0(side_edge_pos_0(_S202, _S204 + _S199, _S203 - _S201)), 0.0f, 1.0f);
}

fn eval_dome_terms_0( local_4 : vec2<f32>,  py_2 : f32,  half_size_9 : vec2<f32>,  rho0_0 : f32,  fold_info_8 : vec4<f32>,  out_n_0 : ptr<function, vec2<f32>>,  out_dm_0 : ptr<function, f32>,  out_has_fold_t_0 : ptr<function, bool>,  out_fold_num_0 : ptr<function, f32>) -> bool
{
    (*out_n_0) = vec2<f32>(0.0f);
    (*out_dm_0) = 0.0f;
    (*out_has_fold_t_0) = false;
    (*out_fold_num_0) = 0.0f;
    if(!(rho0_0 > 0.0f))
    {
        return false;
    }
    var d_11 : vec2<f32> = local_4;
    var _S211 : f32 = half_size_9.x;
    var _S212 : f32 = half_size_9.y;
    if((_S211 >= _S212))
    {
        var half_spine_0 : f32 = _S211 - _S212;
        d_11[i32(0)] = d_11[i32(0)] - clamp(d_11.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S212 - _S211;
        d_11[i32(1)] = d_11[i32(1)] - clamp(d_11.y, - half_spine_1, half_spine_1);
    }
    var n_3 : vec2<f32> = d_11 / vec2<f32>(rho0_0);
    var u_2 : f32 = dot(n_3, n_3);
    var _S213 : f32 = fold_info_8.y;
    var _S214 : bool;
    if((_S213 > 0.0f))
    {
        _S214 = ((fold_info_8.z) > 0.0f);
    }
    else
    {
        _S214 = false;
    }
    var u_3 : f32;
    if(_S214)
    {
        var wr_0 : f32 = clamp(_S213 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_2, fold_info_8))
        {
            var w_1 : vec2<f32>;
            var w1_2 : vec2<f32>;
            var omt2_3 : vec2<f32>;
            var abs_t_1 : f32;
            var sgn_1 : f32;
            var _S215 : bool = dd_fold_eval_0(py_2, fold_info_8, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
            if(_S215)
            {
                var u_4 : f32 = u_2 + alpha_0 * (omt2_3.x * omt2_3.x);
                (*out_fold_num_0) = alpha_0 * (-4.0f * sgn_1 * abs_t_1 * omt2_3.x);
                (*out_has_fold_t_0) = true;
                u_3 = u_4;
            }
            else
            {
                u_3 = u_2;
            }
        }
        else
        {
            var df_3 : f32 = py_2 - fold_info_8.x;
            var _S216 : f32 = fold_info_8.z;
            if(((abs(df_3)) < _S216))
            {
                var t_10 : f32 = df_3 / _S216;
                var omt2_4 : f32 = 1.0f - t_10 * t_10;
                var u_5 : f32 = u_2 + alpha_0 * omt2_4 * omt2_4;
                (*out_fold_num_0) = alpha_0 * (-4.0f * t_10 * omt2_4);
                (*out_has_fold_t_0) = true;
                u_3 = u_5;
            }
            else
            {
                u_3 = u_2;
            }
        }
    }
    else
    {
        u_3 = u_2;
    }
    var _S217 : f32 = max(1.0f - u_3, 0.0f);
    if((_S217 <= 0.0f))
    {
        return false;
    }
    (*out_n_0) = n_3;
    (*out_dm_0) = _S217;
    return true;
}

fn eval_dome_normal_0( bulge_0 : f32,  local_5 : vec2<f32>,  py_3 : f32,  half_size_10 : vec2<f32>,  rho0_1 : f32,  fold_info_9 : vec4<f32>) -> vec2<f32>
{
    var n_4 : vec2<f32>;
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
        var _S218 : bool = eval_dome_terms_0(local_5, py_3, half_size_10, rho0_1, fold_info_9, &(n_4), &(dm_0), &(has_fold_t_0), &(fold_num_0));
        safe_rs_0 = !_S218;
    }
    if(safe_rs_0)
    {
        return vec2<f32>(0.0f);
    }
    var bd_1 : f32 = bulge_0 * dm_0;
    var abd_0 : f32 = abs(bd_1);
    if(!(abd_0 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var v_1 : vec2<f32> = vec2<f32>(2.0f) * n_4;
    if(has_fold_t_0)
    {
        safe_rs_0 = fold_num_0 != 0.0f;
    }
    else
    {
        safe_rs_0 = false;
    }
    var sgn_2 : f32;
    if(safe_rs_0)
    {
        var span_1 : f32 = fold_info_9.z;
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
            if((bd_1 > 0.0f) == (fold_num_0 > 0.0f))
            {
                sgn_2 = -1.0f;
            }
            else
            {
                sgn_2 = 1.0f;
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
                return vec2<f32>(0.0f, sgn_2 * 1.0000000272564224e+16f);
            }
            var gy_num_0 : f32 = -2.0f * (bd_1 * fold_num_0);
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
                return vec2<f32>(0.0f, sgn_2 * 1.0000000272564224e+16f);
            }
            var gx_0 : f32 = -4.0f * (bd_1 * n_4.x);
            var gy_0 : f32 = -4.0f * (bd_1 * n_4.y) + gy_num_0 / span_1 * rho0_1;
            var _S219 : f32 = max(abs(gx_0), abs(gy_0));
            if((_S219 >= 1.0000000272564224e+16f))
            {
                return vec2<f32>(gx_0, gy_0) * vec2<f32>((1.0000000272564224e+16f / _S219));
            }
            return vec2<f32>(gx_0, gy_0);
        }
        v_1[i32(1)] = v_1[i32(1)] + rho0_1 / span_1 * fold_num_0;
    }
    var _S220 : f32 = max(abs(v_1.x), abs(v_1.y));
    if(!(_S220 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    if((_S220 >= 1.0f))
    {
        safe_rs_0 = (abd_0 >= (5.000000136282112e+15f / _S220));
    }
    else
    {
        if((abd_0 >= 5.000000136282112e+15f))
        {
            safe_rs_0 = ((abd_0 * _S220) >= 5.000000136282112e+15f);
        }
        else
        {
            safe_rs_0 = false;
        }
    }
    if(safe_rs_0)
    {
        if((bd_1 > 0.0f))
        {
            sgn_2 = -1.0f;
        }
        else
        {
            sgn_2 = 1.0f;
        }
        return v_1 / vec2<f32>(_S220) * vec2<f32>((sgn_2 * 1.0000000272564224e+16f));
    }
    var _S221 : vec2<f32>;
    if((abd_0 >= 1.00000001504746622e+30f))
    {
        _S221 = vec2<f32>(-2.0f) * (vec2<f32>(bd_1) * v_1);
    }
    else
    {
        _S221 = vec2<f32>((-2.0f * bd_1)) * v_1;
    }
    return _S221;
}

fn mat_srgb_to_linear_ch_0( c_8 : f32) -> f32
{
    var x_2 : f32 = clamp(c_8, 0.0f, 1.0f);
    var _S222 : f32;
    if((x_2 <= 0.040449999272823334f))
    {
        _S222 = x_2 / 12.920000076293945f;
    }
    else
    {
        _S222 = pow((x_2 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S222;
}

fn mat_srgb_to_linear_0( c_9 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_9.x), mat_srgb_to_linear_ch_0(c_9.y), mat_srgb_to_linear_ch_0(c_9.z));
}

fn mat_norm3_0( v_2 : vec3<f32>) -> vec3<f32>
{
    var _S223 : f32 = max(max(abs(v_2.x), abs(v_2.y)), abs(v_2.z));
    var _S224 : vec3<f32>;
    if((_S223 > 9.99999986991104e+14f))
    {
        _S224 = v_2 / vec3<f32>(_S223);
    }
    else
    {
        _S224 = v_2;
    }
    var len_1 : f32 = length(_S224);
    if((len_1 > 1.00000001168609742e-07f))
    {
        _S224 = _S224 / vec3<f32>(len_1);
    }
    else
    {
        _S224 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S224;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    if((studio_gain_0 <= 0.0f))
    {
        return vec3<f32>(1.0f);
    }
    var _S225 : vec3<f32> = vec3<f32>(0.5f) * (studio_0.ambient_zenith_0.xyz + studio_0.ambient_horizon_0.xyz);
    var _S226 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_6 : u32 = u32(0);
    var out_rgb_0 : vec3<f32> = _S225;
    loop
    {
        if((k_6 < _S226))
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

fn duff_onb_0( n_5 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S227 : f32 = n_5.z;
    var s_9 : f32;
    if((_S227 >= 0.0f))
    {
        s_9 = 1.0f;
    }
    else
    {
        s_9 = -1.0f;
    }
    var a_14 : f32 = -1.0f / (s_9 + _S227);
    var _S228 : f32 = n_5.x;
    var _S229 : f32 = n_5.y;
    var b_9 : f32 = _S228 * _S229 * a_14;
    (*right_0) = vec3<f32>(1.0f + s_9 * _S228 * _S228 * a_14, s_9 * b_9, - s_9 * _S228);
    (*up_0) = vec3<f32>(b_9, s_9 + _S229 * _S229 * a_14, - _S229);
    return;
}

fn dd_sqrt_0( a_15 : vec2<f32>) -> vec2<f32>
{
    var _S230 : f32 = a_15.x;
    if(!(_S230 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var x0_0 : vec2<f32> = dd_from_0(sqrt(_S230));
    var s_10 : vec2<f32> = dd_add_0(x0_0, dd_div_0(a_15, x0_0));
    return vec2<f32>(0.5f * s_10.x, 0.5f * s_10.y);
}

fn smoothstep_range_0( e0_0 : f32,  e1_0 : f32,  x_3 : f32) -> f32
{
    var denom_0 : f32 = e1_0 - e0_0;
    if(((abs(denom_0)) < 1.00000001168609742e-07f))
    {
        var _S231 : f32;
        if((x_3 < e0_0))
        {
            _S231 = 0.0f;
        }
        else
        {
            _S231 = 1.0f;
        }
        return _S231;
    }
    return smoothstep01_0((x_3 - e0_0) / denom_0);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  roughness_0 : f32) -> f32
{
    var _S232 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S233 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var _S234 : f32 = rh_0.x;
    var _S235 : f32 = rh_0.y;
    var _S236 : f32 = rh_0.z;
    if(!((max(max(abs(_S234), abs(_S235)), abs(_S236))) > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var rlen_0 : vec2<f32> = dd_sqrt_0(dd_add_0(dd_add_0(dd_two_prod_0(_S234, _S234), dd_two_prod_0(_S235, _S235)), dd_two_prod_0(_S236, _S236)));
        var ux_0 : vec2<f32> = dd_div_0(dd_from_0(_S234), rlen_0);
        var uy_0 : vec2<f32> = dd_div_0(dd_from_0(_S235), rlen_0);
        var uz_0 : vec2<f32> = dd_div_0(dd_from_0(_S236), rlen_0);
        var _S237 : vec2<f32> = dd_from_0(ldir_0.x);
        var _S238 : vec2<f32> = dd_from_0(ldir_0.y);
        var _S239 : vec2<f32> = dd_from_0(ldir_0.z);
        var proj_0 : vec2<f32> = dd_add_0(dd_add_0(dd_mul_0(ux_0, _S237), dd_mul_0(uy_0, _S238)), dd_mul_0(uz_0, _S239));
        var ox_0 : vec2<f32> = dd_sub_0(ux_0, dd_mul_0(proj_0, _S237));
        var oy_0 : vec2<f32> = dd_sub_0(uy_0, dd_mul_0(proj_0, _S238));
        var oz_0 : vec2<f32> = dd_sub_0(uz_0, dd_mul_0(proj_0, _S239));
        var olen_0 : f32 = sqrt(max(dd_add_0(dd_add_0(dd_mul_0(ox_0, ox_0), dd_mul_0(oy_0, oy_0)), dd_mul_0(oz_0, oz_0)).x, 0.0f));
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S240 : vec3<f32> = vec3<f32>(ox_0.x, oy_0.x, oz_0.x) / vec3<f32>(olen_0);
            lright_0 = _S240;
            lup_0 = cross(ldir_0, _S240);
        }
    }
    var hx_0 : f32 = clamp(_S232.w, 0.0099999997764825821f, 1.5393804311752319f);
    var hy_0 : f32 = clamp(_S233.w, 0.0099999997764825821f, 1.5393804311752319f);
    var cx_0 : f32 = cos(hx_0);
    var cy_0 : f32 = cos(hy_0);
    var r_dot_d_0 : f32 = dot(R_0, ldir_0);
    var r_dot_r_0 : f32 = dot(R_0, lright_0);
    var r_dot_u_0 : f32 = dot(R_0, lup_0);
    var _S241 : f32 = sin(hx_0) * r_dot_d_0;
    var _S242 : f32 = sin(hy_0) * r_dot_d_0;
    var rough2_0 : f32 = roughness_0 * roughness_0;
    var soft_0 : f32 = 0.019999999552965164f + 0.55000001192092896f * rough2_0;
    var _S243 : f32 = - soft_0;
    return smoothstep_range_0(soft_0, _S243, max(cx_0 * r_dot_r_0 - _S241, - cx_0 * r_dot_r_0 - _S241)) * smoothstep_range_0(soft_0, _S243, max(cy_0 * r_dot_u_0 - _S242, - cy_0 * r_dot_u_0 - _S242)) / (1.0f + 2.5f * rough2_0);
}

fn mat_linear_to_srgb_ch_0( c_10 : f32) -> f32
{
    var x_4 : f32 = clamp(c_10, 0.0f, 1.0f);
    var _S244 : f32;
    if((x_4 <= 0.0031308000907301903f))
    {
        _S244 = x_4 * 12.920000076293945f;
    }
    else
    {
        _S244 = 1.0549999475479126f * pow(x_4, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S244;
}

fn mat_linear_to_srgb_0( c_11 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_linear_to_srgb_ch_0(c_11.x), mat_linear_to_srgb_ch_0(c_11.y), mat_linear_to_srgb_ch_0(c_11.z));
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

fn eval_material_rim_smooth_0( _S245 : u32,  _S246 : vec2<f32>,  _S247 : vec2<f32>,  _S248 : vec2<f32>,  _S249 : vec2<f32>,  _S250 : f32,  _S251 : f32,  _S252 : vec4<f32>,  _S253 : vec4<f32>,  _S254 : ptr<function, vec2<f32>>,  _S255 : ptr<function, vec2<f32>>,  _S256 : ptr<function, vec2<f32>>)
{
    var u_6 : f32 = clamp(_S251 / _S250, 0.0f, 1.0f);
    var c_12 : f32 = clamp(materials_0[_S245].optics_0.w, 0.0f, 1.0f);
    var _S257 : f32 = _S246.x;
    var sgn_x_0 : f32;
    if((_S257 < 0.0f))
    {
        sgn_x_0 = -1.0f;
    }
    else
    {
        sgn_x_0 = 1.0f;
    }
    var _S258 : f32 = _S246.y;
    var sgn_y_0 : f32;
    if((_S258 < 0.0f))
    {
        sgn_y_0 = -1.0f;
    }
    else
    {
        sgn_y_0 = 1.0f;
    }
    var k_y_0 : f32 = clamp(1.0f - (_S249.y - abs(_S258)) / _S250, 0.0f, 1.0f);
    var w_y_0 : f32 = rim_w_prof_0(k_y_0, c_12);
    var _S259 : f32 = _S253.y;
    var folded_0 : bool;
    if((_S259 > 0.0f))
    {
        folded_0 = ((_S253.z) > 0.0f);
    }
    else
    {
        folded_0 = false;
    }
    var _S260 : vec2<f32> = vec2<f32>(sgn_x_0, 0.0f);
    var taper_1 : f32;
    var k_x_0 : f32;
    var u_x_0 : vec2<f32>;
    if(!folded_0)
    {
        k_x_0 = clamp(1.0f - (_S249.x - abs(_S257)) / _S250, 0.0f, 1.0f);
        u_x_0 = _S260;
    }
    else
    {
        var _S261 : f32 = _S248.y;
        var dw_dy_0 : f32;
        var w_fold_0 : f32;
        var huge_gy_1 : bool;
        if(dd_fold_safe_0(_S261, _S253))
        {
            var w_dd_2 : vec2<f32>;
            var w1_dd_0 : vec2<f32>;
            var omt2_dd_0 : vec2<f32>;
            var abs_t_2 : f32;
            var sgn_3 : f32;
            var _S262 : bool = dd_fold_eval_0(_S261, _S253, &(w_dd_2), &(w1_dd_0), &(omt2_dd_0), &(abs_t_2), &(sgn_3));
            if(_S262)
            {
                var _S263 : f32 = w_dd_2.x;
                if((abs_t_2 > 0.0f))
                {
                    huge_gy_1 = ((w1_dd_0.x) > 0.0f);
                }
                else
                {
                    huge_gy_1 = false;
                }
                if(huge_gy_1)
                {
                    var q_6 : f32 = w1_dd_0.x / _S253.z * (4.0f * abs_t_2);
                    var _S264 : bool = !(q_6 < 9.9999998430674944e+17f);
                    if(_S264)
                    {
                        taper_1 = - sgn_3;
                        dw_dy_0 = 0.0f;
                    }
                    else
                    {
                        var _S265 : f32 = - sgn_3 * q_6;
                        taper_1 = 0.0f;
                        dw_dy_0 = _S265;
                    }
                    huge_gy_1 = _S264;
                }
                else
                {
                    huge_gy_1 = false;
                    taper_1 = 0.0f;
                    dw_dy_0 = 0.0f;
                }
                w_fold_0 = _S263;
            }
            else
            {
                huge_gy_1 = false;
                taper_1 = 0.0f;
                dw_dy_0 = 0.0f;
                w_fold_0 = 0.0f;
            }
        }
        else
        {
            var df_4 : f32 = _S261 - _S253.x;
            var _S266 : f32 = _S253.z;
            if(((abs(df_4)) < _S266))
            {
                var t_11 : f32 = df_4 / _S266;
                var omt2_5 : f32 = 1.0f - t_11 * t_11;
                var w1_3 : f32 = _S259 * omt2_5;
                var _S267 : f32 = w1_3 * omt2_5;
                if(t_11 != 0.0f)
                {
                    huge_gy_1 = (w1_3 > 0.0f);
                }
                else
                {
                    huge_gy_1 = false;
                }
                if(huge_gy_1)
                {
                    var q_7 : f32 = w1_3 / _S266 * (4.0f * abs(t_11));
                    if(!(q_7 < 9.9999998430674944e+17f))
                    {
                        if((t_11 > 0.0f))
                        {
                            taper_1 = -1.0f;
                        }
                        else
                        {
                            taper_1 = 1.0f;
                        }
                        huge_gy_1 = true;
                        dw_dy_0 = 0.0f;
                    }
                    else
                    {
                        if((t_11 > 0.0f))
                        {
                            taper_1 = -1.0f;
                        }
                        else
                        {
                            taper_1 = 1.0f;
                        }
                        var _S268 : f32 = taper_1 * q_7;
                        huge_gy_1 = false;
                        taper_1 = 0.0f;
                        dw_dy_0 = _S268;
                    }
                }
                else
                {
                    huge_gy_1 = false;
                    taper_1 = 0.0f;
                    dw_dy_0 = 0.0f;
                }
                w_fold_0 = _S267;
            }
            else
            {
                huge_gy_1 = false;
                taper_1 = 0.0f;
                dw_dy_0 = 0.0f;
                w_fold_0 = 0.0f;
            }
        }
        if(huge_gy_1)
        {
            var _S269 : vec2<f32> = vec2<f32>(0.0f, taper_1);
            k_x_0 = 1.0f;
            u_x_0 = _S269;
        }
        else
        {
            var gn_x_0 : vec2<f32> = vec2<f32>(sgn_x_0, dw_dy_0);
            var n_x_0 : f32 = length(gn_x_0);
            var _S270 : vec2<f32> = gn_x_0 / vec2<f32>(n_x_0);
            k_x_0 = clamp(1.0f - (_S249.x - w_fold_0 - abs(_S257)) / n_x_0 / _S250, 0.0f, 1.0f);
            u_x_0 = _S270;
        }
    }
    var grad_add_0 : vec2<f32> = vec2<f32>(- rim_w_prof_0(k_x_0, c_12)) * u_x_0 + vec2<f32>(0.0f, - w_y_0 * sgn_y_0);
    var scat_add_0 : vec2<f32> = (vec2<f32>(0) - u_x_0) * vec2<f32>(rim_scat_prof_0(k_x_0, c_12)) + vec2<f32>(0.0f, - sgn_y_0 * rim_scat_prof_0(k_y_0, c_12));
    (*_S254) = grad_add_0;
    var scat_vec_0 : vec2<f32>;
    var n_eff_0 : vec2<f32>;
    if((u_6 > 0.0f))
    {
        var d_rim_0 : f32;
        var n_unit_1 : vec2<f32>;
        var has_grad_0 : f32;
        if(folded_0)
        {
            folded_outline_grad_0(_S246, _S247, _S248, _S249, _S252, _S253, false, false, &(d_rim_0), &(n_unit_1), &(has_grad_0));
        }
        else
        {
            var g_rim_0 : vec2<f32>;
            rounded_box_grad_0(_S246, _S249, _S252, &(d_rim_0), &(g_rim_0));
            var n_rim_0 : f32 = length(g_rim_0);
            var _S271 : bool = (n_rim_0 > 1.00000001168609742e-07f);
            if(_S271)
            {
                u_x_0 = g_rim_0 / vec2<f32>(n_rim_0);
            }
            else
            {
                u_x_0 = vec2<f32>(0.0f);
            }
            n_unit_1 = u_x_0;
            if(_S271)
            {
                sgn_x_0 = 1.0f;
            }
            else
            {
                sgn_x_0 = 0.0f;
            }
            has_grad_0 = sgn_x_0;
        }
        var k_c_0 : f32 = clamp(1.0f - - d_rim_0 / _S250, 0.0f, 1.4142135381698608f - 0.41421356797218323f * u_6);
        var w_c_0 : f32 = rim_w_prof_0(k_c_0, c_12);
        if((has_grad_0 > 0.0f))
        {
            scat_vec_0 = vec2<f32>(- w_c_0) * n_unit_1;
        }
        else
        {
            scat_vec_0 = vec2<f32>(0.0f);
        }
        if((has_grad_0 > 0.0f))
        {
            n_eff_0 = (vec2<f32>(0) - n_unit_1) * vec2<f32>(rim_scat_prof_0(k_c_0, c_12));
        }
        else
        {
            n_eff_0 = vec2<f32>(0.0f);
        }
        var _S272 : vec2<f32> = vec2<f32>(u_6);
        (*_S254) = mix(grad_add_0, scat_vec_0, _S272);
        scat_vec_0 = mix(scat_add_0, n_eff_0, _S272);
    }
    else
    {
        scat_vec_0 = scat_add_0;
    }
    var g_len_0 : f32 = length((*_S254));
    if((g_len_0 > 1.00000001168609742e-07f))
    {
        n_eff_0 = (vec2<f32>(0) - (*_S254)) / vec2<f32>(g_len_0);
    }
    else
    {
        n_eff_0 = vec2<f32>(0.0f);
    }
    var _S273 : vec4<f32> = materials_0[_S245].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S245].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S246, _S249, _S252, n_eff_0, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S255) = (*_S254) * vec2<f32>(taper_1);
    (*_S256) = vec2<f32>((_S273.y * taper_1)) * scat_vec_0;
    return;
}

fn eval_material_rim_0( _S274 : u32,  _S275 : vec2<f32>,  _S276 : vec2<f32>,  _S277 : vec2<f32>,  _S278 : vec2<f32>,  _S279 : f32,  _S280 : vec4<f32>,  _S281 : vec4<f32>,  _S282 : ptr<function, vec2<f32>>,  _S283 : ptr<function, vec2<f32>>,  _S284 : ptr<function, vec2<f32>>)
{
    var _S285 : vec2<f32> = vec2<f32>(0.0f);
    (*_S282) = _S285;
    (*_S283) = _S285;
    (*_S284) = _S285;
    var _S286 : vec4<f32> = materials_0[_S274].optics_0;
    var _S287 : f32 = min(max(materials_0[_S274].optics_0.z, 0.0f), _S279);
    if((_S287 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var mitred_0 : bool = (((materials_0[_S274].meta_1.x) & (u32(16)))) != u32(0);
    var taper_2 : f32;
    if(((_S275.x) < 0.0f))
    {
        if(((_S275.y) < 0.0f))
        {
            taper_2 = _S280.x;
        }
        else
        {
            taper_2 = _S280.w;
        }
    }
    else
    {
        if(((_S275.y) < 0.0f))
        {
            taper_2 = _S280.y;
        }
        else
        {
            taper_2 = _S280.z;
        }
    }
    var r_q_0 : f32 = clamp(taper_2, 0.0f, _S279);
    var r_opt_0 : vec4<f32>;
    if(mitred_0)
    {
        r_opt_0 = _S280;
    }
    else
    {
        r_opt_0 = min(max(_S280, vec4<f32>(_S287)), vec4<f32>(_S279));
    }
    var _S288 : bool;
    if(!mitred_0)
    {
        _S288 = (r_q_0 < _S287);
    }
    else
    {
        _S288 = false;
    }
    if(_S288)
    {
        eval_material_rim_smooth_0(_S274, _S275, _S276, _S277, _S278, _S287, r_q_0, r_opt_0, _S281, &((*_S282)), &((*_S283)), &((*_S284)));
        return;
    }
    var d_rim_1 : f32;
    var n_unit_2 : vec2<f32>;
    var has_grad_1 : f32;
    if(((_S281.y) > 0.0f))
    {
        _S288 = ((_S281.z) > 0.0f);
    }
    else
    {
        _S288 = false;
    }
    if(_S288)
    {
        folded_outline_grad_0(_S275, _S276, _S277, _S278, r_opt_0, _S281, false, false, &(d_rim_1), &(n_unit_2), &(has_grad_1));
    }
    else
    {
        var g_rim_1 : vec2<f32>;
        rounded_box_grad_0(_S275, _S278, r_opt_0, &(d_rim_1), &(g_rim_1));
        var n_rim_1 : f32 = length(g_rim_1);
        var _S289 : bool = (n_rim_1 > 1.00000001168609742e-07f);
        var _S290 : vec2<f32>;
        if(_S289)
        {
            _S290 = g_rim_1 / vec2<f32>(n_rim_1);
        }
        else
        {
            _S290 = _S285;
        }
        n_unit_2 = _S290;
        if(_S289)
        {
            taper_2 = 1.0f;
        }
        else
        {
            taper_2 = 0.0f;
        }
        has_grad_1 = taper_2;
    }
    var s_rim_0 : f32 = - d_rim_1;
    if((s_rim_0 >= _S287))
    {
        _S288 = true;
    }
    else
    {
        _S288 = (has_grad_1 <= 0.0f);
    }
    if(_S288)
    {
        return;
    }
    var k_7 : f32 = clamp(1.0f - s_rim_0 / _S287, 0.0f, 1.0f);
    if((k_7 <= 0.0f))
    {
        return;
    }
    var c_13 : f32 = clamp(_S286.w, 0.0f, 1.0f);
    var _S291 : f32 = k_7 * k_7;
    (*_S282) = vec2<f32>(- mix(_S291, _S291 * k_7, c_13)) * n_unit_2;
    var _S292 : vec4<f32> = materials_0[_S274].grade_0;
    var gain_2 : f32 = clamp(materials_0[_S274].grade_0.x, 0.0f, 1.0f);
    if((gain_2 > 0.0f))
    {
        taper_2 = continuous_edge_taper_0(_S275, _S278, r_opt_0, n_unit_2, gain_2);
    }
    else
    {
        taper_2 = 1.0f;
    }
    (*_S283) = (*_S282) * vec2<f32>(taper_2);
    (*_S284) = (vec2<f32>(0) - n_unit_2) * vec2<f32>(_S292.y) * vec2<f32>((mix(k_7, _S291, 0.5f * c_13) * taper_2));
    return;
}

fn eval_studio_0( _S293 : u32,  _S294 : u32,  _S295 : Out_0,  _S296 : vec2<f32>,  _S297 : vec2<f32>,  _S298 : vec2<f32>) -> vec3<f32>
{
    var _S299 : f32 = materials_0[_S293].grade_0.w;
    if((_S299 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var elem_anchor_0 : bool = (((materials_0[_S293].meta_1.x) & (u32(2)))) != u32(0);
    var _S300 : bool;
    if((((instances_0[_S294].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S300 = !elem_anchor_0;
    }
    else
    {
        _S300 = false;
    }
    var g_4 : vec2<f32>;
    if(_S300)
    {
        var _S301 : f32 = instances_0[_S294].p2_0.x;
        var _S302 : f32 = _S298.x;
        var _S303 : f32 = instances_0[_S294].p2_0.y;
        var _S304 : f32 = _S298.y;
        g_4 = vec2<f32>(_S301 * _S302 - _S303 * _S304, _S303 * _S302 + _S301 * _S304);
    }
    else
    {
        g_4 = _S298;
    }
    var _S305 : f32 = g_4.x;
    var _S306 : f32 = g_4.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S305), abs(_S306))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_4, g_4);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S305 * inv_0, -2.0f * _S306 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S307 : f32 = clamp(2.0f * (_S296.y - _S297.y) / max(instances_0[_S294].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S296.x - _S297.x) / max(instances_0[_S294].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S307;
    }
    else
    {
        var _S308 : f32 = clamp(2.0f * _S295.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S295.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S308;
    }
    var _S309 : f32 = R_1.z;
    var out_rgb_2 : vec3<f32>;
    if((_S309 >= 0.0f))
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S309));
    }
    else
    {
        out_rgb_2 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S309));
    }
    var _S310 : f32 = clamp(materials_0[_S293].surface_0.y, 0.0f, 1.0f);
    var _S311 : u32 = min(studio_0.meta_2.x, u32(4));
    var k_8 : u32 = u32(0);
    loop
    {
        if((k_8 < _S311))
        {
        }
        else
        {
            break;
        }
        var _S312 : u32 = k_8;
        var _S313 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S312];
        var _S314 : f32 = eval_softbox_vis_0(R_1, &(_S313), ax_1, ay_2, _S310);
        var out_rgb_3 : vec3<f32> = out_rgb_2 + vec3<f32>(_S314) * studio_0.lights_0.data_0[_S312].radiance_0.xyz;
        k_8 = k_8 + u32(1);
        out_rgb_2 = out_rgb_3;
    }
    return out_rgb_2 * vec3<f32>(_S299);
}

fn shade_studio_dielectric_0( _S315 : u32,  _S316 : u32,  _S317 : Out_0,  _S318 : vec2<f32>,  _S319 : vec2<f32>,  _S320 : vec2<f32>,  _S321 : vec3<f32>,  _S322 : f32,  _S323 : f32) -> vec4<f32>
{
    var cos_th_0 : f32;
    if(((max(abs(_S320.x), abs(_S320.y))) <= 9.99999986991104e+14f))
    {
        cos_th_0 = 1.0f / sqrt(1.0f + dot(_S320, _S320));
    }
    else
    {
        cos_th_0 = 0.0f;
    }
    var one_m_0 : f32 = 1.0f - cos_th_0;
    var one_m2_0 : f32 = one_m_0 * one_m_0;
    var _S324 : f32 = max(materials_0[_S315].surface_0.w, 1.0f);
    var f0_r_0 : f32 = (_S324 - 1.0f) / (_S324 + 1.0f);
    var f0_0 : f32 = f0_r_0 * f0_r_0;
    var f_d_0 : f32 = f0_0 + (1.0f - f0_0) * (one_m2_0 * one_m2_0 * one_m_0);
    var out_lin_0 : vec3<f32> = _S321 * vec3<f32>((1.0f - f_d_0)) + vec3<f32>(f_d_0) * eval_studio_0(_S315, _S316, _S317, _S318, _S319, _S320);
    var sa_0 : f32 = clamp(_S322 + (1.0f - _S322) * clamp(f_d_0, 0.0f, 1.0f), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S325 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S325) * _S325;
    }
    else
    {
        enc_0 = vec3<f32>(0.0f);
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S323 * sa_0)), vec3<f32>(0.0f), vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S326 : u32,  _S327 : u32,  _S328 : Out_0,  _S329 : vec2<f32>,  _S330 : vec2<f32>,  _S331 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S327].c0_0.w, 0.0f, 1.0f);
    var _S332 : vec4<u32> = materials_0[_S326].meta_1;
    var _S333 : bool;
    if((materials_0[_S326].meta_1.y) != u32(0))
    {
        _S333 = true;
    }
    else
    {
        _S333 = ((materials_0[_S326].depth_rim_0.z) <= 0.0f);
    }
    if(_S333)
    {
        _S333 = true;
    }
    else
    {
        _S333 = (op_0 <= 0.0f);
    }
    if(_S333)
    {
        _S333 = true;
    }
    else
    {
        if(((materials_0[_S326].rim_light_colour_0.w) <= 0.0f))
        {
            _S333 = ((materials_0[_S326].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S333 = false;
        }
    }
    if(_S333)
    {
        return vec4<f32>(0.0f);
    }
    var _S334 : vec4<f32> = instances_0[_S327].box_0;
    var _S335 : vec4<f32> = materials_0[_S326].depth_rim_0;
    var cov_0 : f32 = clamp(band_cover_0(- _S331, min(instances_0[_S327].box_0.z, instances_0[_S327].box_0.w), materials_0[_S326].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_0 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = (((_S332.x) & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S334.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S330;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S329;
    }
    else
    {
        d_dir_0 = _S328.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S335.w * 0.01745329238474369f;
    var _S336 : f32 = cos(rad_0);
    var _S337 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S336, _S337);
    var len_2 : f32 = abs(ref_size_0.x * _S336) + abs(ref_size_0.y * _S337);
    if((len_2 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_2);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_12 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S326].rim_light_colour_0, materials_0[_S326].rim_light_colour2_0, vec4<f32>(clamp(t_12 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S326].rim_light_colour2_0, materials_0[_S326].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S326].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_12 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_0 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S338 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S339 : Out_0 = Out_0( position_5, _S338.index_6, _S338.turned_5 );
    var _S340 : u32 = _S338.index_6;
    var _S341 : u32 = instances_0[_S340].meta_0.w;
    var _S342 : u32 = (_S341 >> (u32(8)));
    var _S343 : vec2<f32> = shape_pos_0(_S338.index_6, _S339);
    var _S344 : vec4<f32> = instances_0[_S340].box_0;
    var _S345 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S340].box_0.zw;
    var centre_8 : vec2<f32> = instances_0[_S340].box_0.xy + _S345;
    var _S346 : f32 = min(_S345.x, _S345.y);
    if(!(_S346 > 0.0f))
    {
        var _S347 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S347;
    }
    var r_true_0 : vec4<f32> = clamp(instances_0[_S340].radii_0, vec4<f32>(0.0f), vec4<f32>(_S346));
    var d_true_0 : f32;
    var _S348 : vec4<f32> = instances_0[_S340].c0_0;
    var _S349 : bool;
    if(((instances_0[_S340].c0_0.y) > 0.0f))
    {
        _S349 = ((_S348.z) > 0.0f);
    }
    else
    {
        _S349 = false;
    }
    var cover_5 : f32;
    if(_S349)
    {
        if((materials_0[_S342].meta_1.y) != u32(0))
        {
            d_true_0 = lens_outline_0(_S338.index_6, _S343);
            const _S350 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S351 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_6 : f32 = length(vec2<f32>(lens_outline_0(_S338.index_6, _S343 + _S350) - lens_outline_0(_S338.index_6, _S343 - _S350), lens_outline_0(_S338.index_6, _S343 + _S351) - lens_outline_0(_S338.index_6, _S343 - _S351)));
            if((n_6 > 0.0f))
            {
                cover_5 = d_true_0 / n_6;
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
            folded_outline_grad_0(_S343 - centre_8, centre_8, _S343, _S345, r_true_0, _S348, true, ((_S341 & (u32(32)))) != u32(0), &(d_true_0), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S352 : f32 = min(_S344.z, _S344.w);
        var _S353 : f32 = rounded_box_0(_S343 - centre_8, _S345, r_true_0);
        d_true_0 = _S353;
        cover_5 = clamp(span_over_0(min(- _S353, _S352 * 0.5f), 0.0f, _S352), 0.0f, 1.0f);
    }
    var cov_1 : f32 = cover_5 * clamp(_S348.w, 0.0f, 1.0f);
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S340].p0_0.x / 255.0f;
    var _S354 : f32 = materials_0[_S342].grade_0.w;
    if((_S354 > 0.0f))
    {
        _S349 = (materials_0[_S342].meta_1.y) == u32(0);
    }
    else
    {
        _S349 = false;
    }
    var surface_premul_0 : vec4<f32>;
    if(_S349)
    {
        var local_6 : vec2<f32> = _S343 - centre_8;
        var grad_rim_0 : vec2<f32> = vec2<f32>(0.0f);
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        if(((materials_0[_S342].optics_0.z) > 0.0f))
        {
            eval_material_rim_0(_S342, local_6, centre_8, _S343, _S345, _S346, r_true_0, _S348, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0));
        }
        var grad_normal_0 : vec2<f32> = grad_rim_0 + eval_dome_normal_0(materials_0[_S342].depth_rim_0.y, local_6, _S343.y, _S345, _S346, _S348);
        var _S355 : vec3<f32> = vec3<f32>(0.0f);
        var _S356 : vec3<f32> = vec3<f32>(1.0f);
        var base_lin_0 : vec3<f32> = mat_srgb_to_linear_0(clamp(materials_0[_S342].base_colour_0.xyz, _S355, _S356));
        var base_a_0 : f32 = clamp(materials_0[_S342].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32> = studio_diffuse_env_0(_S354);
        var body_a_0 : f32;
        var body_lin_0 : vec3<f32>;
        if(((_S341 & (u32(8)))) != u32(0))
        {
            var f_a_0 : f32 = (1.0f - clamp(materials_0[_S342].surface_0.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * mat_srgb_to_linear_0(clamp(materials_0[_S342].fallback_tail_0.xyz, _S355, _S356));
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_studio_dielectric_0(_S342, _S338.index_6, _S339, _S343, centre_8, grad_normal_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_1);
    }
    else
    {
        if(((_S341 & (u32(8)))) != u32(0))
        {
            surface_premul_0 = vec4<f32>(materials_0[_S342].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S342].base_colour_0;
        }
        var a_16 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_1;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_16), a_16);
    }
    var _S357 : vec4<f32> = eval_rim_light_0(_S342, _S338.index_6, _S339, _S343, centre_8, d_true_0);
    var _S358 : pixelOutput_4 = pixelOutput_4( _S357 + vec4<f32>((1.0f - _S357.w)) * surface_premul_0 );
    return _S358;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S359 : u32 = input_0.index_0;
    var _S360 : u32 = instances_0[_S359].meta_0.w;
    var _S361 : u32 = (_S360 >> (u32(8)));
    var p_9 : vec2<f32> = input_0.position_0.xy;
    var _S362 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S359].box_0.zw;
    var centre_9 : vec2<f32> = instances_0[_S359].box_0.xy + _S362;
    var _S363 : f32 = min(_S362.x, _S362.y);
    if(!(_S363 > 0.0f))
    {
        return 0.0f;
    }
    var d_12 : f32;
    if((materials_0[_S361].meta_1.y) != u32(0))
    {
        var _S364 : vec4<f32> = instances_0[_S359].c0_0;
        if(((instances_0[_S359].c0_0.y) > 0.0f))
        {
            d_12 = lens_outline_0(input_0.index_0, p_9);
            const _S365 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S366 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_7 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, p_9 + _S365) - lens_outline_0(input_0.index_0, p_9 - _S365), lens_outline_0(input_0.index_0, p_9 + _S366) - lens_outline_0(input_0.index_0, p_9 - _S366)));
            var _S367 : f32;
            if((n_7 > 0.0f))
            {
                _S367 = d_12 / n_7;
            }
            else
            {
                _S367 = d_12;
            }
            d_12 = _S367;
        }
        else
        {
            d_12 = rounded_box_0(p_9 - centre_9, _S362, instances_0[_S359].radii_0);
        }
        return clamp(0.5f - d_12, 0.0f, 1.0f) * _S364.w;
    }
    var local_7 : vec2<f32> = p_9 - centre_9;
    var r_true_1 : vec4<f32> = clamp(instances_0[_S359].radii_0, vec4<f32>(0.0f), vec4<f32>(_S363));
    var _S368 : vec4<f32> = instances_0[_S359].c0_0;
    var _S369 : bool;
    if(((instances_0[_S359].c0_0.y) > 0.0f))
    {
        _S369 = ((_S368.z) > 0.0f);
    }
    else
    {
        _S369 = false;
    }
    if(_S369)
    {
        var dummy_u_1 : vec2<f32>;
        var dummy_h_1 : f32;
        folded_outline_grad_0(local_7, centre_9, p_9, _S362, r_true_1, _S368, true, ((_S360 & (u32(32)))) != u32(0), &(d_12), &(dummy_u_1), &(dummy_h_1));
    }
    else
    {
        d_12 = rounded_box_0(local_7, _S362, r_true_1);
    }
    var cover_6 : f32 = clamp(0.5f - d_12, 0.0f, 1.0f) * clamp(_S368.w, 0.0f, 1.0f);
    var rim_a_1 : f32 = eval_rim_light_0(_S361, input_0.index_0, input_0, p_9, centre_9, d_12).w;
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
fn material_glass_punch_main( _S370 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S371 : Out_0 = Out_0( position_6, _S370.index_7, _S370.turned_6 );
    var _S372 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S371)) );
    return _S372;
}

fn eval_dome_disp_0( rb_0 : f32,  local_8 : vec2<f32>,  py_4 : f32,  half_size_11 : vec2<f32>,  rho0_2 : f32,  fold_info_10 : vec4<f32>) -> vec2<f32>
{
    var n_8 : vec2<f32>;
    var dm_1 : f32;
    var has_fold_t_1 : bool;
    var fold_num_1 : f32;
    var _S373 : bool;
    if(rb_0 == 0.0f)
    {
        _S373 = true;
    }
    else
    {
        var _S374 : bool = eval_dome_terms_0(local_8, py_4, half_size_11, rho0_2, fold_info_10, &(n_8), &(dm_1), &(has_fold_t_1), &(fold_num_1));
        _S373 = !_S374;
    }
    if(_S373)
    {
        return vec2<f32>(0.0f);
    }
    var s_11 : f32 = -2.0f * rb_0 * dm_1;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_11)) * n_8;
    if(has_fold_t_1)
    {
        _S373 = fold_num_1 != 0.0f;
    }
    else
    {
        _S373 = false;
    }
    if(_S373)
    {
        disp_dome_0[i32(1)] = disp_dome_0[i32(1)] + s_11 * rho0_2 * fold_num_1 / fold_info_10.z;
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

fn sample_material_backdrop_0( _S375 : u32,  _S376 : vec2<f32>,  _S377 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S375].meta_0.y + frame_0.lens_base_0);
    var _S378 : vec2<f32> = instances_0[_S375].p1_0.xy;
    var _S379 : vec2<f32> = instances_0[_S375].p1_0.zw;
    var _S380 : vec4<f32> = sample_page_0(slot_1, (_S376 - _S378) / _S379);
    var c_14 : vec4<f32>;
    if(((dot(_S377, _S377)) > 0.0f))
    {
        var s_12 : i32 = i32(1);
        c_14 = _S380;
        loop
        {
            if((s_12 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_15 : vec4<f32> = c_14 + sample_page_0(slot_1, (_S376 + _S377 * vec2<f32>((f32(s_12) / 7.0f)) - _S378) / _S379);
            s_12 = s_12 + i32(1);
            c_14 = c_15;
        }
        c_14 = c_14 / vec4<f32>(8.0f);
    }
    else
    {
        c_14 = _S380;
    }
    return c_14;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S381 : u32 = input_1.index_0;
    var _S382 : u32 = instances_0[_S381].meta_0.w;
    var _S383 : u32 = (_S382 >> (u32(8)));
    var p_10 : vec2<f32> = input_1.position_0.xy;
    var _S384 : vec4<f32> = instances_0[_S381].c0_0;
    var opacity_1 : f32 = instances_0[_S381].c0_0.w;
    var dither_1 : f32 = instances_0[_S381].p0_0.x;
    var _S385 : vec4<f32> = materials_0[_S383].grade_0;
    var vivid_1 : f32 = materials_0[_S383].grade_0.z;
    var _S386 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S381].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S381].box_0.xy + _S386;
    var _S387 : f32 = min(_S386.x, _S386.y);
    if(!(_S387 > 0.0f))
    {
        (*out_premul_0) = vec4<f32>(0.0f);
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S388 : vec4<u32> = materials_0[_S383].meta_1;
    var rim_active_1 : bool;
    var d_13 : f32;
    if((materials_0[_S383].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S383].optics_0.y;
        var band_1 : f32 = materials_0[_S383].optics_0.z;
        var scatter_1 : f32 = _S385.y;
        var rim_curve_1 : f32 = materials_0[_S383].optics_0.w;
        var _S389 : vec2<f32> = vec2<f32>(0.0f);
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
        var n_9 : f32;
        var g_5 : vec2<f32>;
        if(((_S384.y) > 0.0f))
        {
            var _S390 : f32 = lens_outline_0(input_1.index_0, p_10);
            const _S391 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S392 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_6 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, p_10 + _S391) - lens_outline_0(input_1.index_0, p_10 - _S391), lens_outline_0(input_1.index_0, p_10 + _S392) - lens_outline_0(input_1.index_0, p_10 - _S392));
            var n_10 : f32 = length(g_6);
            if((n_10 > 0.0f))
            {
                d_13 = _S390 / n_10;
            }
            else
            {
                d_13 = _S390;
            }
            n_9 = n_10;
            g_5 = g_6;
        }
        else
        {
            var _S393 : vec4<f32> = instances_0[_S381].radii_0;
            var d_14 : f32 = rounded_box_0(p_10 - centre_10, _S386, instances_0[_S381].radii_0);
            var _S394 : bool;
            if(rim_active_1)
            {
                _S394 = ((- d_14) < band_1);
            }
            else
            {
                _S394 = false;
            }
            if(_S394)
            {
                const _S395 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S396 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_7 : vec2<f32> = vec2<f32>(rounded_box_0(p_10 + _S395 - centre_10, _S386, _S393) - rounded_box_0(p_10 - _S395 - centre_10, _S386, _S393), rounded_box_0(p_10 + _S396 - centre_10, _S386, _S393) - rounded_box_0(p_10 - _S396 - centre_10, _S386, _S393));
                d_13 = length(g_7);
                g_5 = g_7;
            }
            else
            {
                d_13 = 0.0f;
                g_5 = _S389;
            }
            var _S397 : f32 = d_13;
            d_13 = d_14;
            n_9 = _S397;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_13) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        var q_8 : vec2<f32>;
        var smear_1 : vec2<f32>;
        if(rim_active_1)
        {
            var k_9 : f32 = clamp(1.0f - - d_13 / band_1, 0.0f, 1.0f);
            if((n_9 > 0.0f))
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
                    var local_9 : vec2<f32> = p_10 - centre_10;
                    var _S398 : f32 = local_9.x;
                    var r_corner_1 : f32;
                    if((_S398 < 0.0f))
                    {
                        if(((local_9.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S381].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S381].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_9.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S381].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S381].radii_0.z;
                        }
                    }
                    var _S399 : vec2<f32> = max(_S386 - vec2<f32>(min(r_corner_1, _S387)), _S389);
                    var _S400 : f32 = _S399.x;
                    var _S401 : f32 = _S399.y;
                    var edge_pos_1 : f32;
                    if((_S400 >= _S401))
                    {
                        if((_S400 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S398)) < _S400);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S398) / max(_S400, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S401 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_9.y)) < _S401);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_9.y) / max(_S401, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_3 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S402 : f32 = k_9 * k_9;
                    var _S403 : vec2<f32> = (vec2<f32>(0) - g_5) / vec2<f32>(n_9) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_9, _S402, 0.5f * rim_curve_1) * taper_3));
                    q_8 = p_10 + g_5 / vec2<f32>(n_9) * vec2<f32>(reach_1) * vec2<f32>((mix(_S402, _S402 * k_9, rim_curve_1) * taper_3));
                    smear_1 = _S403;
                }
                else
                {
                    var _S404 : vec2<f32> = vec2<f32>(k_9);
                    var _S405 : vec2<f32> = (vec2<f32>(0) - g_5) / vec2<f32>(n_9) * vec2<f32>(scatter_1) * _S404;
                    q_8 = p_10 + g_5 / vec2<f32>(n_9) * vec2<f32>(reach_1) * _S404 * _S404;
                    smear_1 = _S405;
                }
            }
            else
            {
                q_8 = p_10;
                smear_1 = _S389;
            }
        }
        else
        {
            q_8 = p_10;
            smear_1 = _S389;
        }
        var c_16 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_8, smear_1).xyz;
        var _S406 : vec3<f32> = vec3<f32>(dot(c_16, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_17 : vec3<f32> = mix(clamp(_S406 + (c_16 - _S406) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S383].tint_0.xyz, vec3<f32>(materials_0[_S383].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(p_10) - 0.5f) * dither_1 / 255.0f));
        var coverage_1 : f32 = clamp(0.5f - d_13, 0.0f, 1.0f) * opacity_1;
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_17 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_10 : vec2<f32> = p_10 - centre_10;
    var _S407 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S381].radii_0, _S407, vec4<f32>(_S387));
    var d_15 : f32;
    if(((_S384.y) > 0.0f))
    {
        rim_active_1 = ((_S384.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(local_10, centre_10, p_10, _S386, r_true_2, _S384, true, ((_S382 & (u32(32)))) != u32(0), &(d_15), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_15 = rounded_box_0(local_10, _S386, r_true_2);
    }
    var _S408 : f32 = _S385.w;
    var has_studio_0 : bool = (_S408 > 0.0f);
    var _S409 : vec2<f32> = vec2<f32>(0.0f);
    var grad_rim_1 : vec2<f32> = _S409;
    var disp_rim_0 : vec2<f32> = _S409;
    var smear_2 : vec2<f32> = _S409;
    var _S410 : f32 = materials_0[_S383].optics_0.y;
    if(_S410 != 0.0f)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = ((_S385.y) > 0.0f);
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
        eval_material_rim_0(_S383, local_10, centre_10, p_10, _S386, _S387, r_true_2, _S384, &(grad_rim_1), &(disp_rim_0), &(smear_2));
    }
    var _S411 : f32 = p_10.y;
    var cover_7 : f32 = clamp(0.5f - d_15, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    var _S412 : vec4<f32> = sample_material_backdrop_0(input_1.index_0, p_10 + vec2<f32>(_S410) * disp_rim_0 + eval_dome_disp_0((bitcast<f32>((_S388.z))), local_10, _S411, _S386, _S387, _S384), smear_2);
    var tra_0 : f32 = clamp(_S412.w, 0.0f, 1.0f);
    var tint_1 : vec4<f32> = clamp(materials_0[_S383].tint_0, _S407, vec4<f32>(1.0f));
    var ta_0 : f32 = tint_1.w;
    var is_exact_0 : bool = (((_S388.x) & (u32(1)))) != u32(0);
    var _S413 : vec4<f32> = materials_0[_S383].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(materials_0[_S383].surface_0.z, 0.0f, 1.0f)) * clamp(materials_0[_S383].base_colour_0.w, 0.0f, 1.0f);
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
        var _S414 : vec3<f32> = vec3<f32>(0.0f);
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S415 : vec3<f32> = vec3<f32>(tra_0);
            var _S416 : vec3<f32> = vec3<f32>(1.0f);
            var st_0 : vec3<f32> = clamp(_S412.xyz / _S415, _S414, _S416);
            var _S417 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S417 + (st_0 - _S417) * vec3<f32>((1.0f + vivid_1)), _S414, _S416) * _S415;
        }
        else
        {
            srgb_0 = _S414;
        }
        var _S418 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S418, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S418) + vec3<f32>((noise_1 * tra_1)), _S414, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
    }
    else
    {
        if(is_exact_0)
        {
            var _S419 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S420 : vec3<f32> = vec3<f32>(tra_0);
                var _S421 : vec3<f32> = vec3<f32>(1.0f);
                var st_1 : vec3<f32> = clamp(_S412.xyz / _S420, _S419, _S421);
                var _S422 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S422 + (st_1 - _S422) * vec3<f32>((1.0f + vivid_1)), _S419, _S421) * _S420;
            }
            else
            {
                srgb_0 = _S419;
            }
            var _S423 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S423);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S423, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S424 : vec3<f32> = vec3<f32>(tra_2);
                srgb_0 = mat_srgb_to_linear_0(srgb_1 / _S424) * _S424;
            }
            else
            {
                srgb_0 = _S419;
            }
            d_13 = tra_2;
        }
        else
        {
            var _S425 : vec3<f32> = vec3<f32>(0.0f);
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S426 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = _S412.xyz / _S426;
                var _S427 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S427 + (st_2 - _S427) * vec3<f32>((1.0f + vivid_1)), _S425) * _S426;
            }
            else
            {
                srgb_0 = _S425;
            }
            var _S428 : f32 = 1.0f - ta_0;
            var _S429 : f32 = clamp(ta_0 + tra_0 * _S428, 0.0f, 1.0f);
            srgb_0 = mat_srgb_to_linear_0(tint_1.xyz) * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S428);
            d_13 = _S429;
        }
        var diff_env_1 : vec3<f32>;
        if(has_studio_0)
        {
            diff_env_1 = studio_diffuse_env_0(_S408);
        }
        else
        {
            diff_env_1 = vec3<f32>(1.0f);
        }
        if((f_a_1 > 0.0f))
        {
            diff_env_1 = mat_srgb_to_linear_0(clamp(_S413.xyz, vec3<f32>(0.0f), vec3<f32>(1.0f))) * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            diff_env_1 = vec3<f32>(0.0f);
        }
        var _S430 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = diff_env_1 + vec3<f32>(_S430) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S430 * d_13, 0.0f, 1.0f);
        if(has_studio_0)
        {
            surface_premul_1 = shade_studio_dielectric_0(_S383, input_1.index_0, input_1, p_10, centre_10, grad_rim_1 + eval_dome_normal_0(materials_0[_S383].depth_rim_0.y, local_10, _S411, _S386, _S387, _S384), body_lin_1, body_a_1, noise_1) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S431 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S431) * _S431;
            }
            else
            {
                enc_1 = vec3<f32>(0.0f);
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_1 * body_a_1)), vec3<f32>(0.0f), vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S432 : vec4<f32> = eval_rim_light_0(_S383, input_1.index_0, input_1, p_10, centre_10, d_15);
    var _S433 : f32 = _S432.w;
    (*out_premul_0) = _S432 + vec4<f32>((1.0f - _S433)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S433 - cover_7 * _S433;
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
fn material_glass_main( _S434 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S435 : Out_0 = Out_0( position_7, _S434.index_8, _S434.turned_7 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S435, &(premul_0), &(cover_8));
    var _S436 : pixelOutput_6 = pixelOutput_6( premul_0 );
    return _S436;
}
