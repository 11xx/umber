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

fn folded_outline_grad_0( local_2 : vec2<f32>,  py_0 : f32,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  fold_info_0 : vec4<f32>,  out_d_1 : ptr<function, f32>,  out_unit_0 : ptr<function, vec2<f32>>,  out_has_grad_0 : ptr<function, f32>)
{
    var d_box_0 : f32;
    var g_3 : vec2<f32>;
    rounded_box_grad_0(local_2, half_size_2, radii_3, &(d_box_0), &(g_3));
    var d_fold_0 : f32 = d_box_0;
    var _S94 : f32 = fold_info_0.y;
    var has_fold_0 : bool;
    if((_S94 > 0.0f))
    {
        has_fold_0 = ((fold_info_0.z) > 0.0f);
    }
    else
    {
        has_fold_0 = false;
    }
    var dg_y_0 : f32;
    var d_fold_1 : f32;
    if(has_fold_0)
    {
        var _S95 : f32 = fold_info_0.z;
        var t_7 : f32 = (py_0 - fold_info_0.x) / _S95;
        if(((abs(t_7)) < 1.0f))
        {
            var omt2_0 : f32 = 1.0f - t_7 * t_7;
            var d_fold_2 : f32 = d_fold_0 + _S94 * omt2_0 * omt2_0;
            var dg_y_1 : f32 = -4.0f * _S94 * t_7 * omt2_0 / _S95;
            g_3[i32(1)] = g_3[i32(1)] + dg_y_1;
            dg_y_0 = dg_y_1;
            d_fold_1 = d_fold_2;
        }
        else
        {
            dg_y_0 = 0.0f;
            d_fold_1 = d_fold_0;
        }
    }
    else
    {
        dg_y_0 = 0.0f;
        d_fold_1 = d_fold_0;
    }
    (*out_unit_0) = vec2<f32>(0.0f);
    (*out_has_grad_0) = 0.0f;
    var d_norm_0 : f32;
    if(((abs(dg_y_0)) > 9.9999998430674944e+17f))
    {
        if((dg_y_0 > 0.0f))
        {
            dg_y_0 = 1.0f;
        }
        else
        {
            dg_y_0 = -1.0f;
        }
        (*out_unit_0) = vec2<f32>(0.0f, dg_y_0);
        (*out_has_grad_0) = 1.0f;
        d_norm_0 = 0.0f;
    }
    else
    {
        var n_2 : f32 = length(g_3);
        var _S96 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S96;
    }
    if(has_fold_0)
    {
        has_fold_0 = (d_fold_1 > 0.0f);
    }
    else
    {
        has_fold_0 = false;
    }
    if(has_fold_0)
    {
        dg_y_0 = max(d_norm_0, d_box_0);
    }
    else
    {
        dg_y_0 = d_norm_0;
    }
    (*out_d_1) = dg_y_0;
    return;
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

@fragment
fn material_opaque_main( _S97 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S98 : Out_0 = Out_0( position_5, _S97.index_6, _S97.turned_5 );
    var _S99 : u32 = _S97.index_6;
    var _S100 : u32 = instances_0[_S99].meta_0.w;
    var _S101 : u32 = (_S100 >> (u32(8)));
    var _S102 : vec2<f32> = shape_pos_0(_S97.index_6, _S98);
    var _S103 : vec4<f32> = instances_0[_S99].box_0;
    var _S104 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S99].box_0.zw;
    var centre_2 : vec2<f32> = instances_0[_S99].box_0.xy + _S104;
    var _S105 : f32 = min(_S104.x, _S104.y);
    if(!(_S105 > 0.0f))
    {
        var _S106 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S106;
    }
    var r_true_0 : vec4<f32> = clamp(instances_0[_S99].radii_0, vec4<f32>(0.0f), vec4<f32>(_S105));
    var _S107 : vec4<f32> = instances_0[_S99].c0_0;
    var _S108 : bool;
    if(((instances_0[_S99].c0_0.y) > 0.0f))
    {
        _S108 = ((_S107.z) > 0.0f);
    }
    else
    {
        _S108 = false;
    }
    var cover_5 : f32;
    if(_S108)
    {
        var d_7 : f32;
        if((materials_0[_S101].meta_1.y) != u32(0))
        {
            d_7 = lens_outline_0(_S97.index_6, _S102);
            const _S109 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S110 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_3 : f32 = length(vec2<f32>(lens_outline_0(_S97.index_6, _S102 + _S109) - lens_outline_0(_S97.index_6, _S102 - _S109), lens_outline_0(_S97.index_6, _S102 + _S110) - lens_outline_0(_S97.index_6, _S102 - _S110)));
            if((n_3 > 0.0f))
            {
                cover_5 = d_7 / n_3;
            }
            else
            {
                cover_5 = d_7;
            }
            d_7 = cover_5;
        }
        else
        {
            var dummy_u_0 : vec2<f32>;
            var dummy_h_0 : f32;
            folded_outline_grad_0(_S102 - centre_2, _S102.y, _S104, r_true_0, _S107, &(d_7), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_7, 0.0f, 1.0f);
    }
    else
    {
        var _S111 : f32 = min(_S103.z, _S103.w);
        cover_5 = clamp(span_over_0(min(- rounded_box_0(_S102 - centre_2, _S104, r_true_0), _S111 * 0.5f), 0.0f, _S111), 0.0f, 1.0f);
    }
    var col_0 : vec4<f32>;
    if(((_S100 & (u32(8)))) != u32(0))
    {
        col_0 = vec4<f32>(materials_0[_S101].fallback_tail_0.xyz, 1.0f);
    }
    else
    {
        col_0 = materials_0[_S101].base_colour_0;
    }
    var dither_1 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_1 = 0.0f;
    }
    else
    {
        dither_1 = instances_0[_S99].p0_0.x;
    }
    var a_3 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cover_5 * clamp(_S107.w, 0.0f, 1.0f);
    var _S112 : pixelOutput_4 = pixelOutput_4( vec4<f32>(clamp(col_0.xyz + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(position_5.xy), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_1 / 255.0f)), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_3), a_3) );
    return _S112;
}

