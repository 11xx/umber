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
        var _S92 : f32 = max(_S90, q_3.y);
        if((_S92 > 9.9999998430674944e+17f))
        {
            var unit_scale_0 : vec2<f32> = q_3 / vec2<f32>(_S92);
            var len_0 : f32 = length(unit_scale_0);
            (*out_d_0) = _S92 * len_0 - r_2;
            (*out_g_0) = s_4 * (unit_scale_0 / vec2<f32>(len_0));
        }
        else
        {
            var len_1 : f32 = length(q_3);
            (*out_d_0) = len_1 - r_2;
            var _S93 : vec2<f32>;
            if((len_1 > 1.00000001168609742e-07f))
            {
                _S93 = s_4 * (q_3 / vec2<f32>(len_1));
            }
            else
            {
                _S93 = s_4 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_0) = _S93;
        }
    }
    else
    {
        var _S94 : f32 = q_3.y;
        if((_S90 > _S94))
        {
            (*out_d_0) = _S90 - r_2;
            (*out_g_0) = vec2<f32>(r_1, 0.0f);
        }
        else
        {
            if((_S94 > _S90))
            {
                (*out_d_0) = _S94 - r_2;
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
    var _S95 : f32 = fold_info_0.z;
    var _S96 : bool;
    if(((max(max(abs(y_1), abs(fold_info_0.x)), max(fold_info_0.y, _S95))) < 9.99999961690316245e+35f))
    {
        _S96 = (_S95 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S96 = false;
    }
    return _S96;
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
    var _S97 : f32 = a_8.x;
    var _S98 : bool;
    if((_S97 > 0.0f))
    {
        _S98 = true;
    }
    else
    {
        if(_S97 == 0.0f)
        {
            _S98 = ((a_8.y) > 0.0f);
        }
        else
        {
            _S98 = false;
        }
    }
    return _S98;
}

fn dd_two_prod_0( a_9 : f32,  b_5 : f32) -> vec2<f32>
{
    var p_2 : f32 = a_9 * b_5;
    return vec2<f32>(p_2, fma(a_9, b_5, - p_2));
}

fn dd_mul_0( a_10 : vec2<f32>,  b_6 : vec2<f32>) -> vec2<f32>
{
    var _S99 : f32 = a_10.x;
    var _S100 : f32 = b_6.x;
    var p_3 : vec2<f32> = dd_two_prod_0(_S99, _S100);
    return dd_quick_two_sum_0(p_3.x, p_3.y + fma(_S99, b_6.y, a_10.y * _S100));
}

fn dd_div_0( a_11 : vec2<f32>,  b_7 : vec2<f32>) -> vec2<f32>
{
    var _S101 : f32 = b_7.x;
    var q1_0 : f32 = a_11.x / _S101;
    var r_3 : vec2<f32> = dd_sub_0(a_11, dd_mul_0(dd_from_0(q1_0), b_7));
    var q2_0 : f32 = r_3.x / _S101;
    return dd_add_0(dd_quick_two_sum_0(q1_0, q2_0), dd_from_0(dd_sub_0(r_3, dd_mul_0(dd_from_0(q2_0), b_7)).x / _S101));
}

fn dd_fold_eval_0( y_2 : f32,  fold_info_1 : vec4<f32>,  out_w_0 : ptr<function, vec2<f32>>,  out_w1_0 : ptr<function, vec2<f32>>,  out_omt2_0 : ptr<function, vec2<f32>>,  out_abs_t_0 : ptr<function, f32>,  out_sgn_0 : ptr<function, f32>) -> bool
{
    var _S102 : vec2<f32> = vec2<f32>(0.0f);
    (*out_w_0) = _S102;
    (*out_w1_0) = _S102;
    (*out_omt2_0) = _S102;
    (*out_abs_t_0) = 0.0f;
    (*out_sgn_0) = 1.0f;
    var df_0 : vec2<f32> = dd_sub_0(dd_from_0(y_2), dd_from_0(fold_info_1.x));
    var _S103 : f32 = df_0.x;
    var neg_0 : bool;
    if((_S103 < 0.0f))
    {
        neg_0 = true;
    }
    else
    {
        if(_S103 == 0.0f)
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
        adf_0 = vec2<f32>(- _S103, - df_0.y);
    }
    else
    {
        adf_0 = df_0;
    }
    var _S104 : f32 = fold_info_1.z;
    var _S105 : vec2<f32> = dd_from_0(_S104);
    var rem_0 : vec2<f32> = dd_sub_0(_S105, adf_0);
    if(!dd_gt_zero_0(rem_0))
    {
        return false;
    }
    var om_t_0 : vec2<f32> = dd_div_0(rem_0, _S105);
    var _S106 : vec2<f32> = dd_mul_0(om_t_0, dd_sub_0(dd_from_0(2.0f), om_t_0));
    (*out_omt2_0) = _S106;
    var _S107 : vec2<f32> = dd_mul_0(dd_from_0(fold_info_1.y), _S106);
    (*out_w1_0) = _S107;
    (*out_w_0) = dd_mul_0(_S107, (*out_omt2_0));
    (*out_abs_t_0) = clamp(adf_0.x / _S104, 0.0f, 1.0f);
    var _S108 : f32;
    if(neg_0)
    {
        _S108 = -1.0f;
    }
    else
    {
        _S108 = 1.0f;
    }
    (*out_sgn_0) = _S108;
    return true;
}

fn folded_peak_s_dd_0( span_0 : f32,  waist_0 : f32) -> vec2<f32>
{
    const s_max_0 : vec2<f32> = vec2<f32>(0.42264974117279053f, -1.03624167024918279e-08f);
    const g_max_0 : vec2<f32> = vec2<f32>(0.38490018248558044f, -3.02582980893362219e-09f);
    var _S109 : bool;
    if(((max(span_0, waist_0)) < 9.99999961690316245e+35f))
    {
        _S109 = ((min(span_0, waist_0)) >= 1.00000000317107685e-30f);
    }
    else
    {
        _S109 = false;
    }
    var i_0 : i32;
    if(!_S109)
    {
        var target_0 : f32 = 0.25f * span_0 / waist_0;
        if((target_0 > 0.0f))
        {
            _S109 = (target_0 < 0.38490018248558044f);
        }
        else
        {
            _S109 = false;
        }
        if(!_S109)
        {
            return dd_from_0(0.0f);
        }
        var _S110 : f32 = min(1.125f * target_0, 0.42264974117279053f);
        var lo_2 : f32 = 0.5f * target_0;
        var hi_2 : f32 = _S110;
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
        _S109 = true;
    }
    else
    {
        _S109 = !dd_gt_zero_0(dd_sub_0(g_max_0, target_1));
    }
    if(_S109)
    {
        return dd_from_0(0.0f);
    }
    var _S111 : vec2<f32> = vec2<f32>(0.5f);
    var _S112 : vec2<f32> = _S111 * target_1;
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
    var lo_3 : vec2<f32> = _S112;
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
        var mid_1 : vec2<f32> = _S111 * dd_add_0(lo_3, hi_4);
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
    return _S111 * dd_add_0(lo_3, hi_4);
}

fn folded_build_crit_0( p_4 : vec2<f32>,  lo_4 : f32,  hi_5 : f32,  centre_2 : vec2<f32>,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  fold_info_2 : vec4<f32>,  crit_0 : ptr<function, array<f32, i32(21)>>)
{
    var _S113 : f32 = half_size_2.x;
    var _S114 : f32 = half_size_2.y;
    var r_4 : vec4<f32> = clamp(radii_3, vec4<f32>(0.0f), vec4<f32>(min(_S113, _S114)));
    var _S115 : f32 = fold_info_2.z;
    var _S116 : f32 = fold_info_2.y;
    var s_peak_0 : vec2<f32> = folded_peak_s_dd_0(_S115, _S116);
    var _S117 : bool;
    if((_S116 > _S113))
    {
        _S117 = (_S113 >= 0.0f);
    }
    else
    {
        _S117 = false;
    }
    var s_width_0 : f32;
    if(_S117)
    {
        var u_0 : f32 = sqrt(_S113 / _S116);
        s_width_0 = u_0 / (1.0f + sqrt(max(1.0f - u_0, 0.0f)));
    }
    else
    {
        s_width_0 = 0.0f;
    }
    var rem_x_0 : f32 = _S113 - abs(p_4.x - centre_2.x);
    if((rem_x_0 > 0.0f))
    {
        _S117 = (rem_x_0 < _S116);
    }
    else
    {
        _S117 = false;
    }
    var s_dx0_0 : f32;
    if(_S117)
    {
        var u_1 : f32 = sqrt(rem_x_0 / _S116);
        s_dx0_0 = u_1 / (1.0f + sqrt(max(1.0f - u_1, 0.0f)));
    }
    else
    {
        s_dx0_0 = 0.0f;
    }
    var _S118 : f32 = fold_info_2.x;
    var edge_lo_f_0 : f32 = _S118 - _S115;
    var edge_hi_f_0 : f32 = _S118 + _S115;
    var _S119 : f32 = _S115 * s_peak_0.x;
    var _S120 : f32 = edge_lo_f_0 + _S119;
    var _S121 : f32 = edge_hi_f_0 - _S119;
    var _S122 : f32 = _S115 * s_width_0;
    var _S123 : f32 = edge_lo_f_0 + _S122;
    var _S124 : f32 = edge_hi_f_0 - _S122;
    var _S125 : f32 = _S115 * s_dx0_0;
    var _S126 : f32 = edge_lo_f_0 + _S125;
    var _S127 : f32 = edge_hi_f_0 - _S125;
    if(((max(abs(_S118), _S115)) < 9.99999961690316245e+35f))
    {
        _S117 = (_S115 >= 1.00000000317107685e-30f);
    }
    else
    {
        _S117 = false;
    }
    var edge_lo_f_1 : f32;
    var edge_hi_f_1 : f32;
    var peak_lo_0 : f32;
    var peak_hi_0 : f32;
    var width_lo_0 : f32;
    var width_hi_0 : f32;
    var dx0_lo_0 : f32;
    var dx0_hi_0 : f32;
    if(_S117)
    {
        var _S128 : vec2<f32> = dd_from_0(_S118);
        var _S129 : vec2<f32> = dd_from_0(_S115);
        var edge_lo_0 : vec2<f32> = dd_sub_0(_S128, _S129);
        var edge_hi_0 : vec2<f32> = dd_add_0(_S128, _S129);
        var d_peak_0 : vec2<f32> = dd_mul_0(_S129, s_peak_0);
        var d_width_0 : vec2<f32> = dd_mul_0(_S129, dd_from_0(s_width_0));
        var d_dx0_0 : vec2<f32> = dd_mul_0(_S129, dd_from_0(s_dx0_0));
        var _S130 : f32 = edge_hi_0.x;
        var _S131 : f32 = dd_add_0(edge_lo_0, d_peak_0).x;
        var _S132 : f32 = dd_sub_0(edge_hi_0, d_peak_0).x;
        var _S133 : f32 = dd_add_0(edge_lo_0, d_width_0).x;
        var _S134 : f32 = dd_sub_0(edge_hi_0, d_width_0).x;
        var _S135 : f32 = dd_add_0(edge_lo_0, d_dx0_0).x;
        var _S136 : f32 = dd_sub_0(edge_hi_0, d_dx0_0).x;
        edge_lo_f_1 = edge_lo_0.x;
        edge_hi_f_1 = _S130;
        peak_lo_0 = _S131;
        peak_hi_0 = _S132;
        width_lo_0 = _S133;
        width_hi_0 = _S134;
        dx0_lo_0 = _S135;
        dx0_hi_0 = _S136;
    }
    else
    {
        edge_lo_f_1 = edge_lo_f_0;
        edge_hi_f_1 = edge_hi_f_0;
        peak_lo_0 = _S120;
        peak_hi_0 = _S121;
        width_lo_0 = _S123;
        width_hi_0 = _S124;
        dx0_lo_0 = _S126;
        dx0_hi_0 = _S127;
    }
    var sh_y_0 : f32;
    if((_S114 > _S113))
    {
        sh_y_0 = _S114 - _S113;
    }
    else
    {
        sh_y_0 = 0.0f;
    }
    (*crit_0)[i32(0)] = p_4.y;
    var _S137 : f32 = centre_2.y;
    (*crit_0)[i32(1)] = _S137;
    (*crit_0)[i32(2)] = _S137 - sh_y_0;
    (*crit_0)[i32(3)] = _S137 + sh_y_0;
    (*crit_0)[i32(4)] = _S118;
    (*crit_0)[i32(5)] = edge_lo_f_1;
    (*crit_0)[i32(6)] = edge_hi_f_1;
    var _S138 : f32 = _S115 * 0.57735025882720947f;
    (*crit_0)[i32(7)] = _S118 - _S138;
    (*crit_0)[i32(8)] = _S118 + _S138;
    (*crit_0)[i32(9)] = peak_lo_0;
    (*crit_0)[i32(10)] = peak_hi_0;
    (*crit_0)[i32(11)] = width_lo_0;
    (*crit_0)[i32(12)] = width_hi_0;
    (*crit_0)[i32(13)] = dx0_lo_0;
    (*crit_0)[i32(14)] = dx0_hi_0;
    (*crit_0)[i32(15)] = _S137 - (_S114 - r_4.x);
    (*crit_0)[i32(16)] = _S137 - (_S114 - r_4.y);
    (*crit_0)[i32(17)] = _S137 + (_S114 - r_4.z);
    (*crit_0)[i32(18)] = _S137 + (_S114 - r_4.w);
    (*crit_0)[i32(19)] = lo_4;
    (*crit_0)[i32(20)] = hi_5;
    return;
}

fn dd_ge_zero_0( a_12 : vec2<f32>) -> bool
{
    var _S139 : f32 = a_12.x;
    var _S140 : bool;
    if((_S139 > 0.0f))
    {
        _S140 = true;
    }
    else
    {
        if(_S139 == 0.0f)
        {
            _S140 = ((a_12.y) >= 0.0f);
        }
        else
        {
            _S140 = false;
        }
    }
    return _S140;
}

fn folded_side_ext_dd_0( ay_dd_0 : vec2<f32>,  half_x_0 : f32,  half_y_0 : f32,  r_s_0 : f32,  w_dd_0 : vec2<f32>) -> f32
{
    var _S141 : vec2<f32> = dd_from_0(r_s_0);
    var qy_dd_0 : vec2<f32> = dd_sub_0(ay_dd_0, dd_sub_0(dd_from_0(half_y_0), _S141));
    if(!dd_gt_zero_0(qy_dd_0))
    {
        var slack_0 : vec2<f32> = dd_sub_0(dd_from_0(half_x_0), w_dd_0);
        var _S142 : f32;
        if(dd_ge_zero_0(slack_0))
        {
            _S142 = max(slack_0.x, 0.0f);
        }
        else
        {
            _S142 = -1.0f;
        }
        return _S142;
    }
    var rw_dd_0 : vec2<f32> = dd_sub_0(_S141, w_dd_0);
    var slack_1 : vec2<f32> = dd_sub_0(rw_dd_0, qy_dd_0);
    if(!dd_ge_zero_0(slack_1))
    {
        return -1.0f;
    }
    return half_x_0 - r_s_0 + sqrt(max(slack_1.x, 0.0f) * max(dd_add_0(rw_dd_0, qy_dd_0).x, 0.0f));
}

fn folded_row_dist_0( px_0 : f32,  py_0 : f32,  y_3 : f32,  centre_3 : vec2<f32>,  half_size_3 : vec2<f32>,  radii_4 : vec4<f32>,  fold_info_3 : vec4<f32>) -> f32
{
    var _S143 : f32 = half_size_3.x;
    var _S144 : f32 = half_size_3.y;
    var _S145 : f32 = min(_S143, _S144);
    var use_dd_0 : bool;
    if(dd_fold_safe_0(y_3, fold_info_3))
    {
        use_dd_0 = ((max(max(abs(centre_3.y), _S144), _S143)) <= 9.99999986991104e+14f);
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
        var _S146 : bool = dd_fold_eval_0(y_3, fold_info_3, &(w_dd_1), &(dummy_w1_0), &(dummy_omt2_0), &(dummy_abs_t_0), &(dummy_sgn_0));
        var ly_dd_0 : vec2<f32> = dd_sub_0(dd_from_0(y_3), dd_from_0(centre_3.y));
        var _S147 : f32 = ly_dd_0.x;
        var neg_ly_0 : bool;
        if((_S147 < 0.0f))
        {
            neg_ly_0 = true;
        }
        else
        {
            if(_S147 == 0.0f)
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
            ay_dd_1 = vec2<f32>(- _S147, - ly_dd_0.y);
        }
        else
        {
            ay_dd_1 = ly_dd_0;
        }
        if(!dd_ge_zero_0(dd_sub_0(dd_sub_0(dd_from_0(_S144), ay_dd_1), w_dd_1)))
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
        var r_l_0 : f32 = clamp(dx_0, 0.0f, _S145);
        if(neg_ly_0)
        {
            dx_0 = radii_4.y;
        }
        else
        {
            dx_0 = radii_4.z;
        }
        var _S148 : f32 = folded_side_ext_dd_0(ay_dd_1, _S143, _S144, clamp(dx_0, 0.0f, _S145), w_dd_1);
        ext_l_0 = folded_side_ext_dd_0(ay_dd_1, _S143, _S144, r_l_0, w_dd_1);
        ext_r_0 = _S148;
    }
    else
    {
        var df_1 : f32 = y_3 - fold_info_3.x;
        var _S149 : f32 = fold_info_3.z;
        if(((abs(df_1)) < _S149))
        {
            var dt_0 : f32 = df_1 / _S149;
            var omt2_0 : f32 = 1.0f - dt_0 * dt_0;
            dx_0 = fold_info_3.y * omt2_0 * omt2_0;
        }
        else
        {
            dx_0 = 0.0f;
        }
        var ly_0 : f32 = y_3 - centre_3.y;
        var ay_0 : f32 = abs(ly_0);
        if((ay_0 > (_S144 - dx_0)))
        {
            return 1.0e+09f;
        }
        var _S150 : bool = (ly_0 < 0.0f);
        if(_S150)
        {
            ext_l_0 = radii_4.x;
        }
        else
        {
            ext_l_0 = radii_4.w;
        }
        var r_l_1 : f32 = clamp(ext_l_0, 0.0f, _S145);
        if(_S150)
        {
            ext_l_0 = radii_4.y;
        }
        else
        {
            ext_l_0 = radii_4.z;
        }
        var r_r_0 : f32 = clamp(ext_l_0, 0.0f, _S145);
        var _S151 : f32 = _S144 - r_l_1;
        if((ay_0 <= _S151))
        {
            if((_S143 >= dx_0))
            {
                ext_l_0 = _S143 - dx_0;
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        else
        {
            var qy_0 : f32 = ay_0 - _S151;
            var rw_0 : f32 = r_l_1 - dx_0;
            if((rw_0 >= qy_0))
            {
                ext_l_0 = _S143 - r_l_1 + sqrt(max((rw_0 - qy_0) * (rw_0 + qy_0), 0.0f));
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        var _S152 : f32 = _S144 - r_r_0;
        if((ay_0 <= _S152))
        {
            if((_S143 >= dx_0))
            {
                ext_r_0 = _S143 - dx_0;
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
        else
        {
            var qy_1 : f32 = ay_0 - _S152;
            var rw_1 : f32 = r_r_0 - dx_0;
            if((rw_1 >= qy_1))
            {
                ext_r_0 = _S143 - r_r_0 + sqrt(max((rw_1 - qy_1) * (rw_1 + qy_1), 0.0f));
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
        var _S153 : f32 = - ext_l_0;
        if((lx_0 < _S153))
        {
            dx_0 = _S153 - lx_0;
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
    var _S154 : f32 = b_8 - a_13;
    if((_S154 <= 9.99999997475242708e-07f))
    {
        return min(fa_0, fb_0);
    }
    var _S155 : f32 = 0.6180340051651001f * _S154;
    var c_3 : f32 = b_8 - _S155;
    var d_7 : f32 = a_13 + _S155;
    var fc_0 : f32 = folded_row_dist_0(px_1, py_1, c_3, centre_4, half_size_4, radii_5, fold_info_4);
    var fd_0 : f32 = folded_row_dist_0(px_1, py_1, d_7, centre_4, half_size_4, radii_5, fold_info_4);
    var _S156 : f32 = min(min(fa_0, fb_0), min(fc_0, fd_0));
    var fc_1 : f32 = fc_0;
    var fd_1 : f32 = fd_0;
    var _S157 : f32 = fa_0;
    var _S158 : f32 = fb_0;
    var d_8 : f32 = d_7;
    var c_4 : f32 = c_3;
    var _S159 : f32 = a_13;
    var _S160 : f32 = b_8;
    var best_0 : f32 = _S156;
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
            var _S161 : bool;
            if(go_left_0)
            {
                _S161 = (_S157 < _S158);
            }
            else
            {
                _S161 = false;
            }
            go_left_0 = _S161;
        }
        var y_next_0 : f32;
        var fc_2 : f32;
        if(go_left_0)
        {
            var c_5 : f32 = d_8 - 0.6180340051651001f * (d_8 - _S159);
            var _S162 : f32 = d_8;
            y_next_0 = c_5;
            fc_2 = fc_1;
            _S158 = fd_1;
            d_8 = c_4;
            c_4 = c_5;
            _S160 = _S162;
        }
        else
        {
            var d_9 : f32 = c_4 + 0.6180340051651001f * (_S160 - c_4);
            var _S163 : f32 = d_8;
            var _S164 : f32 = c_4;
            y_next_0 = d_9;
            fc_2 = fd_1;
            _S157 = fc_1;
            d_8 = d_9;
            c_4 = _S163;
            _S159 = _S164;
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
        var _S165 : f32 = min(best_0, f_next_0);
        var _S166 : i32 = it_0 + i32(1);
        best_0 = _S165;
        it_0 = _S166;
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
        var _S167 : bool = side_0 == i32(0);
        var ya_0 : f32;
        if(_S167)
        {
            ya_0 = left_y_0;
        }
        else
        {
            ya_0 = best_y_0;
        }
        var yb_0 : f32;
        if(_S167)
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
            if(_S167)
            {
                y_end_0 = left_y_0;
            }
            else
            {
                y_end_0 = right_y_0;
            }
            var _S168 : f32 = p_5.x;
            var _S169 : f32 = p_5.y;
            var f_end_0 : f32 = folded_row_dist_0(_S168, _S169, y_end_0, centre_5, half_size_5, radii_6, fold_info_5);
            var fa_1 : f32;
            if(_S167)
            {
                fa_1 = f_end_0;
            }
            else
            {
                fa_1 = best_d_0;
            }
            var fb_1 : f32;
            if(_S167)
            {
                fb_1 = best_d_0;
            }
            else
            {
                fb_1 = f_end_0;
            }
            best_1 = min(best_1, folded_refine_bracket_0(ya_0, yb_0, fa_1, fb_1, _S168, _S169, centre_5, half_size_5, radii_6, fold_info_5));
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
    var _S170 : bool;
    var _S171 : bool;
    var bd_0 : f32;
    var ly_1 : f32;
    var ry_0 : f32;
    var _S172 : f32 = centre_6.y;
    var _S173 : f32 = half_size_6.y;
    var _S174 : f32 = p_6.y;
    var _S175 : f32 = max(_S172 - _S173, _S174 - 0.5f);
    var _S176 : f32 = min(_S172 + _S173, _S174 + 0.5f);
    if((_S176 < _S175))
    {
        return 1.0e+09f;
    }
    var crit_1 : array<f32, i32(21)>;
    folded_build_crit_0(p_6, _S175, _S176, centre_6, half_size_6, radii_7, fold_info_6, &(crit_1));
    var best_lo_d_1 : f32 = 1.0e+09f;
    var best_hi_d_1 : f32 = 1.0e+09f;
    var best_lo_y_1 : f32 = _S175;
    var best_hi_y_1 : f32 = _S176;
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
            y_4 = _S175 + (_S176 - _S175) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S175))
        {
            run_s_0 = (y_4 <= _S176);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            var d_10 : f32 = folded_row_dist_0(p_6.x, _S174, y_4, centre_6, half_size_6, radii_7, fold_info_6);
            var _S177 : f32 = fold_info_6.x;
            if((y_4 <= _S177))
            {
                _S170 = (d_10 < best_lo_d_1);
            }
            else
            {
                _S170 = false;
            }
            if(_S170)
            {
                best_lo_d_0 = d_10;
                best_lo_y_0 = y_4;
            }
            else
            {
                best_lo_d_0 = best_lo_d_1;
                best_lo_y_0 = best_lo_y_1;
            }
            if((y_4 >= _S177))
            {
                _S171 = (d_10 < best_hi_d_1);
            }
            else
            {
                _S171 = false;
            }
            if(_S171)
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
    var _S178 : f32 = min(best_lo_d_1, best_hi_d_1);
    var _S179 : f32 = fold_info_6.z;
    if((_S179 < 1.00000000362749373e-15f))
    {
        run_s_0 = (_S173 > _S179);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((abs(_S174 - fold_info_6.x)) < _S179);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) >= _S175);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) <= _S176);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        var _S180 : f32 = fold_info_6.x;
        var dx_1 : f32 = folded_row_dist_0(p_6.x, _S180, _S180, centre_6, half_size_6, radii_7, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_1 < 1.0e+08f))
        {
            best_lo_d_0 = min(_S178, length(vec2<f32>(dx_1, _S179 - abs(_S174 - _S180))));
        }
        else
        {
            best_lo_d_0 = _S178;
        }
    }
    else
    {
        best_lo_d_0 = _S178;
    }
    best_lo_y_0 = _S175;
    best_hi_d_0 = _S176;
    best_hi_y_0 = _S175;
    var right_hi_0 : f32 = _S176;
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
            y_4 = _S175 + (_S176 - _S175) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S175))
        {
            run_s_0 = (y_4 <= _S176);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            if((y_4 < best_lo_y_1))
            {
                _S170 = (y_4 > best_lo_y_0);
            }
            else
            {
                _S170 = false;
            }
            if(_S170)
            {
                bd_0 = y_4;
            }
            else
            {
                bd_0 = best_lo_y_0;
            }
            if((y_4 > best_lo_y_1))
            {
                _S171 = (y_4 < best_hi_d_0);
            }
            else
            {
                _S171 = false;
            }
            if(_S171)
            {
                ly_1 = y_4;
            }
            else
            {
                ly_1 = best_hi_d_0;
            }
            var _S181 : bool;
            if((y_4 < best_hi_y_1))
            {
                _S181 = (y_4 > best_hi_y_0);
            }
            else
            {
                _S181 = false;
            }
            if(_S181)
            {
                ry_0 = y_4;
            }
            else
            {
                ry_0 = best_hi_y_0;
            }
            var _S182 : bool;
            if((y_4 > best_hi_y_1))
            {
                _S182 = (y_4 < right_hi_0);
            }
            else
            {
                _S182 = false;
            }
            var _S183 : f32;
            if(_S182)
            {
                _S183 = y_4;
            }
            else
            {
                _S183 = right_hi_0;
            }
            best_lo_y_0 = bd_0;
            best_hi_d_0 = ly_1;
            best_hi_y_0 = ry_0;
            right_hi_0 = _S183;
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
        var _S184 : bool = s_8 == i32(0);
        if(_S184)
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
            if(_S184)
            {
                y_4 = best_lo_y_1;
            }
            else
            {
                y_4 = best_hi_y_1;
            }
            if(_S184)
            {
                bd_0 = best_lo_d_1;
            }
            else
            {
                bd_0 = best_hi_d_1;
            }
            if(_S184)
            {
                ly_1 = best_lo_y_0;
            }
            else
            {
                ly_1 = best_hi_y_0;
            }
            if(_S184)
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
    var _S185 : bool;
    var _S186 : bool;
    var bd_1 : f32;
    var ly_2 : f32;
    var ry_1 : f32;
    var _S187 : f32 = centre_7.y;
    var _S188 : f32 = half_size_7.y;
    var y_min_0 : f32 = _S187 - _S188;
    var y_max_0 : f32 = _S187 + _S188;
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
    var _S189 : bool = (bound_0 < 1.0e+08f);
    var lo_5 : f32;
    if(_S189)
    {
        lo_5 = max(y_min_0, p_7.y - bound_0);
    }
    else
    {
        lo_5 = y_min_0;
    }
    var hi_6 : f32;
    if(_S189)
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
            var _S190 : f32 = fold_info_7.x;
            if((y_5 <= _S190))
            {
                _S185 = (d_11 < best_lo_d_3);
            }
            else
            {
                _S185 = false;
            }
            if(_S185)
            {
                best_lo_d_2 = d_11;
                best_lo_y_2 = y_5;
            }
            else
            {
                best_lo_d_2 = best_lo_d_3;
                best_lo_y_2 = best_lo_y_3;
            }
            if((y_5 >= _S190))
            {
                _S186 = (d_11 < best_hi_d_3);
            }
            else
            {
                _S186 = false;
            }
            if(_S186)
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
    var _S191 : f32 = min(bound_0, min(best_lo_d_3, best_hi_d_3));
    var _S192 : f32 = fold_info_7.z;
    if((_S192 < 1.00000000362749373e-15f))
    {
        run_s_1 = (_S188 > _S192);
    }
    else
    {
        run_s_1 = false;
    }
    if(run_s_1)
    {
        run_s_1 = ((abs(p_7.y - fold_info_7.x)) < _S192);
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
        var _S193 : f32 = fold_info_7.x;
        var dx_2 : f32 = folded_row_dist_0(p_7.x, _S193, _S193, centre_7, half_size_7, radii_8, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_2 < 1.0e+08f))
        {
            best_lo_d_2 = min(_S191, length(vec2<f32>(dx_2, _S192 - abs(p_7.y - _S193))));
        }
        else
        {
            best_lo_d_2 = _S191;
        }
    }
    else
    {
        best_lo_d_2 = _S191;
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
                _S185 = (y_5 > best_lo_y_2);
            }
            else
            {
                _S185 = false;
            }
            if(_S185)
            {
                bound_0 = y_5;
            }
            else
            {
                bound_0 = best_lo_y_2;
            }
            if((y_5 > best_lo_y_3))
            {
                _S186 = (y_5 < best_hi_d_2);
            }
            else
            {
                _S186 = false;
            }
            if(_S186)
            {
                bd_1 = y_5;
            }
            else
            {
                bd_1 = best_hi_d_2;
            }
            var _S194 : bool;
            if((y_5 < best_hi_y_3))
            {
                _S194 = (y_5 > best_hi_y_2);
            }
            else
            {
                _S194 = false;
            }
            if(_S194)
            {
                ly_2 = y_5;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            var _S195 : bool;
            if((y_5 > best_hi_y_3))
            {
                _S195 = (y_5 < right_hi_1);
            }
            else
            {
                _S195 = false;
            }
            if(_S195)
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
        var _S196 : bool = s_9 == i32(0);
        if(_S196)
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
            if(_S196)
            {
                y_5 = best_lo_y_3;
            }
            else
            {
                y_5 = best_hi_y_3;
            }
            if(_S196)
            {
                bd_1 = best_lo_d_3;
            }
            else
            {
                bd_1 = best_hi_d_3;
            }
            if(_S196)
            {
                ly_2 = best_lo_y_2;
            }
            else
            {
                ly_2 = best_hi_y_2;
            }
            if(_S196)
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
    var _S197 : bool = (d_box_0 > 0.0f);
    var _S198 : f32 = fold_info_8.y;
    var has_fold_0 : bool;
    if((_S198 > 0.0f))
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
        var _S199 : f32 = p_8.y;
        if(dd_fold_safe_0(_S199, fold_info_8))
        {
            var w_0 : vec2<f32>;
            var w1_0 : vec2<f32>;
            var omt2_1 : vec2<f32>;
            var abs_t_0 : f32;
            var sgn_0 : f32;
            var _S200 : bool = dd_fold_eval_0(_S199, fold_info_8, &(w_0), &(w1_0), &(omt2_1), &(abs_t_0), &(sgn_0));
            if(_S200)
            {
                if(((abs(d_box_0)) < 9.99999961690316245e+35f))
                {
                    var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), w_0);
                    var _S201 : f32 = d_fold_dd_0.x;
                    d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                    d_fold_1 = _S201;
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
                    var _S202 : bool = !(q_4 < 9.9999998430674944e+17f);
                    if(_S202)
                    {
                        huge_sign_0 = - sgn_0;
                    }
                    else
                    {
                        g_3[i32(1)] = g_3[i32(1)] + - sgn_0 * q_4;
                        huge_sign_0 = 0.0f;
                    }
                    huge_gy_0 = _S202;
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
                d_fold_pos_0 = _S197;
                d_fold_1 = d_fold_0;
            }
        }
        else
        {
            var df_2 : f32 = _S199 - fold_info_8.x;
            var _S203 : f32 = fold_info_8.z;
            if(((abs(df_2)) < _S203))
            {
                var t_8 : f32 = df_2 / _S203;
                var omt2_2 : f32 = 1.0f - t_8 * t_8;
                var w1_1 : f32 = _S198 * omt2_2;
                var d_fold_3 : f32 = d_fold_0 + w1_1 * omt2_2;
                var _S204 : bool = (d_fold_3 > 0.0f);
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
                    var q_5 : f32 = w1_1 / _S203 * (4.0f * abs(t_8));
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
                d_fold_pos_0 = _S204;
                d_fold_1 = d_fold_3;
            }
            else
            {
                huge_gy_0 = false;
                huge_sign_0 = 0.0f;
                d_fold_pos_0 = _S197;
                d_fold_1 = d_fold_0;
            }
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S197;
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
        var _S205 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S205;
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
    var _S206 : f32 = max(abs(v_1.x), abs(v_1.y));
    var _S207 : f32;
    if((_S206 > 0.0f))
    {
        _S207 = _S206 * length(v_1 / vec2<f32>(_S206));
    }
    else
    {
        _S207 = 0.0f;
    }
    return _S207;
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
    var _S208 : bool = ((local_4.x) < 0.0f);
    var r_q_true_0 : f32;
    if(_S208)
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
    if(_S208)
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
    if(_S208)
    {
        r_q_opt_0 = -1.0f;
    }
    else
    {
        r_q_opt_0 = 1.0f;
    }
    var _S209 : f32;
    if(((local_4.y) < 0.0f))
    {
        _S209 = -1.0f;
    }
    else
    {
        _S209 = 1.0f;
    }
    var s_10 : vec2<f32> = vec2<f32>(r_q_opt_0, _S209);
    var q_7 : vec2<f32> = abs(local_4) - half_size_10 + vec2<f32>(r_use_0);
    (*out_smooth_0) = false;
    (*out_q_0) = q_7;
    (*out_u_0) = 1.0f;
    (*out_p_0) = 2.0f;
    var _S210 : f32 = q_7.x;
    var _S211 : bool;
    if((_S210 > 0.0f))
    {
        _S211 = ((q_7.y) > 0.0f);
    }
    else
    {
        _S211 = false;
    }
    if(_S211)
    {
        if(!mitred_0)
        {
            _S211 = (r_q_true_0 < band_eff_0);
        }
        else
        {
            _S211 = false;
        }
        if(_S211)
        {
            var u_2 : f32 = clamp(r_q_true_0 / band_eff_0, 0.0f, 1.0f);
            var p_10 : f32 = 4.0f - 2.0f * u_2;
            var _S212 : f32 = q_7.y;
            var _S213 : f32 = max(_S210, _S212);
            var rx_0 : f32 = _S210 / _S213;
            var ry_2 : f32 = _S212 / _S213;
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
            (*out_d_2) = _S213 * norm_s_0 - r_use_0;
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
            var _S214 : f32 = r_q_opt_0 * r_q_true_0;
            if((uy_0 > 0.0f))
            {
                r_q_true_0 = pow(uy_0, p_10 - 1.0f);
            }
            else
            {
                r_q_true_0 = 0.0f;
            }
            (*out_g_1) = vec2<f32>(_S214, _S209 * r_q_true_0);
            (*out_smooth_0) = true;
            (*out_u_0) = u_2;
            (*out_p_0) = p_10;
        }
        else
        {
            var len_2 : f32 = length(q_7);
            (*out_d_2) = len_2 - r_use_0;
            var _S215 : vec2<f32>;
            if((len_2 > 1.00000001168609742e-07f))
            {
                _S215 = s_10 * (q_7 / vec2<f32>(len_2));
            }
            else
            {
                _S215 = s_10 * vec2<f32>(0.70710676908493042f);
            }
            (*out_g_1) = _S215;
        }
    }
    else
    {
        var _S216 : f32 = q_7.y;
        if((_S210 > _S216))
        {
            (*out_d_2) = _S210 - r_use_0;
            (*out_g_1) = vec2<f32>(r_q_opt_0, 0.0f);
        }
        else
        {
            if((_S216 > _S210))
            {
                (*out_d_2) = _S216 - r_use_0;
                (*out_g_1) = vec2<f32>(0.0f, _S209);
            }
            else
            {
                (*out_d_2) = _S210 - r_use_0;
                (*out_g_1) = s_10 * vec2<f32>(0.70710676908493042f);
            }
        }
    }
    return;
}

fn apply_fold_rim_0( d_box_1 : f32,  g_box_0 : vec2<f32>,  py_2 : f32,  fold_info_9 : vec4<f32>,  out_d_3 : ptr<function, f32>,  out_unit_1 : ptr<function, vec2<f32>>,  out_has_grad_1 : ptr<function, f32>)
{
    var g_4 : vec2<f32> = g_box_0;
    var _S217 : bool = (d_box_1 > 0.0f);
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
        var _S218 : bool = dd_fold_eval_0(py_2, fold_info_9, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
        if(_S218)
        {
            if(((abs(d_box_1)) < 9.99999961690316245e+35f))
            {
                var d_fold_dd_1 : vec2<f32> = dd_add_0(dd_from_0(d_box_1), w_1);
                var _S219 : f32 = d_fold_dd_1.x;
                d_fold_pos_1 = dd_gt_zero_0(d_fold_dd_1);
                d_fold_4 = _S219;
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
                var _S220 : bool = !(q_8 < 9.9999998430674944e+17f);
                if(_S220)
                {
                    huge_sign_1 = - sgn_1;
                }
                else
                {
                    g_4[i32(1)] = g_4[i32(1)] + - sgn_1 * q_8;
                    huge_sign_1 = 0.0f;
                }
                huge_gy_1 = _S220;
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
            d_fold_pos_1 = _S217;
            d_fold_4 = d_box_1;
        }
    }
    else
    {
        var df_3 : f32 = py_2 - fold_info_9.x;
        var _S221 : f32 = fold_info_9.z;
        if(((abs(df_3)) < _S221))
        {
            var t_9 : f32 = df_3 / _S221;
            var omt2_4 : f32 = 1.0f - t_9 * t_9;
            var w1_3 : f32 = fold_info_9.y * omt2_4;
            var d_fold_6 : f32 = d_box_1 + w1_3 * omt2_4;
            var _S222 : bool = (d_fold_6 > 0.0f);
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
                var q_9 : f32 = w1_3 / _S221 * (4.0f * abs(t_9));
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
            d_fold_pos_1 = _S222;
            d_fold_4 = d_fold_6;
        }
        else
        {
            huge_gy_1 = false;
            huge_sign_1 = 0.0f;
            d_fold_pos_1 = _S217;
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
        var _S223 : f32 = d_fold_4 / max(n_3, 1.0f);
        if((n_3 > 1.00000001168609742e-07f))
        {
            (*out_unit_1) = g_4 / vec2<f32>(n_3);
            (*out_has_grad_1) = 1.0f;
        }
        d_norm_1 = _S223;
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
    var _S224 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S224 = true;
    }
    else
    {
        _S224 = (coord_0 <= lo_6);
    }
    if(_S224)
    {
        _S224 = true;
    }
    else
    {
        _S224 = (coord_0 >= hi_7);
    }
    if(_S224)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_6 + hi_7)) / half_span_0, 0.0f, 1.0f);
}

fn continuous_edge_taper_0( local_5 : vec2<f32>,  half_size_11 : vec2<f32>,  r_6 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S225 : f32 = local_5.x;
    var _S226 : f32 = half_size_11.x;
    var _S227 : f32 = - _S226;
    var _S228 : f32 = r_6.x;
    var _S229 : f32 = r_6.y;
    var _S230 : f32 = r_6.w;
    var _S231 : f32 = r_6.z;
    var _S232 : f32 = local_5.y;
    var _S233 : f32 = half_size_11.y;
    var _S234 : f32 = - _S233;
    var _S235 : f32 = n_unit_0.y;
    var _S236 : f32 = max(- _S235, 0.0f);
    var _S237 : f32 = max(_S235, 0.0f);
    var _S238 : f32 = n_unit_0.x;
    var _S239 : f32 = max(- _S238, 0.0f);
    var _S240 : f32 = max(_S238, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S236 * _S236 * smoothstep01_0(side_edge_pos_0(_S225, _S227 + _S228, _S226 - _S229)) + _S237 * _S237 * smoothstep01_0(side_edge_pos_0(_S225, _S227 + _S230, _S226 - _S231)) + _S239 * _S239 * smoothstep01_0(side_edge_pos_0(_S232, _S234 + _S228, _S233 - _S230)) + _S240 * _S240 * smoothstep01_0(side_edge_pos_0(_S232, _S234 + _S229, _S233 - _S231)), 0.0f, 1.0f);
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
    var _S241 : f32 = half_size_12.x;
    var _S242 : f32 = half_size_12.y;
    if((_S241 >= _S242))
    {
        var half_spine_0 : f32 = _S241 - _S242;
        d_12[i32(0)] = d_12[i32(0)] - clamp(d_12.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S242 - _S241;
        d_12[i32(1)] = d_12[i32(1)] - clamp(d_12.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_12 / vec2<f32>(rho0_0);
    var u_3 : f32 = dot(n_4, n_4);
    var _S243 : f32 = fold_info_10.y;
    var _S244 : bool;
    if((_S243 > 0.0f))
    {
        _S244 = ((fold_info_10.z) > 0.0f);
    }
    else
    {
        _S244 = false;
    }
    var u_4 : f32;
    if(_S244)
    {
        var wr_0 : f32 = clamp(_S243 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_3, fold_info_10))
        {
            var w_2 : vec2<f32>;
            var w1_4 : vec2<f32>;
            var omt2_5 : vec2<f32>;
            var abs_t_2 : f32;
            var sgn_2 : f32;
            var _S245 : bool = dd_fold_eval_0(py_3, fold_info_10, &(w_2), &(w1_4), &(omt2_5), &(abs_t_2), &(sgn_2));
            if(_S245)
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
            var _S246 : f32 = fold_info_10.z;
            if(((abs(df_4)) < _S246))
            {
                var t_11 : f32 = df_4 / _S246;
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
    var _S247 : f32 = max(1.0f - u_4, 0.0f);
    if((_S247 <= 0.0f))
    {
        return false;
    }
    (*out_n_0) = n_4;
    (*out_dm_0) = _S247;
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
            var _S248 : f32 = max(abs(gx_0), abs(gy_0));
            if((_S248 >= 1.0000000272564224e+16f))
            {
                return vec2<f32>(gx_0, gy_0) * vec2<f32>((1.0000000272564224e+16f / _S248));
            }
            return vec2<f32>(gx_0, gy_0);
        }
        v_2[i32(1)] = v_2[i32(1)] + rho0_1 / span_1 * fold_num_0;
    }
    var _S249 : f32 = max(abs(v_2.x), abs(v_2.y));
    if(!(_S249 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    if((_S249 >= 1.0f))
    {
        safe_rs_0 = (abd_0 >= (5.000000136282112e+15f / _S249));
    }
    else
    {
        if((abd_0 >= 5.000000136282112e+15f))
        {
            safe_rs_0 = ((abd_0 * _S249) >= 5.000000136282112e+15f);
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
        return v_2 / vec2<f32>(_S249) * vec2<f32>((sgn_3 * 1.0000000272564224e+16f));
    }
    var _S250 : vec2<f32>;
    if((abd_0 >= 1.00000001504746622e+30f))
    {
        _S250 = vec2<f32>(-2.0f) * (vec2<f32>(bd_2) * v_2);
    }
    else
    {
        _S250 = vec2<f32>((-2.0f * bd_2)) * v_2;
    }
    return _S250;
}

fn studio_diffuse_env_0( studio_gain_0 : f32) -> vec3<f32>
{
    var _S251 : vec3<f32>;
    if((studio_gain_0 > 0.0f))
    {
        _S251 = (bitcast<vec3<f32>>((studio_0.meta_2.yzw))) * vec3<f32>(studio_gain_0);
    }
    else
    {
        _S251 = vec3<f32>(1.0f);
    }
    return _S251;
}

fn eval_dome_height_terms_0( bulge_1 : f32,  dm_1 : f32,  rho0_2 : f32) -> f32
{
    var h_0 : f32 = bulge_1 * dm_1 * (rho0_2 * dm_1);
    var _S252 : f32;
    if(((abs(h_0)) <= 3.4028234663852886e+38f))
    {
        _S252 = h_0;
    }
    else
    {
        _S252 = 0.0f;
    }
    return _S252;
}

fn eval_absorption_channel_0( a_14 : f32,  elev_0 : f32,  h_pos_0 : f32) -> f32
{
    if(!(a_14 > 0.0f))
    {
        return 1.0f;
    }
    var prod_0 : f32 = a_14 * elev_0 + a_14 * h_pos_0;
    var _S253 : f32;
    if((prod_0 < 88.0f))
    {
        _S253 = exp(- prod_0);
    }
    else
    {
        _S253 = 0.0f;
    }
    return _S253;
}

fn mat_norm3_0( v_3 : vec3<f32>) -> vec3<f32>
{
    var _S254 : f32 = max(max(abs(v_3.x), abs(v_3.y)), abs(v_3.z));
    var _S255 : vec3<f32>;
    if((_S254 > 9.99999986991104e+14f))
    {
        _S255 = v_3 / vec3<f32>(_S254);
    }
    else
    {
        _S255 = v_3;
    }
    var len_3 : f32 = length(_S255);
    if((len_3 > 1.00000001168609742e-07f))
    {
        _S255 = _S255 / vec3<f32>(len_3);
    }
    else
    {
        _S255 = vec3<f32>(0.0f, 0.0f, 1.0f);
    }
    return _S255;
}

fn duff_onb_0( n_6 : vec3<f32>,  right_0 : ptr<function, vec3<f32>>,  up_0 : ptr<function, vec3<f32>>)
{
    var _S256 : f32 = n_6.z;
    var s_11 : f32;
    if((_S256 >= 0.0f))
    {
        s_11 = 1.0f;
    }
    else
    {
        s_11 = -1.0f;
    }
    var a_15 : f32 = -1.0f / (s_11 + _S256);
    var _S257 : f32 = n_6.x;
    var _S258 : f32 = n_6.y;
    var b_10 : f32 = _S257 * _S258 * a_15;
    (*right_0) = vec3<f32>(1.0f + s_11 * _S257 * _S257 * a_15, s_11 * b_10, - s_11 * _S257);
    (*up_0) = vec3<f32>(b_10, s_11 + _S258 * _S258 * a_15, - _S258);
    return;
}

fn dd_sqrt_0( a_16 : vec2<f32>) -> vec2<f32>
{
    var _S259 : f32 = a_16.x;
    if(!(_S259 > 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var x0_0 : vec2<f32> = dd_from_0(sqrt(_S259));
    var s_12 : vec2<f32> = dd_add_0(x0_0, dd_div_0(a_16, x0_0));
    return vec2<f32>(0.5f * s_12.x, 0.5f * s_12.y);
}

fn eval_softbox_vis_0( R_0 : vec3<f32>,  box_1 : ptr<function, GpuStudioLight_std140_0>,  ax_0 : f32,  ay_1 : f32,  inv_2soft_0 : f32) -> f32
{
    var _S260 : vec4<f32> = (*box_1).dir_hx_0;
    var ldir_0 : vec3<f32> = mat_norm3_0(vec3<f32>((*box_1).dir_hx_0.x - 0.25f * ax_0, (*box_1).dir_hx_0.y - 0.25f * ay_1, (*box_1).dir_hx_0.z));
    var _S261 : vec4<f32> = (*box_1).right_hy_0;
    var rh_0 : vec3<f32> = (*box_1).right_hy_0.xyz;
    var lright_0 : vec3<f32>;
    var lup_0 : vec3<f32>;
    var _S262 : f32 = rh_0.x;
    var _S263 : f32 = rh_0.y;
    var _S264 : f32 = rh_0.z;
    if(!((max(max(abs(_S262), abs(_S263)), abs(_S264))) > 0.0f))
    {
        duff_onb_0(ldir_0, &(lright_0), &(lup_0));
    }
    else
    {
        var rlen_0 : vec2<f32> = dd_sqrt_0(dd_add_0(dd_add_0(dd_two_prod_0(_S262, _S262), dd_two_prod_0(_S263, _S263)), dd_two_prod_0(_S264, _S264)));
        var ux_1 : vec2<f32> = dd_div_0(dd_from_0(_S262), rlen_0);
        var uy_1 : vec2<f32> = dd_div_0(dd_from_0(_S263), rlen_0);
        var uz_0 : vec2<f32> = dd_div_0(dd_from_0(_S264), rlen_0);
        var _S265 : vec2<f32> = dd_from_0(ldir_0.x);
        var _S266 : vec2<f32> = dd_from_0(ldir_0.y);
        var _S267 : vec2<f32> = dd_from_0(ldir_0.z);
        var proj_0 : vec2<f32> = dd_add_0(dd_add_0(dd_mul_0(ux_1, _S265), dd_mul_0(uy_1, _S266)), dd_mul_0(uz_0, _S267));
        var ox_0 : vec2<f32> = dd_sub_0(ux_1, dd_mul_0(proj_0, _S265));
        var oy_0 : vec2<f32> = dd_sub_0(uy_1, dd_mul_0(proj_0, _S266));
        var oz_0 : vec2<f32> = dd_sub_0(uz_0, dd_mul_0(proj_0, _S267));
        var olen_0 : f32 = sqrt(max(dd_add_0(dd_add_0(dd_mul_0(ox_0, ox_0), dd_mul_0(oy_0, oy_0)), dd_mul_0(oz_0, oz_0)).x, 0.0f));
        if(!(olen_0 > 9.99999997475242708e-07f))
        {
            duff_onb_0(ldir_0, &(lright_0), &(lup_0));
        }
        else
        {
            var _S268 : vec3<f32> = vec3<f32>(ox_0.x, oy_0.x, oz_0.x) / vec3<f32>(olen_0);
            lright_0 = _S268;
            lup_0 = cross(ldir_0, _S268);
        }
    }
    var _S269 : f32 = _S260.w;
    var ax_v_0 : f32 = abs(_S269);
    var ax_c_0 : f32 = sqrt(max(1.0f - ax_v_0 * ax_v_0, 0.0f));
    var _S270 : bool = (_S269 >= 0.0f);
    var cx_0 : f32;
    if(_S270)
    {
        cx_0 = ax_c_0;
    }
    else
    {
        cx_0 = ax_v_0;
    }
    var sx_0 : f32;
    if(_S270)
    {
        sx_0 = ax_v_0;
    }
    else
    {
        sx_0 = ax_c_0;
    }
    var _S271 : f32 = _S261.w;
    var ay_v_0 : f32 = abs(_S271);
    var ay_c_0 : f32 = sqrt(max(1.0f - ay_v_0 * ay_v_0, 0.0f));
    var _S272 : bool = (_S271 >= 0.0f);
    var cy_0 : f32;
    if(_S272)
    {
        cy_0 = ay_c_0;
    }
    else
    {
        cy_0 = ay_v_0;
    }
    var sy_0 : f32;
    if(_S272)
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
    var _S273 : f32;
    if((x_2 <= 0.0031308000907301903f))
    {
        _S273 = x_2 * 12.920000076293945f;
    }
    else
    {
        _S273 = 1.0549999475479126f * pow(x_2, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S273;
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

fn eval_material_shadow_0( _S274 : u32,  _S275 : u32,  _S276 : Out_0) -> vec4<f32>
{
    var elev_1 : f32 = materials_0[_S274].depth_rim_0.x;
    var _S277 : vec4<f32> = instances_0[_S275].c0_0;
    var sa_base_0 : f32 = clamp(studio_0.lights_0.data_0[i32(0)].radiance_0.w * clamp(instances_0[_S275].c0_0.w, 0.0f, 1.0f), 0.0f, 1.0f);
    if(!(sa_base_0 > 9.9999997473787516e-06f))
    {
        return vec4<f32>(0.0f);
    }
    var offset_0 : vec2<f32> = vec2<f32>(studio_0.ambient_zenith_0.w, studio_0.ambient_horizon_0.w) * vec2<f32>(elev_1);
    var _S278 : bool;
    if(((abs(offset_0.x)) <= 3.4028234663852886e+38f))
    {
        _S278 = ((abs(offset_0.y)) <= 3.4028234663852886e+38f);
    }
    else
    {
        _S278 = false;
    }
    if(!_S278)
    {
        return vec4<f32>(0.0f);
    }
    var denom_0 : f32 = max(studio_0.ambient_nadir_0.w * elev_1, 1.0f) * 0.5f * 1.4142135381698608f;
    var cov_0 : f32;
    if((denom_0 <= 3.4028234663852886e+38f))
    {
        var p_11 : vec2<f32> = _S276.position_0.xy - offset_0;
        var _S279 : u32 = instances_0[_S275].meta_0.w;
        var p_12 : vec2<f32>;
        if(((_S279 & (u32(4)))) != u32(0))
        {
            var _S280 : vec2<f32> = instances_0[_S275].p2_0.zw;
            var v_4 : vec2<f32> = p_11 - _S280;
            var _S281 : f32 = instances_0[_S275].p2_0.x;
            var _S282 : f32 = v_4.x;
            var _S283 : f32 = instances_0[_S275].p2_0.y;
            var _S284 : f32 = v_4.y;
            p_12 = _S280 + vec2<f32>(_S281 * _S282 + _S283 * _S284, _S281 * _S284 - _S283 * _S282);
        }
        else
        {
            p_12 = p_11;
        }
        var half_size_13 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S275].box_0.zw;
        var centre_9 : vec2<f32> = instances_0[_S275].box_0.xy + half_size_13;
        var local_7 : vec2<f32> = p_12 - centre_9;
        if(((abs(local_7.x)) <= 3.4028234663852886e+38f))
        {
            _S278 = ((abs(local_7.y)) <= 3.4028234663852886e+38f);
        }
        else
        {
            _S278 = false;
        }
        if(!_S278)
        {
            return vec4<f32>(0.0f);
        }
        var r_true_1 : vec4<f32> = clamp(instances_0[_S275].radii_0, vec4<f32>(0.0f), vec4<f32>(min(half_size_13.x, half_size_13.y)));
        var d_13 : f32;
        if(((_S277.y) > 0.0f))
        {
            _S278 = ((_S277.z) > 0.0f);
        }
        else
        {
            _S278 = false;
        }
        if(_S278)
        {
            var dummy_u_0 : vec2<f32>;
            var dummy_h_0 : f32;
            folded_outline_grad_0(local_7, centre_9, p_12, half_size_13, r_true_1, _S277, i32(2), ((_S279 & (u32(32)))) != u32(0), &(d_13), &(dummy_u_0), &(dummy_h_0));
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
    var _S285 : vec4<f32>;
    if((a_17 > 9.9999997473787516e-06f))
    {
        _S285 = vec4<f32>(0.0f, 0.0f, 0.0f, a_17);
    }
    else
    {
        _S285 = vec4<f32>(0.0f);
    }
    return _S285;
}

fn eval_material_rim_0( _S286 : u32,  _S287 : vec2<f32>,  _S288 : vec2<f32>,  _S289 : vec2<f32>,  _S290 : vec2<f32>,  _S291 : f32,  _S292 : vec4<f32>,  _S293 : vec4<f32>,  _S294 : bool,  _S295 : f32,  _S296 : ptr<function, vec2<f32>>,  _S297 : ptr<function, vec2<f32>>,  _S298 : ptr<function, vec2<f32>>,  _S299 : ptr<function, f32>)
{
    var _S300 : vec2<f32> = vec2<f32>(0.0f);
    (*_S296) = _S300;
    (*_S297) = _S300;
    (*_S298) = _S300;
    (*_S299) = 0.0f;
    var _S301 : vec4<f32> = materials_0[_S286].optics_0;
    var _S302 : f32 = min(max(materials_0[_S286].optics_0.z, 0.0f), _S291);
    if((_S302 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S303 : bool;
    if(!_S294)
    {
        _S303 = ((- _S295) >= _S302);
    }
    else
    {
        _S303 = false;
    }
    if(_S303)
    {
        var c_9 : f32 = clamp(_S301.w, 0.0f, 1.0f);
        (*_S299) = _S302 * ((1.0f - c_9) / 3.0f + c_9 / 4.0f);
        return;
    }
    var _S304 : vec4<f32> = min(max(_S292, vec4<f32>(_S302)), vec4<f32>(_S291));
    var d_box_2 : f32;
    var g_box_1 : vec2<f32>;
    var in_smooth_corner_0 : bool;
    var q_corner_0 : vec2<f32>;
    var u_corner_0 : f32;
    var p_corner_0 : f32;
    smooth_box_grad_0(_S287, _S290, _S292, _S304, _S302, (((materials_0[_S286].meta_1.x) & (u32(16)))) != u32(0), &(d_box_2), &(g_box_1), &(in_smooth_corner_0), &(q_corner_0), &(u_corner_0), &(p_corner_0));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    if(((_S293.y) > 0.0f))
    {
        _S303 = ((_S293.z) > 0.0f);
    }
    else
    {
        _S303 = false;
    }
    var k_cap_0 : f32;
    if(_S303)
    {
        apply_fold_rim_0(d_box_2, g_box_1, _S289.y, _S293, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        d_rim_0 = d_box_2;
        var n_rim_0 : f32 = length(g_box_1);
        var _S305 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S306 : vec2<f32>;
        if(_S305)
        {
            _S306 = g_box_1 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S306 = _S300;
        }
        n_unit_1 = _S306;
        if(_S305)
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
    var c_10 : f32 = clamp(_S301.w, 0.0f, 1.0f);
    if((s_rim_0 >= _S302))
    {
        (*_S299) = _S302 * ((1.0f - c_10) / 3.0f + c_10 / 4.0f);
        return;
    }
    var taper_1 : f32;
    if(in_smooth_corner_0)
    {
        var k_corner_0 : f32 = pow(2.0f, 1.0f / p_corner_0) * (1.0f - u_corner_0 + u_corner_0 * 0.70710676908493042f);
        var _S307 : f32 = 0.125f * _S302;
        if(((q_corner_0.x) >= _S307))
        {
            k_cap_0 = 1.0f;
        }
        else
        {
            k_cap_0 = smoothstep01_0(8.0f * q_corner_0.x / _S302);
        }
        if(((q_corner_0.y) >= _S307))
        {
            taper_1 = 1.0f;
        }
        else
        {
            taper_1 = smoothstep01_0(8.0f * q_corner_0.y / _S302);
        }
        k_cap_0 = 1.0f + k_cap_0 * taper_1 * (k_corner_0 - 1.0f);
    }
    else
    {
        k_cap_0 = 1.0f;
    }
    var k_6 : f32 = clamp(1.0f - s_rim_0 / _S302, 0.0f, k_cap_0);
    if(in_smooth_corner_0)
    {
        k_cap_0 = rim_h_prof_0(k_6, c_10, _S302);
    }
    else
    {
        if((s_rim_0 >= 0.0f))
        {
            k_cap_0 = rim_h_prof_0(k_6, c_10, _S302);
        }
        else
        {
            k_cap_0 = s_rim_0;
        }
    }
    (*_S299) = k_cap_0;
    if((has_grad_0 <= 0.0f))
    {
        _S303 = true;
    }
    else
    {
        _S303 = (k_6 <= 0.0f);
    }
    if(_S303)
    {
        return;
    }
    var _S308 : f32 = k_6 * k_6;
    (*_S296) = vec2<f32>(- mix(_S308, _S308 * k_6, c_10)) * n_unit_1;
    var _S309 : vec4<f32> = materials_0[_S286].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S286].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S287, _S290, _S304, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S297) = (*_S296) * vec2<f32>(taper_1);
    (*_S298) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S309.y) * vec2<f32>((mix(k_6, _S308, 0.5f * c_10) * taper_1));
    return;
}

fn eval_absorption_atten_0( _S310 : u32,  _S311 : f32,  _S312 : f32) -> vec3<f32>
{
    var _S313 : vec3<f32> = max(materials_0[_S310].absorption_glow_0.xyz, vec3<f32>(0.0f));
    var _S314 : f32 = _S313.x;
    var _S315 : bool;
    if((_S314 <= 0.0f))
    {
        _S315 = ((_S313.y) <= 0.0f);
    }
    else
    {
        _S315 = false;
    }
    if(_S315)
    {
        _S315 = ((_S313.z) <= 0.0f);
    }
    else
    {
        _S315 = false;
    }
    if(_S315)
    {
        return vec3<f32>(1.0f);
    }
    var _S316 : f32 = max(materials_0[_S310].depth_rim_0.x, 0.0f);
    var _S317 : f32 = max(_S311 + _S312, 0.0f);
    return vec3<f32>(eval_absorption_channel_0(_S314, _S316, _S317), eval_absorption_channel_0(_S313.y, _S316, _S317), eval_absorption_channel_0(_S313.z, _S316, _S317));
}

fn eval_studio_0( _S318 : u32,  _S319 : u32,  _S320 : Out_0,  _S321 : vec2<f32>,  _S322 : vec2<f32>,  _S323 : vec2<f32>) -> vec3<f32>
{
    var _S324 : f32 = materials_0[_S318].grade_0.w;
    if((_S324 <= 0.0f))
    {
        return vec3<f32>(0.0f);
    }
    var _S325 : vec4<u32> = materials_0[_S318].meta_1;
    var elem_anchor_0 : bool = (((materials_0[_S318].meta_1.x) & (u32(2)))) != u32(0);
    var _S326 : bool;
    if((((instances_0[_S319].meta_0.w) & (u32(4)))) != u32(0))
    {
        _S326 = !elem_anchor_0;
    }
    else
    {
        _S326 = false;
    }
    var g_5 : vec2<f32>;
    if(_S326)
    {
        var _S327 : f32 = instances_0[_S319].p2_0.x;
        var _S328 : f32 = _S323.x;
        var _S329 : f32 = instances_0[_S319].p2_0.y;
        var _S330 : f32 = _S323.y;
        g_5 = vec2<f32>(_S327 * _S328 - _S329 * _S330, _S329 * _S328 + _S327 * _S330);
    }
    else
    {
        g_5 = _S323;
    }
    var _S331 : f32 = g_5.x;
    var _S332 : f32 = g_5.y;
    var R_1 : vec3<f32>;
    if(((max(abs(_S331), abs(_S332))) > 9.99999986991104e+14f))
    {
        R_1 = vec3<f32>(0.0f, 0.0f, -1.0f);
    }
    else
    {
        var g2_0 : f32 = dot(g_5, g_5);
        var inv_0 : f32 = 1.0f / (1.0f + g2_0);
        R_1 = vec3<f32>(-2.0f * _S331 * inv_0, -2.0f * _S332 * inv_0, (1.0f - g2_0) * inv_0);
    }
    var ax_1 : f32;
    var ay_2 : f32;
    if(elem_anchor_0)
    {
        var _S333 : f32 = clamp(2.0f * (_S321.y - _S322.y) / max(instances_0[_S319].box_0.w, 1.0f), -1.0f, 1.0f);
        ax_1 = clamp(2.0f * (_S321.x - _S322.x) / max(instances_0[_S319].box_0.z, 1.0f), -1.0f, 1.0f);
        ay_2 = _S333;
    }
    else
    {
        var _S334 : f32 = clamp(2.0f * _S320.position_0.y / max(frame_0.viewport_0.y, 1.0f) - 1.0f, -1.0f, 1.0f);
        ax_1 = clamp(2.0f * _S320.position_0.x / max(frame_0.viewport_0.x, 1.0f) - 1.0f, -1.0f, 1.0f);
        ay_2 = _S334;
    }
    var _S335 : f32 = R_1.z;
    var out_rgb_0 : vec3<f32>;
    if((_S335 >= 0.0f))
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_zenith_0.xyz, vec3<f32>(_S335));
    }
    else
    {
        out_rgb_0 = mix(studio_0.ambient_horizon_0.xyz, studio_0.ambient_nadir_0.xyz, vec3<f32>(- _S335));
    }
    var _S336 : f32 = materials_0[_S318].surface_0.y;
    var _S337 : u32 = min(studio_0.meta_2.x, u32(4));
    var _S338 : vec3<f32> = vec3<f32>(0.0f);
    var k_7 : u32 = u32(0);
    var spec_sum_0 : vec3<f32> = _S338;
    loop
    {
        if((k_7 < _S337))
        {
        }
        else
        {
            break;
        }
        var _S339 : u32 = k_7;
        var _S340 : GpuStudioLight_std140_0 = studio_0.lights_0.data_0[_S339];
        var _S341 : f32 = eval_softbox_vis_0(R_1, &(_S340), ax_1, ay_2, _S336);
        var spec_sum_1 : vec3<f32> = spec_sum_0 + vec3<f32>(_S341) * studio_0.lights_0.data_0[_S339].radiance_0.xyz;
        k_7 = k_7 + u32(1);
        spec_sum_0 = spec_sum_1;
    }
    return (out_rgb_0 + spec_sum_0 * vec3<f32>((bitcast<f32>((_S325.w))))) * vec3<f32>(_S324);
}

fn shade_material_surface_0( _S342 : u32,  _S343 : u32,  _S344 : Out_0,  _S345 : vec2<f32>,  _S346 : vec2<f32>,  _S347 : vec2<f32>,  _S348 : vec3<f32>,  _S349 : vec3<f32>,  _S350 : f32,  _S351 : f32) -> vec4<f32>
{
    var has_studio_0 : bool = ((materials_0[_S342].grade_0.w) > 0.0f);
    var _S352 : vec3<f32> = vec3<f32>(0.0f);
    var schlick_0 : f32;
    var f_d_0 : f32;
    var lstudio_0 : vec3<f32>;
    if(has_studio_0)
    {
        if(((max(abs(_S347.x), abs(_S347.y))) <= 9.99999986991104e+14f))
        {
            schlick_0 = 1.0f / sqrt(1.0f + dot(_S347, _S347));
        }
        else
        {
            schlick_0 = 0.0f;
        }
        var one_m_0 : f32 = 1.0f - schlick_0;
        var one_m2_0 : f32 = one_m_0 * one_m_0;
        var schlick_1 : f32 = one_m2_0 * one_m2_0 * one_m_0;
        var f0_d_0 : f32 = materials_0[_S342].optics_0.x;
        var _S353 : f32 = f0_d_0 + (1.0f - f0_d_0) * schlick_1;
        var _S354 : vec3<f32> = eval_studio_0(_S342, _S343, _S344, _S345, _S346, _S347);
        schlick_0 = schlick_1;
        f_d_0 = _S353;
        lstudio_0 = _S354;
    }
    else
    {
        schlick_0 = 0.0f;
        f_d_0 = 0.0f;
        lstudio_0 = _S352;
    }
    var metal_0 : f32 = clamp(materials_0[_S342].surface_0.x, 0.0f, 1.0f);
    var _S355 : f32 = max(materials_0[_S342].emission_0.w, 0.0f);
    var out_lin_0 : vec3<f32> = _S349 * vec3<f32>((1.0f - metal_0)) * vec3<f32>((1.0f - f_d_0)) + mix(vec3<f32>(f_d_0), _S348 + (vec3<f32>(1.0f) - _S348) * vec3<f32>(schlick_0), vec3<f32>(metal_0)) * lstudio_0 + materials_0[_S342].emission_0.xyz;
    var spec_a_0 : f32;
    if(has_studio_0)
    {
        spec_a_0 = clamp(f_d_0, 0.0f, 1.0f);
    }
    else
    {
        spec_a_0 = 0.0f;
    }
    var sa_0 : f32 = clamp(_S350 + (1.0f - _S350) * max(max(spec_a_0, metal_0), clamp(_S355, 0.0f, 1.0f)), 0.0f, 1.0f);
    var enc_0 : vec3<f32>;
    if((sa_0 > 9.99999997475242708e-07f))
    {
        var _S356 : vec3<f32> = vec3<f32>(sa_0);
        enc_0 = mat_linear_to_srgb_0(out_lin_0 / _S356) * _S356;
    }
    else
    {
        enc_0 = _S352;
    }
    return vec4<f32>(clamp(enc_0 + vec3<f32>((_S351 * sa_0)), _S352, vec3<f32>(sa_0)), sa_0);
}

fn eval_rim_light_0( _S357 : u32,  _S358 : u32,  _S359 : Out_0,  _S360 : vec2<f32>,  _S361 : vec2<f32>,  _S362 : f32) -> vec4<f32>
{
    var op_0 : f32 = clamp(instances_0[_S358].c0_0.w, 0.0f, 1.0f);
    var _S363 : vec4<u32> = materials_0[_S357].meta_1;
    var _S364 : bool;
    if((materials_0[_S357].meta_1.y) != u32(0))
    {
        _S364 = true;
    }
    else
    {
        _S364 = ((materials_0[_S357].depth_rim_0.z) <= 0.0f);
    }
    if(_S364)
    {
        _S364 = true;
    }
    else
    {
        _S364 = (op_0 <= 0.0f);
    }
    if(_S364)
    {
        _S364 = true;
    }
    else
    {
        if(((materials_0[_S357].rim_light_colour_0.w) <= 0.0f))
        {
            _S364 = ((materials_0[_S357].rim_light_colour2_0.w) <= 0.0f);
        }
        else
        {
            _S364 = false;
        }
    }
    if(_S364)
    {
        return vec4<f32>(0.0f);
    }
    var _S365 : vec4<f32> = instances_0[_S358].box_0;
    var _S366 : vec4<f32> = materials_0[_S357].depth_rim_0;
    var cov_1 : f32 = clamp(band_cover_0(- _S362, min(instances_0[_S358].box_0.z, instances_0[_S358].box_0.w), materials_0[_S357].depth_rim_0.z), 0.0f, 1.0f);
    if((cov_1 <= 0.0f))
    {
        return vec4<f32>(0.0f);
    }
    var elem_anchor_1 : bool = (((_S363.x) & (u32(2)))) != u32(0);
    var ref_size_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_size_0 = _S365.zw;
    }
    else
    {
        ref_size_0 = max(frame_0.viewport_0, vec2<f32>(1.0f));
    }
    var ref_centre_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        ref_centre_0 = _S361;
    }
    else
    {
        ref_centre_0 = vec2<f32>(0.5f) * ref_size_0;
    }
    var d_dir_0 : vec2<f32>;
    if(elem_anchor_1)
    {
        d_dir_0 = _S360;
    }
    else
    {
        d_dir_0 = _S359.position_0.xy;
    }
    var rpos_0 : vec2<f32> = d_dir_0 - ref_centre_0;
    var rad_0 : f32 = _S366.w * 0.01745329238474369f;
    var _S367 : f32 = cos(rad_0);
    var _S368 : f32 = sin(rad_0);
    var u_7 : vec2<f32> = vec2<f32>(_S367, _S368);
    var len_4 : f32 = abs(ref_size_0.x * _S367) + abs(ref_size_0.y * _S368);
    if((len_4 > 0.0f))
    {
        d_dir_0 = u_7 / vec2<f32>(len_4);
    }
    else
    {
        d_dir_0 = vec2<f32>(0.0f);
    }
    var t_12 : f32 = clamp(dot(rpos_0, d_dir_0) + 0.5f, 0.0f, 1.0f);
    var col_0 : vec4<f32> = mix(mix(materials_0[_S357].rim_light_colour_0, materials_0[_S357].rim_light_colour2_0, vec4<f32>(clamp(t_12 / 0.37999999523162842f, 0.0f, 1.0f))), mix(materials_0[_S357].rim_light_colour2_0, materials_0[_S357].rim_light_colour_0, vec4<f32>(clamp(materials_0[_S357].fallback_tail_0.w, 0.0f, 1.0f))), vec4<f32>(clamp((t_12 - 0.62000000476837158f) / 0.37999999523162842f, 0.0f, 1.0f)));
    var rim_a_0 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cov_1 * op_0;
    return vec4<f32>(col_0.xyz * vec3<f32>(rim_a_0), rim_a_0);
}

@fragment
fn material_opaque_main( _S369 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S370 : Out_0 = Out_0( position_5, _S369.index_6, _S369.turned_5 );
    var _S371 : u32 = _S369.index_6;
    var _S372 : u32 = instances_0[_S371].meta_0.w;
    var _S373 : u32 = (_S372 >> (u32(8)));
    if(((_S372 & (u32(128)))) != u32(0))
    {
        var _S374 : pixelOutput_4 = pixelOutput_4( eval_material_shadow_0(_S373, _S369.index_6, _S370) );
        return _S374;
    }
    var _S375 : vec2<f32> = shape_pos_0(_S369.index_6, _S370);
    var _S376 : vec4<f32> = instances_0[_S371].box_0;
    var _S377 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S371].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S371].box_0.xy + _S377;
    var _S378 : f32 = min(_S377.x, _S377.y);
    var _S379 : vec4<f32> = instances_0[_S371].c0_0;
    var op_1 : f32 = clamp(instances_0[_S371].c0_0.w, 0.0f, 1.0f);
    var folded_0 : bool;
    if(!(_S378 > 0.0f))
    {
        folded_0 = true;
    }
    else
    {
        folded_0 = !(op_1 > 0.0f);
    }
    if(folded_0)
    {
        var _S380 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S380;
    }
    if(((_S379.y) > 0.0f))
    {
        folded_0 = ((_S379.z) > 0.0f);
    }
    else
    {
        folded_0 = false;
    }
    var _S381 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S371].radii_0, _S381, vec4<f32>(_S378));
    var d_true_0 : f32;
    var cover_5 : f32;
    if(folded_0)
    {
        if((materials_0[_S373].meta_1.y) != u32(0))
        {
            d_true_0 = lens_outline_0(_S369.index_6, _S375);
            const _S382 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S383 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_7 : f32 = length(vec2<f32>(lens_outline_0(_S369.index_6, _S375 + _S382) - lens_outline_0(_S369.index_6, _S375 - _S382), lens_outline_0(_S369.index_6, _S375 + _S383) - lens_outline_0(_S369.index_6, _S375 - _S383)));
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
            folded_outline_grad_0(_S375 - centre_10, centre_10, _S375, _S377, r_true_2, _S379, i32(1), ((_S372 & (u32(32)))) != u32(0), &(d_true_0), &(dummy_u_1), &(dummy_h_1));
        }
        cover_5 = clamp(0.5f - d_true_0, 0.0f, 1.0f);
    }
    else
    {
        var _S384 : f32 = min(_S376.z, _S376.w);
        var _S385 : f32 = rounded_box_0(_S375 - centre_10, _S377, r_true_2);
        d_true_0 = _S385;
        cover_5 = clamp(span_over_0(min(- _S385, _S384 * 0.5f), 0.0f, _S384), 0.0f, 1.0f);
    }
    var cov_2 : f32 = cover_5 * op_1;
    if(!(cov_2 > 0.0f))
    {
        var _S386 : pixelOutput_4 = pixelOutput_4( _S381 );
        return _S386;
    }
    var noise_0 : f32 = (ig_dither_noise_0(position_5.xy) - 0.5f) * instances_0[_S371].p0_0.x / 255.0f;
    var force_fallback_0 : bool = ((_S372 & (u32(8)))) != u32(0);
    var _S387 : f32 = materials_0[_S373].grade_0.w;
    var has_studio_1 : bool = (_S387 > 0.0f);
    var _S388 : vec4<f32> = materials_0[_S373].surface_0;
    var metal_1 : f32 = clamp(materials_0[_S373].surface_0.x, 0.0f, 1.0f);
    var _S389 : f32 = max(materials_0[_S373].emission_0.w, 0.0f);
    var _S390 : vec4<f32> = materials_0[_S373].absorption_glow_0;
    var has_absorption_0 : bool;
    if(((materials_0[_S373].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S390.y) > 0.0f);
    }
    if(has_absorption_0)
    {
        has_absorption_0 = true;
    }
    else
    {
        has_absorption_0 = ((_S390.z) > 0.0f);
    }
    var need_dome_0 : bool;
    if((materials_0[_S373].meta_1.y) == u32(0))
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
            need_dome_0 = (_S389 > 0.0f);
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
        var local_8 : vec2<f32> = _S375 - centre_10;
        var _S391 : vec2<f32> = vec2<f32>(0.0f);
        var grad_rim_0 : vec2<f32> = _S391;
        var dummy_disp_0 : vec2<f32>;
        var dummy_smear_0 : vec2<f32>;
        var h_rim_0 : f32 = 0.0f;
        if(((materials_0[_S373].optics_0.z) > 0.0f))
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
            eval_material_rim_0(_S373, local_8, centre_10, _S375, _S377, _S378, r_true_2, _S379, folded_0, d_true_0, &(grad_rim_0), &(dummy_disp_0), &(dummy_smear_0), &(h_rim_0));
        }
        var _S392 : f32 = materials_0[_S373].depth_rim_0.y;
        if(_S392 != 0.0f)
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
        var dome_n_0 : vec2<f32> = _S391;
        var dome_dm_0 : f32 = 0.0f;
        var dome_has_fold_0 : bool = false;
        var dome_fold_num_0 : f32 = 0.0f;
        var dome_ok_0 : bool;
        if(need_dome_0)
        {
            var _S393 : bool = eval_dome_terms_0(local_8, _S375.y, _S377, _S378, _S379, &(dome_n_0), &(dome_dm_0), &(dome_has_fold_0), &(dome_fold_num_0));
            dome_ok_0 = _S393;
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
            grad_dome_0 = eval_dome_normal_terms_0(_S392, dome_n_0, dome_dm_0, dome_has_fold_0, dome_fold_num_0, _S378, _S379);
        }
        else
        {
            grad_dome_0 = _S391;
        }
        var grad_normal_0 : vec2<f32>;
        if(has_studio_1)
        {
            grad_normal_0 = grad_rim_0 + grad_dome_0;
        }
        else
        {
            grad_normal_0 = _S391;
        }
        var base_lin_0 : vec3<f32> = materials_0[_S373].base_colour_0.xyz;
        var base_a_0 : f32 = clamp(materials_0[_S373].base_colour_0.w, 0.0f, 1.0f);
        var diff_env_0 : vec3<f32>;
        if(has_studio_1)
        {
            diff_env_0 = studio_diffuse_env_0(_S387);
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
                body_a_0 = eval_dome_height_terms_0(_S392, dome_dm_0, _S378);
            }
            else
            {
                body_a_0 = 0.0f;
            }
            if(has_absorption_0)
            {
                body_lin_0 = eval_absorption_atten_0(_S373, h_rim_0, body_a_0);
            }
            else
            {
                body_lin_0 = vec3<f32>(1.0f);
            }
            var f_a_0 : f32 = (1.0f - clamp(_S388.z, 0.0f, 1.0f)) * base_a_0;
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(f_a_0) + vec3<f32>((1.0f - f_a_0)) * (materials_0[_S373].fallback_tail_0.xyz * body_lin_0);
            body_a_0 = 1.0f;
        }
        else
        {
            body_lin_0 = base_lin_0 * diff_env_0 * vec3<f32>(base_a_0);
            body_a_0 = base_a_0;
        }
        surface_premul_0 = shade_material_surface_0(_S373, _S369.index_6, _S370, _S375, centre_10, grad_normal_0, base_lin_0, body_lin_0, body_a_0, noise_0) * vec4<f32>(cov_2);
    }
    else
    {
        if(force_fallback_0)
        {
            surface_premul_0 = vec4<f32>(materials_0[_S373].fallback_tail_0.xyz, 1.0f);
        }
        else
        {
            surface_premul_0 = materials_0[_S373].base_colour_0;
        }
        var a_18 : f32 = clamp(surface_premul_0.w, 0.0f, 1.0f) * cov_2;
        surface_premul_0 = vec4<f32>(clamp(surface_premul_0.xyz + vec3<f32>(noise_0), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_18), a_18);
    }
    var _S394 : vec4<f32> = eval_rim_light_0(_S373, _S369.index_6, _S370, _S375, centre_10, d_true_0);
    var _S395 : pixelOutput_4 = pixelOutput_4( _S394 + vec4<f32>((1.0f - _S394.w)) * surface_premul_0 );
    return _S395;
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
fn material_glow_main( _S396 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S397 : Out_0 = Out_0( position_6, _S396.index_7, _S396.turned_6 );
    var _S398 : u32 = _S396.index_7;
    var _S399 : u32 = instances_0[_S398].meta_0.w;
    var glow_r_0 : f32 = materials_0[(_S399 >> (u32(8)))].absorption_glow_0.w;
    var _S400 : f32 = max(materials_0[(_S399 >> (u32(8)))].emission_0.w, 0.0f);
    var _S401 : vec4<f32> = instances_0[_S398].c0_0;
    var op_2 : f32 = clamp(instances_0[_S398].c0_0.w, 0.0f, 1.0f);
    var _S402 : vec3<f32> = max(materials_0[(_S399 >> (u32(8)))].emission_0.xyz, vec3<f32>(0.0f));
    var _S403 : bool;
    if(!(glow_r_0 > 0.0f))
    {
        _S403 = true;
    }
    else
    {
        _S403 = !(_S400 > 0.0f);
    }
    if(_S403)
    {
        _S403 = true;
    }
    else
    {
        _S403 = !(op_2 > 0.0f);
    }
    if(_S403)
    {
        _S403 = true;
    }
    else
    {
        _S403 = ((_S402.x + _S402.y + _S402.z) <= 0.0f);
    }
    if(_S403)
    {
        var _S404 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S404;
    }
    var _S405 : vec2<f32> = shape_pos_0(_S396.index_7, _S397);
    var _S406 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S398].box_0.zw;
    var centre_11 : vec2<f32> = instances_0[_S398].box_0.xy + _S406;
    var _S407 : f32 = min(_S406.x, _S406.y);
    if(!(_S407 > 0.0f))
    {
        var _S408 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S408;
    }
    var _S409 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_3 : vec4<f32> = clamp(instances_0[_S398].radii_0, _S409, vec4<f32>(_S407));
    var d_14 : f32;
    if(((_S401.y) > 0.0f))
    {
        _S403 = ((_S401.z) > 0.0f);
    }
    else
    {
        _S403 = false;
    }
    if(_S403)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(_S405 - centre_11, centre_11, _S405, _S406, r_true_3, _S401, i32(2), ((_S399 & (u32(32)))) != u32(0), &(d_14), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_14 = rounded_box_0(_S405 - centre_11, _S406, r_true_3);
    }
    var glow_cover_0 : f32 = clamp(0.5f - 0.5f * erf_of_0(d_14 / (glow_r_0 * 0.5f * 1.4142135381698608f)), 0.0f, 1.0f);
    if(!(glow_cover_0 > 0.0f))
    {
        var _S410 : pixelOutput_5 = pixelOutput_5( _S409 );
        return _S410;
    }
    var cov_op_0 : f32 = glow_cover_0 * op_2;
    var glow_val_0 : vec3<f32> = _S402 * vec3<f32>(cov_op_0);
    var glow_srgb_0 : vec3<f32> = mat_linear_to_srgb_0(glow_val_0);
    var _S411 : f32 = glow_srgb_0.x;
    var _S412 : f32 = glow_srgb_0.y;
    var _S413 : f32 = glow_srgb_0.z;
    var _S414 : f32 = max(clamp(_S400 * cov_op_0, 0.0f, 1.0f), max(_S411, max(_S412, _S413)));
    if((_S414 <= 9.9999997473787516e-06f))
    {
        var _S415 : pixelOutput_5 = pixelOutput_5( _S409 );
        return _S415;
    }
    var noise_1 : f32 = (ig_dither_noise_0(position_6.xy) - 0.5f) * instances_0[_S398].p0_0.x / 255.0f;
    var _S416 : f32;
    if(((glow_val_0.x) > 0.0f))
    {
        _S416 = clamp(_S411 + noise_1 * _S414, 0.0f, _S414);
    }
    else
    {
        _S416 = 0.0f;
    }
    var _S417 : f32;
    if(((glow_val_0.y) > 0.0f))
    {
        _S417 = clamp(_S412 + noise_1 * _S414, 0.0f, _S414);
    }
    else
    {
        _S417 = 0.0f;
    }
    var _S418 : f32;
    if(((glow_val_0.z) > 0.0f))
    {
        _S418 = clamp(_S413 + noise_1 * _S414, 0.0f, _S414);
    }
    else
    {
        _S418 = 0.0f;
    }
    var _S419 : pixelOutput_5 = pixelOutput_5( vec4<f32>(vec3<f32>(_S416, _S417, _S418), _S414) );
    return _S419;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S420 : u32 = input_0.index_0;
    var _S421 : u32 = instances_0[_S420].meta_0.w;
    var _S422 : u32 = (_S421 >> (u32(8)));
    var _S423 : vec2<f32> = shape_pos_0(input_0.index_0, input_0);
    var _S424 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S420].box_0.zw;
    var centre_12 : vec2<f32> = instances_0[_S420].box_0.xy + _S424;
    var _S425 : f32 = min(_S424.x, _S424.y);
    var _S426 : bool;
    if(!(_S425 > 0.0f))
    {
        _S426 = true;
    }
    else
    {
        _S426 = !((instances_0[_S420].c0_0.w) > 0.0f);
    }
    if(_S426)
    {
        return 0.0f;
    }
    var d_15 : f32;
    if((materials_0[_S422].meta_1.y) != u32(0))
    {
        var _S427 : vec4<f32> = instances_0[_S420].c0_0;
        if(((instances_0[_S420].c0_0.y) > 0.0f))
        {
            d_15 = lens_outline_0(input_0.index_0, _S423);
            const _S428 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S429 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_8 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, _S423 + _S428) - lens_outline_0(input_0.index_0, _S423 - _S428), lens_outline_0(input_0.index_0, _S423 + _S429) - lens_outline_0(input_0.index_0, _S423 - _S429)));
            var _S430 : f32;
            if((n_8 > 0.0f))
            {
                _S430 = d_15 / n_8;
            }
            else
            {
                _S430 = d_15;
            }
            d_15 = _S430;
        }
        else
        {
            d_15 = rounded_box_0(_S423 - centre_12, _S424, instances_0[_S420].radii_0);
        }
        return clamp(0.5f - d_15, 0.0f, 1.0f) * _S427.w;
    }
    var local_9 : vec2<f32> = _S423 - centre_12;
    var r_true_4 : vec4<f32> = clamp(instances_0[_S420].radii_0, vec4<f32>(0.0f), vec4<f32>(_S425));
    var _S431 : vec4<f32> = instances_0[_S420].c0_0;
    if(((instances_0[_S420].c0_0.y) > 0.0f))
    {
        _S426 = ((_S431.z) > 0.0f);
    }
    else
    {
        _S426 = false;
    }
    if(_S426)
    {
        var dummy_u_3 : vec2<f32>;
        var dummy_h_3 : f32;
        folded_outline_grad_0(local_9, centre_12, _S423, _S424, r_true_4, _S431, i32(1), ((_S421 & (u32(32)))) != u32(0), &(d_15), &(dummy_u_3), &(dummy_h_3));
    }
    else
    {
        d_15 = rounded_box_0(local_9, _S424, r_true_4);
    }
    var cover_6 : f32 = clamp(0.5f - d_15, 0.0f, 1.0f) * clamp(_S431.w, 0.0f, 1.0f);
    if(!(cover_6 > 0.0f))
    {
        return 0.0f;
    }
    var rim_a_1 : f32 = eval_rim_light_0(_S422, input_0.index_0, input_0, _S423, centre_12, d_15).w;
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
fn material_glass_punch_main( _S432 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S433 : Out_0 = Out_0( position_7, _S432.index_8, _S432.turned_7 );
    var _S434 : pixelOutput_6 = pixelOutput_6( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S433)) );
    return _S434;
}

fn eval_dome_disp_terms_0( rb_0 : f32,  n_9 : vec2<f32>,  dm_2 : f32,  has_fold_t_1 : bool,  fold_num_1 : f32,  rho0_3 : f32,  fold_info_12 : vec4<f32>) -> vec2<f32>
{
    if(rb_0 == 0.0f)
    {
        return vec2<f32>(0.0f);
    }
    var s_13 : f32 = -2.0f * rb_0 * dm_2;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_13)) * n_9;
    var _S435 : bool;
    if(has_fold_t_1)
    {
        _S435 = fold_num_1 != 0.0f;
    }
    else
    {
        _S435 = false;
    }
    if(_S435)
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
    var _S436 : f32;
    if((x_3 <= 0.040449999272823334f))
    {
        _S436 = x_3 / 12.920000076293945f;
    }
    else
    {
        _S436 = pow((x_3 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S436;
}

fn mat_srgb_to_linear_0( c_12 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_12.x), mat_srgb_to_linear_ch_0(c_12.y), mat_srgb_to_linear_ch_0(c_12.z));
}

fn glass_screen_vector_0( _S437 : u32,  _S438 : vec2<f32>) -> vec2<f32>
{
    var _S439 : f32 = instances_0[_S437].p2_0.x;
    var _S440 : f32 = _S438.x;
    var _S441 : f32 = instances_0[_S437].p2_0.y;
    var _S442 : f32 = _S438.y;
    return vec2<f32>(_S439 * _S440 - _S441 * _S442, _S441 * _S440 + _S439 * _S442);
}

fn sample_material_backdrop_0( _S443 : u32,  _S444 : vec2<f32>,  _S445 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S443].meta_0.y + frame_0.lens_base_0);
    var _S446 : vec2<f32> = instances_0[_S443].p1_0.xy;
    var _S447 : vec2<f32> = instances_0[_S443].p1_0.zw;
    var _S448 : vec4<f32> = sample_page_0(slot_1, (_S444 - _S446) / _S447);
    var c_13 : vec4<f32>;
    if(((dot(_S445, _S445)) > 0.0f))
    {
        var s_14 : i32 = i32(1);
        c_13 = _S448;
        loop
        {
            if((s_14 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_14 : vec4<f32> = c_13 + sample_page_0(slot_1, (_S444 + _S445 * vec2<f32>((f32(s_14) / 7.0f)) - _S446) / _S447);
            s_14 = s_14 + i32(1);
            c_13 = c_14;
        }
        c_13 = c_13 / vec4<f32>(8.0f);
    }
    else
    {
        c_13 = _S448;
    }
    return c_13;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S449 : u32 = input_1.index_0;
    var _S450 : u32 = instances_0[_S449].meta_0.w;
    var _S451 : u32 = (_S450 >> (u32(8)));
    var _S452 : vec2<f32> = shape_pos_0(input_1.index_0, input_1);
    var _S453 : vec4<f32> = instances_0[_S449].c0_0;
    var opacity_1 : f32 = instances_0[_S449].c0_0.w;
    var dither_1 : f32 = instances_0[_S449].p0_0.x;
    var _S454 : vec4<f32> = materials_0[_S451].grade_0;
    var vivid_1 : f32 = materials_0[_S451].grade_0.z;
    var _S455 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S449].box_0.zw;
    var centre_13 : vec2<f32> = instances_0[_S449].box_0.xy + _S455;
    var _S456 : f32 = min(_S455.x, _S455.y);
    var rim_active_1 : bool;
    if(!(_S456 > 0.0f))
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
    var _S457 : vec4<u32> = materials_0[_S451].meta_1;
    var has_absorption_1 : bool;
    var g_6 : vec2<f32>;
    var q_10 : vec2<f32>;
    var smear_1 : vec2<f32>;
    var d_16 : f32;
    var n_10 : f32;
    if((materials_0[_S451].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S451].optics_0.y;
        var band_1 : f32 = materials_0[_S451].optics_0.z;
        var scatter_1 : f32 = _S454.y;
        var rim_curve_1 : f32 = materials_0[_S451].optics_0.w;
        var _S458 : vec2<f32> = vec2<f32>(0.0f);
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
        var _S459 : bool = ((_S453.y) > 0.0f);
        if(_S459)
        {
            var _S460 : f32 = lens_outline_0(input_1.index_0, _S452);
            const _S461 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S462 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_7 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, _S452 + _S461) - lens_outline_0(input_1.index_0, _S452 - _S461), lens_outline_0(input_1.index_0, _S452 + _S462) - lens_outline_0(input_1.index_0, _S452 - _S462));
            var n_11 : f32 = length(g_7);
            if((n_11 > 0.0f))
            {
                d_16 = _S460 / n_11;
            }
            else
            {
                d_16 = _S460;
            }
            n_10 = n_11;
            g_6 = g_7;
        }
        else
        {
            d_16 = rounded_box_0(_S452 - centre_13, _S455, instances_0[_S449].radii_0);
            n_10 = 0.0f;
            g_6 = _S458;
        }
        var coverage_1 : f32 = clamp(0.5f - d_16, 0.0f, 1.0f) * opacity_1;
        if(!(coverage_1 > 0.0f))
        {
            (*out_premul_0) = vec4<f32>(0.0f);
            (*out_cover_0) = 0.0f;
            return;
        }
        if(!_S459)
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
            const _S463 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S464 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_8 : vec2<f32> = vec2<f32>(rounded_box_0(_S452 + _S463 - centre_13, _S455, instances_0[_S449].radii_0) - rounded_box_0(_S452 - _S463 - centre_13, _S455, instances_0[_S449].radii_0), rounded_box_0(_S452 + _S464 - centre_13, _S455, instances_0[_S449].radii_0) - rounded_box_0(_S452 - _S464 - centre_13, _S455, instances_0[_S449].radii_0));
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
            var k_8 : f32 = clamp(1.0f - - d_16 / band_1, 0.0f, 1.0f);
            if((n_10 > 0.0f))
            {
                rim_active_1 = (k_8 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_10 : vec2<f32> = _S452 - centre_13;
                    var _S465 : f32 = local_10.x;
                    var r_corner_1 : f32;
                    if((_S465 < 0.0f))
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_16 = instances_0[_S449].radii_0.x;
                        }
                        else
                        {
                            d_16 = instances_0[_S449].radii_0.w;
                        }
                        r_corner_1 = d_16;
                    }
                    else
                    {
                        if(((local_10.y) < 0.0f))
                        {
                            d_16 = instances_0[_S449].radii_0.y;
                        }
                        else
                        {
                            d_16 = instances_0[_S449].radii_0.z;
                        }
                        r_corner_1 = d_16;
                    }
                    var _S466 : vec2<f32> = max(_S455 - vec2<f32>(min(r_corner_1, _S456)), _S458);
                    var _S467 : f32 = _S466.x;
                    var _S468 : f32 = _S466.y;
                    var edge_pos_1 : f32;
                    if((_S467 >= _S468))
                    {
                        if((_S467 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S465)) < _S467);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S465) / max(_S467, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S468 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_10.y)) < _S468);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_10.y) / max(_S468, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S469 : f32 = k_8 * k_8;
                    var _S470 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_8, _S469, 0.5f * rim_curve_1) * taper_2));
                    q_10 = _S452 + g_6 / vec2<f32>(n_10) * vec2<f32>(reach_1) * vec2<f32>((mix(_S469, _S469 * k_8, rim_curve_1) * taper_2));
                    smear_1 = _S470;
                }
                else
                {
                    var _S471 : vec2<f32> = vec2<f32>(k_8);
                    var _S472 : vec2<f32> = (vec2<f32>(0) - g_6) / vec2<f32>(n_10) * vec2<f32>(scatter_1) * _S471;
                    q_10 = _S452 + g_6 / vec2<f32>(n_10) * vec2<f32>(reach_1) * _S471 * _S471;
                    smear_1 = _S472;
                }
            }
            else
            {
                q_10 = _S452;
                smear_1 = _S458;
            }
        }
        else
        {
            q_10 = _S452;
            smear_1 = _S458;
        }
        if(((_S450 & (u32(4)))) != u32(0))
        {
            var _S473 : vec2<f32> = glass_screen_vector_0(input_1.index_0, smear_1);
            q_10 = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, q_10 - _S452);
            smear_1 = _S473;
        }
        var c_15 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_10, smear_1).xyz;
        var _S474 : vec3<f32> = vec3<f32>(dot(c_15, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_16 : vec3<f32> = mix(clamp(_S474 + (c_15 - _S474) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S451].tint_0.xyz, vec3<f32>(materials_0[_S451].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(input_1.position_0.xy) - 0.5f) * dither_1 / 255.0f));
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_16 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_11 : vec2<f32> = _S452 - centre_13;
    var _S475 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_5 : vec4<f32> = clamp(instances_0[_S449].radii_0, _S475, vec4<f32>(_S456));
    if(((_S453.y) > 0.0f))
    {
        rim_active_1 = ((_S453.z) > 0.0f);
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
        folded_outline_grad_0(local_11, centre_13, _S452, _S455, r_true_5, _S453, i32(1), ((_S450 & (u32(32)))) != u32(0), &(d_17), &(dummy_u_4), &(dummy_h_4));
    }
    else
    {
        d_17 = rounded_box_0(local_11, _S455, r_true_5);
    }
    var cover_7 : f32 = clamp(0.5f - d_17, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    if(!(cover_7 > 0.0f))
    {
        (*out_premul_0) = _S475;
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S476 : f32 = _S454.w;
    var has_studio_2 : bool = (_S476 > 0.0f);
    var _S477 : vec4<f32> = materials_0[_S451].surface_0;
    var metal_2 : f32 = clamp(materials_0[_S451].surface_0.x, 0.0f, 1.0f);
    var _S478 : f32 = max(materials_0[_S451].emission_0.w, 0.0f);
    var _S479 : vec4<f32> = materials_0[_S451].absorption_glow_0;
    if(((materials_0[_S451].absorption_glow_0.x) > 0.0f))
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S479.y) > 0.0f);
    }
    if(has_absorption_1)
    {
        has_absorption_1 = true;
    }
    else
    {
        has_absorption_1 = ((_S479.z) > 0.0f);
    }
    var _S480 : vec2<f32> = vec2<f32>(0.0f);
    var grad_rim_1 : vec2<f32> = _S480;
    var disp_rim_0 : vec2<f32> = _S480;
    var smear_2 : vec2<f32> = _S480;
    var h_rim_1 : f32 = 0.0f;
    var _S481 : vec4<f32> = materials_0[_S451].optics_0;
    var need_dome_1 : bool;
    if(((materials_0[_S451].optics_0.z) > 0.0f))
    {
        if((_S481.y) != 0.0f)
        {
            need_dome_1 = true;
        }
        else
        {
            need_dome_1 = ((_S454.y) > 0.0f);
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
    }
    else
    {
        need_dome_1 = false;
    }
    if(need_dome_1)
    {
        eval_material_rim_0(_S451, local_11, centre_13, _S452, _S455, _S456, r_true_5, _S453, rim_active_1, d_17, &(grad_rim_1), &(disp_rim_0), &(smear_2), &(h_rim_1));
    }
    var dome_rb_0 : f32 = (bitcast<f32>((_S457.z)));
    if(dome_rb_0 != 0.0f)
    {
        need_dome_1 = true;
    }
    else
    {
        if((materials_0[_S451].depth_rim_0.y) != 0.0f)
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
    var dome_n_1 : vec2<f32> = _S480;
    var dome_dm_1 : f32 = 0.0f;
    var dome_has_fold_1 : bool = false;
    var dome_fold_num_1 : f32 = 0.0f;
    var dome_ok_1 : bool;
    if(need_dome_1)
    {
        var _S482 : bool = eval_dome_terms_0(local_11, _S452.y, _S455, _S456, _S453, &(dome_n_1), &(dome_dm_1), &(dome_has_fold_1), &(dome_fold_num_1));
        dome_ok_1 = _S482;
    }
    else
    {
        dome_ok_1 = false;
    }
    if(dome_ok_1)
    {
        g_6 = eval_dome_disp_terms_0(dome_rb_0, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S456, _S453);
    }
    else
    {
        g_6 = _S480;
    }
    var _S483 : vec2<f32> = vec2<f32>(_S481.y);
    var _S484 : vec2<f32> = _S452 + _S483 * disp_rim_0 + g_6;
    if(((_S450 & (u32(4)))) != u32(0))
    {
        var _S485 : vec2<f32> = input_1.position_0.xy + glass_screen_vector_0(input_1.index_0, _S483 * disp_rim_0 + g_6);
        smear_2 = glass_screen_vector_0(input_1.index_0, smear_2);
        q_10 = _S485;
    }
    else
    {
        q_10 = _S484;
    }
    var _S486 : vec4<f32> = sample_material_backdrop_0(input_1.index_0, q_10, smear_2);
    var tra_0 : f32 = clamp(_S486.w, 0.0f, 1.0f);
    var _S487 : vec3<f32> = vec3<f32>(0.0f);
    var _S488 : vec3<f32> = vec3<f32>(1.0f);
    var tint_premul_0 : vec3<f32> = clamp(materials_0[_S451].tint_0.xyz, _S487, _S488);
    var ta_0 : f32 = clamp(materials_0[_S451].tint_0.w, 0.0f, 1.0f);
    var is_exact_0 : bool = (((_S457.x) & (u32(1)))) != u32(0);
    var _S489 : vec4<f32> = materials_0[_S451].base_colour_0;
    var f_a_1 : f32 = (1.0f - clamp(_S477.z, 0.0f, 1.0f)) * clamp(materials_0[_S451].base_colour_0.w, 0.0f, 1.0f);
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
        full_shade_0 = (_S478 > 0.0f);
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
    var srgb_0 : vec3<f32>;
    var surface_premul_1 : vec4<f32>;
    if(rim_active_1)
    {
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S490 : vec3<f32> = vec3<f32>(tra_0);
            var st_0 : vec3<f32> = clamp(_S486.xyz / _S490, _S487, _S488);
            var _S491 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S491 + (st_0 - _S491) * vec3<f32>((1.0f + vivid_1)), _S487, _S488) * _S490;
        }
        else
        {
            srgb_0 = _S487;
        }
        var _S492 : f32 = 1.0f - ta_0;
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S492, 0.0f, 1.0f);
        surface_premul_1 = vec4<f32>(clamp(tint_premul_0 + srgb_0 * vec3<f32>(_S492) + vec3<f32>((noise_2 * tra_1)), _S487, vec3<f32>(tra_1)) * vec3<f32>(cover_7), tra_1 * cover_7);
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
            rim_active_1 = (materials_0[_S451].depth_rim_0.y) != 0.0f;
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            d_16 = eval_dome_height_terms_0(materials_0[_S451].depth_rim_0.y, dome_dm_1, _S456);
        }
        else
        {
            d_16 = 0.0f;
        }
        var atten_0 : vec3<f32>;
        if(has_absorption_1)
        {
            atten_0 = eval_absorption_atten_0(_S451, h_rim_1, d_16);
        }
        else
        {
            atten_0 = _S488;
        }
        if(is_exact_0)
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S493 : vec3<f32> = vec3<f32>(tra_0);
                var st_1 : vec3<f32> = clamp(_S486.xyz / _S493, _S487, _S488);
                var _S494 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = clamp(_S494 + (st_1 - _S494) * vec3<f32>((1.0f + vivid_1)), _S487, _S488) * _S493;
            }
            else
            {
                srgb_0 = _S487;
            }
            var _S495 : f32 = 1.0f - ta_0;
            var srgb_1 : vec3<f32> = tint_premul_0 + srgb_0 * vec3<f32>(_S495);
            var tra_2 : f32 = clamp(ta_0 + tra_0 * _S495, 0.0f, 1.0f);
            if((tra_2 > 9.99999997475242708e-07f))
            {
                var _S496 : vec3<f32> = vec3<f32>(tra_2);
                atten_0 = mat_srgb_to_linear_0(srgb_1 / _S496) * atten_0 * _S496;
            }
            else
            {
                atten_0 = _S487;
            }
            srgb_0 = atten_0;
            n_10 = tra_2;
        }
        else
        {
            if((tra_0 > 9.99999997475242708e-07f))
            {
                var _S497 : vec3<f32> = vec3<f32>(tra_0);
                var st_2 : vec3<f32> = _S486.xyz / _S497;
                var _S498 : vec3<f32> = vec3<f32>(dot(st_2, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
                srgb_0 = max(_S498 + (st_2 - _S498) * vec3<f32>((1.0f + vivid_1)), _S487) * atten_0 * _S497;
            }
            else
            {
                srgb_0 = _S487;
            }
            var _S499 : f32 = 1.0f - ta_0;
            var _S500 : f32 = clamp(ta_0 + tra_0 * _S499, 0.0f, 1.0f);
            srgb_0 = tint_premul_0 + srgb_0 * vec3<f32>(_S499);
            n_10 = _S500;
        }
        var base_lin_1 : vec3<f32> = _S489.xyz;
        var diff_env_1 : vec3<f32>;
        if(has_studio_2)
        {
            diff_env_1 = studio_diffuse_env_0(_S476);
        }
        else
        {
            diff_env_1 = _S488;
        }
        if((f_a_1 > 0.0f))
        {
            atten_0 = base_lin_1 * diff_env_1 * vec3<f32>(f_a_1);
        }
        else
        {
            atten_0 = _S487;
        }
        var _S501 : f32 = 1.0f - f_a_1;
        var body_lin_1 : vec3<f32> = atten_0 + vec3<f32>(_S501) * srgb_0;
        var body_a_1 : f32 = clamp(f_a_1 + _S501 * n_10, 0.0f, 1.0f);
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
                rim_active_1 = (materials_0[_S451].depth_rim_0.y) != 0.0f;
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                smear_1 = eval_dome_normal_terms_0(materials_0[_S451].depth_rim_0.y, dome_n_1, dome_dm_1, dome_has_fold_1, dome_fold_num_1, _S456, _S453);
            }
            else
            {
                smear_1 = _S480;
            }
            var grad_normal_1 : vec2<f32>;
            if(has_studio_2)
            {
                grad_normal_1 = grad_rim_1 + smear_1;
            }
            else
            {
                grad_normal_1 = _S480;
            }
            surface_premul_1 = shade_material_surface_0(_S451, input_1.index_0, input_1, _S452, centre_13, grad_normal_1, base_lin_1, body_lin_1, body_a_1, noise_2) * vec4<f32>(cover_7);
        }
        else
        {
            var enc_1 : vec3<f32>;
            if((body_a_1 > 9.99999997475242708e-07f))
            {
                var _S502 : vec3<f32> = vec3<f32>(body_a_1);
                enc_1 = mat_linear_to_srgb_0(body_lin_1 / _S502) * _S502;
            }
            else
            {
                enc_1 = _S487;
            }
            surface_premul_1 = vec4<f32>(clamp(enc_1 + vec3<f32>((noise_2 * body_a_1)), _S487, vec3<f32>(body_a_1)) * vec3<f32>(cover_7), body_a_1 * cover_7);
        }
    }
    var _S503 : vec4<f32> = eval_rim_light_0(_S451, input_1.index_0, input_1, _S452, centre_13, d_17);
    var _S504 : f32 = _S503.w;
    (*out_premul_0) = _S503 + vec4<f32>((1.0f - _S504)) * surface_premul_1;
    (*out_cover_0) = cover_7 + _S504 - cover_7 * _S504;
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
fn material_glass_main( _S505 : pixelInput_7, @builtin(position) position_8 : vec4<f32>) -> pixelOutput_7
{
    var _S506 : Out_0 = Out_0( position_8, _S505.index_9, _S505.turned_8 );
    var premul_0 : vec4<f32>;
    var cover_8 : f32;
    eval_material_glass_0(_S506, &(premul_0), &(cover_8));
    var _S507 : pixelOutput_7 = pixelOutput_7( premul_0 );
    return _S507;
}