fn side_edge_pos_0( coord_0 : f32,  lo_2 : f32,  hi_2 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_2 - lo_2);
    var _S113 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S113 = true;
    }
    else
    {
        _S113 = (coord_0 <= lo_2);
    }
    if(_S113)
    {
        _S113 = true;
    }
    else
    {
        _S113 = (coord_0 >= hi_2);
    }
    if(_S113)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_2 + hi_2)) / half_span_0, 0.0f, 1.0f);
}

fn smoothstep01_0( x_1 : f32) -> f32
{
    var t_8 : f32 = clamp(x_1, 0.0f, 1.0f);
    return t_8 * t_8 * (3.0f - 2.0f * t_8);
}

fn continuous_edge_taper_0( local_3 : vec2<f32>,  half_size_3 : vec2<f32>,  r_3 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S114 : f32 = local_3.x;
    var _S115 : f32 = half_size_3.x;
    var _S116 : f32 = - _S115;
    var _S117 : f32 = r_3.x;
    var _S118 : f32 = r_3.y;
    var _S119 : f32 = r_3.w;
    var _S120 : f32 = r_3.z;
    var _S121 : f32 = local_3.y;
    var _S122 : f32 = half_size_3.y;
    var _S123 : f32 = - _S122;
    var _S124 : f32 = n_unit_0.y;
    var _S125 : f32 = max(- _S124, 0.0f);
    var _S126 : f32 = max(_S124, 0.0f);
    var _S127 : f32 = n_unit_0.x;
    var _S128 : f32 = max(- _S127, 0.0f);
    var _S129 : f32 = max(_S127, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S125 * _S125 * smoothstep01_0(side_edge_pos_0(_S114, _S116 + _S117, _S115 - _S118)) + _S126 * _S126 * smoothstep01_0(side_edge_pos_0(_S114, _S116 + _S119, _S115 - _S120)) + _S128 * _S128 * smoothstep01_0(side_edge_pos_0(_S121, _S123 + _S117, _S122 - _S119)) + _S129 * _S129 * smoothstep01_0(side_edge_pos_0(_S121, _S123 + _S118, _S122 - _S120)), 0.0f, 1.0f);
}

fn eval_dome_grad_0( bulge_0 : f32,  local_4 : vec2<f32>,  py_1 : f32,  half_size_4 : vec2<f32>,  rho0_0 : f32,  fold_info_1 : vec4<f32>) -> vec2<f32>
{
    var _S130 : bool;
    if(bulge_0 == 0.0f)
    {
        _S130 = true;
    }
    else
    {
        _S130 = !(rho0_0 > 0.0f);
    }
    if(_S130)
    {
        return vec2<f32>(0.0f);
    }
    var d_8 : vec2<f32> = local_4;
    var _S131 : f32 = half_size_4.x;
    var _S132 : f32 = half_size_4.y;
    if((_S131 >= _S132))
    {
        var half_spine_0 : f32 = _S131 - _S132;
        d_8[i32(0)] = d_8[i32(0)] - clamp(d_8.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S132 - _S131;
        d_8[i32(1)] = d_8[i32(1)] - clamp(d_8.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_8 / vec2<f32>(rho0_0);
    var u_0 : f32 = dot(n_4, n_4);
    var du_r0_0 : vec2<f32> = vec2<f32>(2.0f) * n_4;
    var _S133 : f32 = fold_info_1.y;
    if((_S133 > 0.0f))
    {
        _S130 = ((fold_info_1.z) > 0.0f);
    }
    else
    {
        _S130 = false;
    }
    var u_1 : f32;
    if(_S130)
    {
        var wr_0 : f32 = clamp(_S133 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        var _S134 : f32 = fold_info_1.z;
        var t_9 : f32 = (py_1 - fold_info_1.x) / _S134;
        if(((abs(t_9)) < 1.0f))
        {
            var omt2_1 : f32 = 1.0f - t_9 * t_9;
            var u_2 : f32 = u_0 + alpha_0 * omt2_1 * omt2_1;
            du_r0_0[i32(1)] = du_r0_0[i32(1)] + alpha_0 * (-4.0f * t_9 * omt2_1) * (rho0_0 / _S134);
            u_1 = u_2;
        }
        else
        {
            u_1 = u_0;
        }
    }
    else
    {
        u_1 = u_0;
    }
    var _S135 : f32 = max(1.0f - u_1, 0.0f);
    if((_S135 <= 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    return vec2<f32>((-2.0f * bulge_0 * _S135)) * du_r0_0;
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

fn eval_material_rim_0( _S136 : u32,  _S137 : vec2<f32>,  _S138 : f32,  _S139 : vec2<f32>,  _S140 : f32,  _S141 : vec4<f32>,  _S142 : vec4<f32>,  _S143 : ptr<function, vec2<f32>>,  _S144 : ptr<function, vec2<f32>>)
{
    var _S145 : vec2<f32> = vec2<f32>(0.0f);
    (*_S143) = _S145;
    (*_S144) = _S145;
    var _S146 : vec4<f32> = materials_0[_S136].optics_0;
    var _S147 : f32 = min(max(materials_0[_S136].optics_0.z, 0.0f), _S140);
    if((_S147 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S148 : vec4<f32> = min(max(_S141, vec4<f32>(_S147)), vec4<f32>(_S140));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    var _S149 : bool;
    if(((_S142.y) > 0.0f))
    {
        _S149 = ((_S142.z) > 0.0f);
    }
    else
    {
        _S149 = false;
    }
    var taper_1 : f32;
    if(_S149)
    {
        folded_outline_grad_0(_S137, _S138, _S139, _S148, _S142, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        var g_rim_0 : vec2<f32>;
        rounded_box_grad_0(_S137, _S139, _S148, &(d_rim_0), &(g_rim_0));
        var n_rim_0 : f32 = length(g_rim_0);
        var _S150 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S151 : vec2<f32>;
        if(_S150)
        {
            _S151 = g_rim_0 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S151 = _S145;
        }
        n_unit_1 = _S151;
        if(_S150)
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
    if((s_rim_0 >= _S147))
    {
        _S149 = true;
    }
    else
    {
        _S149 = (has_grad_0 <= 0.0f);
    }
    if(_S149)
    {
        return;
    }
    var k_3 : f32 = clamp(1.0f - s_rim_0 / _S147, 0.0f, 1.0f);
    if((k_3 <= 0.0f))
    {
        return;
    }
    var c_3 : f32 = clamp(_S146.w, 0.0f, 1.0f);
    var _S152 : f32 = k_3 * k_3;
    var w_0 : f32 = mix(_S152, _S152 * k_3, c_3);
    var _S153 : vec4<f32> = materials_0[_S136].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S136].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S137, _S139, _S148, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S143) = vec2<f32>((- w_0 * taper_1)) * n_unit_1;
    (*_S144) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S153.y) * vec2<f32>((mix(k_3, _S152, 0.5f * c_3) * taper_1));
    return;
}

@fragment
fn material_glass_main( _S154 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S155 : u32 = _S154.index_7;
    var _S156 : vec4<u32> = instances_0[_S155].meta_0;
    var _S157 : u32 = ((instances_0[_S155].meta_0.w) >> (u32(8)));
    var p_2 : vec2<f32> = position_6.xy;
    var region_1 : vec4<f32> = instances_0[_S155].p1_0;
    var _S158 : vec4<f32> = instances_0[_S155].c0_0;
    var opacity_1 : f32 = instances_0[_S155].c0_0.w;
    var dither_2 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_2 = 0.0f;
    }
    else
    {
        dither_2 = instances_0[_S155].p0_0.x;
    }
    var _S159 : vec4<f32> = materials_0[_S157].grade_0;
    var vivid_1 : f32 = materials_0[_S157].grade_0.z;
    var _S160 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S155].box_0.zw;
    var centre_3 : vec2<f32> = instances_0[_S155].box_0.xy + _S160;
    var _S161 : f32 = min(_S160.x, _S160.y);
    if(!(_S161 > 0.0f))
    {
        var _S162 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S162;
    }
    var d_9 : f32;
    var _S163 : vec2<f32> = vec2<f32>(0.0f);
    var smear_1 : vec2<f32> = _S163;
    var rim_active_1 : bool;
    var g_4 : vec2<f32>;
    var q_4 : vec2<f32>;
    if((materials_0[_S157].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S157].optics_0.y;
        var band_1 : f32 = materials_0[_S157].optics_0.z;
        var scatter_1 : f32 = _S159.y;
        var rim_curve_1 : f32 = materials_0[_S157].optics_0.w;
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
        var n_5 : f32;
        if(((_S158.y) > 0.0f))
        {
            d_9 = lens_outline_0(_S154.index_7, p_2);
            const _S164 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S165 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_5 : vec2<f32> = vec2<f32>(lens_outline_0(_S154.index_7, p_2 + _S164) - lens_outline_0(_S154.index_7, p_2 - _S164), lens_outline_0(_S154.index_7, p_2 + _S165) - lens_outline_0(_S154.index_7, p_2 - _S165));
            var n_6 : f32 = length(g_5);
            if((n_6 > 0.0f))
            {
                n_5 = d_9 / n_6;
            }
            else
            {
                n_5 = d_9;
            }
            d_9 = n_5;
            n_5 = n_6;
            g_4 = g_5;
        }
        else
        {
            var _S166 : vec4<f32> = instances_0[_S155].radii_0;
            d_9 = rounded_box_0(p_2 - centre_3, _S160, instances_0[_S155].radii_0);
            var _S167 : bool;
            if(rim_active_1)
            {
                _S167 = ((- d_9) < band_1);
            }
            else
            {
                _S167 = false;
            }
            if(_S167)
            {
                const _S168 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S169 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_6 : vec2<f32> = vec2<f32>(rounded_box_0(p_2 + _S168 - centre_3, _S160, _S166) - rounded_box_0(p_2 - _S168 - centre_3, _S160, _S166), rounded_box_0(p_2 + _S169 - centre_3, _S160, _S166) - rounded_box_0(p_2 - _S169 - centre_3, _S160, _S166));
                n_5 = length(g_6);
                g_4 = g_6;
            }
            else
            {
                n_5 = 0.0f;
                g_4 = _S163;
            }
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_9) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var k_4 : f32 = clamp(1.0f - - d_9 / band_1, 0.0f, 1.0f);
            if((n_5 > 0.0f))
            {
                rim_active_1 = (k_4 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_5 : vec2<f32> = p_2 - centre_3;
                    var _S170 : f32 = local_5.x;
                    var r_corner_1 : f32;
                    if((_S170 < 0.0f))
                    {
                        if(((local_5.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S155].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S155].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_5.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S155].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S155].radii_0.z;
                        }
                    }
                    var _S171 : vec2<f32> = max(_S160 - vec2<f32>(min(r_corner_1, _S161)), _S163);
                    var _S172 : f32 = _S171.x;
                    var _S173 : f32 = _S171.y;
                    var edge_pos_1 : f32;
                    if((_S172 >= _S173))
                    {
                        if((_S172 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S170)) < _S172);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S170) / max(_S172, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S173 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_5.y)) < _S173);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_5.y) / max(_S173, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S174 : f32 = k_4 * k_4;
                    var _S175 : vec2<f32> = p_2 + g_4 / vec2<f32>(n_5) * vec2<f32>(reach_1) * vec2<f32>((mix(_S174, _S174 * k_4, rim_curve_1) * taper_2));
                    smear_1 = (vec2<f32>(0) - g_4) / vec2<f32>(n_5) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_4, _S174, 0.5f * rim_curve_1) * taper_2));
                    q_4 = _S175;
                }
                else
                {
                    var _S176 : vec2<f32> = vec2<f32>(k_4);
                    var _S177 : vec2<f32> = p_2 + g_4 / vec2<f32>(n_5) * vec2<f32>(reach_1) * _S176 * _S176;
                    smear_1 = (vec2<f32>(0) - g_4) / vec2<f32>(n_5) * vec2<f32>(scatter_1) * _S176;
                    q_4 = _S177;
                }
            }
            else
            {
                q_4 = p_2;
            }
        }
        else
        {
            q_4 = p_2;
        }
    }
    else
    {
        var local_6 : vec2<f32> = p_2 - centre_3;
        var r_true_1 : vec4<f32> = clamp(instances_0[_S155].radii_0, vec4<f32>(0.0f), vec4<f32>(_S161));
        if(((_S158.y) > 0.0f))
        {
            rim_active_1 = ((_S158.z) > 0.0f);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var dummy_u_1 : vec2<f32>;
            var dummy_h_1 : f32;
            folded_outline_grad_0(local_6, p_2.y, _S160, r_true_1, _S158, &(d_9), &(dummy_u_1), &(dummy_h_1));
        }
        else
        {
            d_9 = rounded_box_0(local_6, _S160, r_true_1);
        }
        var disp_rim_0 : vec2<f32> = _S163;
        var _S178 : f32 = materials_0[_S157].optics_0.y;
        var _S179 : bool = _S178 != 0.0f;
        if(_S179)
        {
            rim_active_1 = true;
        }
        else
        {
            rim_active_1 = ((_S159.y) > 0.0f);
        }
        if(rim_active_1)
        {
            eval_material_rim_0(_S157, local_6, p_2.y, _S160, _S161, r_true_1, _S158, &(disp_rim_0), &(smear_1));
        }
        if(_S179)
        {
            rim_active_1 = (materials_0[_S157].depth_rim_0.y) != 0.0f;
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            g_4 = eval_dome_grad_0(materials_0[_S157].depth_rim_0.y, local_6, p_2.y, _S160, _S161, _S158);
        }
        else
        {
            g_4 = _S163;
        }
        q_4 = p_2 + vec2<f32>(_S178) * (disp_rim_0 + g_4);
    }
    var slot_1 : u32 = find_page_0(_S156.y + frame_0.lens_base_0);
    var _S180 : vec2<f32> = region_1.xy;
    var _S181 : vec2<f32> = region_1.zw;
    var _S182 : vec3<f32> = sample_page_0(slot_1, (q_4 - _S180) / _S181).xyz;
    var c_4 : vec3<f32>;
    if(((dot(smear_1, smear_1)) > 0.0f))
    {
        var s_5 : i32 = i32(1);
        c_4 = _S182;
        loop
        {
            if((s_5 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_5 : vec3<f32> = c_4 + sample_page_0(slot_1, (q_4 + smear_1 * vec2<f32>((f32(s_5) / 7.0f)) - _S180) / _S181).xyz;
            s_5 = s_5 + i32(1);
            c_4 = c_5;
        }
        c_4 = c_4 / vec3<f32>(8.0f);
    }
    else
    {
        c_4 = _S182;
    }
    var _S183 : vec3<f32> = vec3<f32>(dot(c_4, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
    var coverage_1 : f32 = clamp(0.5f - d_9, 0.0f, 1.0f) * opacity_1;
    var _S184 : pixelOutput_5 = pixelOutput_5( vec4<f32>((mix(clamp(_S183 + (c_4 - _S183) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S157].tint_0.xyz, vec3<f32>(materials_0[_S157].tint_0.w)) + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(p_2), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_2 / 255.0f))) * vec3<f32>(coverage_1), coverage_1) );
    return _S184;
}
