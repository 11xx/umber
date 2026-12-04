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
fn material_opaque_main( _S193 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S194 : Out_0 = Out_0( position_5, _S193.index_6, _S193.turned_5 );
    var _S195 : u32 = _S193.index_6;
    var _S196 : u32 = instances_0[_S195].meta_0.w;
    var _S197 : u32 = (_S196 >> (u32(8)));
    var _S198 : vec2<f32> = shape_pos_0(_S193.index_6, _S194);
    var _S199 : vec4<f32> = instances_0[_S195].box_0;
    var _S200 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S195].box_0.zw;
    var centre_8 : vec2<f32> = instances_0[_S195].box_0.xy + _S200;
    var _S201 : f32 = min(_S200.x, _S200.y);
    if(!(_S201 > 0.0f))
    {
        var _S202 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S202;
    }
    var r_true_0 : vec4<f32> = clamp(instances_0[_S195].radii_0, vec4<f32>(0.0f), vec4<f32>(_S201));
    var _S203 : vec4<f32> = instances_0[_S195].c0_0;
    var _S204 : bool;
    if(((instances_0[_S195].c0_0.y) > 0.0f))
    {
        _S204 = ((_S203.z) > 0.0f);
    }
    else
    {
        _S204 = false;
    }
    var cover_5 : f32;
    if(_S204)
    {
        var d_11 : f32;
        if((materials_0[_S197].meta_1.y) != u32(0))
        {
            d_11 = lens_outline_0(_S193.index_6, _S198);
            const _S205 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S206 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_3 : f32 = length(vec2<f32>(lens_outline_0(_S193.index_6, _S198 + _S205) - lens_outline_0(_S193.index_6, _S198 - _S205), lens_outline_0(_S193.index_6, _S198 + _S206) - lens_outline_0(_S193.index_6, _S198 - _S206)));
            if((n_3 > 0.0f))
            {
                cover_5 = d_11 / n_3;
            }
            else
            {
                cover_5 = d_11;
            }
            d_11 = cover_5;
        }
        else
        {
            var dummy_u_0 : vec2<f32>;
            var dummy_h_0 : f32;
            folded_outline_grad_0(_S198 - centre_8, centre_8, _S198, _S200, r_true_0, _S203, true, ((_S196 & (u32(32)))) != u32(0), &(d_11), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_11, 0.0f, 1.0f);
    }
    else
    {
        var _S207 : f32 = min(_S199.z, _S199.w);
        cover_5 = clamp(span_over_0(min(- rounded_box_0(_S198 - centre_8, _S200, r_true_0), _S207 * 0.5f), 0.0f, _S207), 0.0f, 1.0f);
    }
    var col_0 : vec4<f32>;
    if(((_S196 & (u32(8)))) != u32(0))
    {
        col_0 = vec4<f32>(materials_0[_S197].fallback_tail_0.xyz, 1.0f);
    }
    else
    {
        col_0 = materials_0[_S197].base_colour_0;
    }
    var dither_1 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_1 = 0.0f;
    }
    else
    {
        dither_1 = instances_0[_S195].p0_0.x;
    }
    var a_14 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cover_5 * clamp(_S203.w, 0.0f, 1.0f);
    var _S208 : pixelOutput_4 = pixelOutput_4( vec4<f32>(clamp(col_0.xyz + vec3<f32>(((ig_dither_noise_0(position_5.xy) - 0.5f) * dither_1 / 255.0f)), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_14), a_14) );
    return _S208;
}

fn eval_material_glass_cover_0( input_0 : Out_0) -> f32
{
    var _S209 : u32 = input_0.index_0;
    var _S210 : u32 = instances_0[_S209].meta_0.w;
    var _S211 : u32 = (_S210 >> (u32(8)));
    var p_9 : vec2<f32> = input_0.position_0.xy;
    var _S212 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S209].box_0.zw;
    var centre_9 : vec2<f32> = instances_0[_S209].box_0.xy + _S212;
    var _S213 : f32 = min(_S212.x, _S212.y);
    if(!(_S213 > 0.0f))
    {
        return 0.0f;
    }
    var d_12 : f32;
    if((materials_0[_S211].meta_1.y) != u32(0))
    {
        var _S214 : vec4<f32> = instances_0[_S209].c0_0;
        if(((instances_0[_S209].c0_0.y) > 0.0f))
        {
            d_12 = lens_outline_0(input_0.index_0, p_9);
            const _S215 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S216 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_4 : f32 = length(vec2<f32>(lens_outline_0(input_0.index_0, p_9 + _S215) - lens_outline_0(input_0.index_0, p_9 - _S215), lens_outline_0(input_0.index_0, p_9 + _S216) - lens_outline_0(input_0.index_0, p_9 - _S216)));
            var _S217 : f32;
            if((n_4 > 0.0f))
            {
                _S217 = d_12 / n_4;
            }
            else
            {
                _S217 = d_12;
            }
            d_12 = _S217;
        }
        else
        {
            d_12 = rounded_box_0(p_9 - centre_9, _S212, instances_0[_S209].radii_0);
        }
        return clamp(0.5f - d_12, 0.0f, 1.0f) * _S214.w;
    }
    var local_3 : vec2<f32> = p_9 - centre_9;
    var r_true_1 : vec4<f32> = clamp(instances_0[_S209].radii_0, vec4<f32>(0.0f), vec4<f32>(_S213));
    var _S218 : vec4<f32> = instances_0[_S209].c0_0;
    var _S219 : bool;
    if(((instances_0[_S209].c0_0.y) > 0.0f))
    {
        _S219 = ((_S218.z) > 0.0f);
    }
    else
    {
        _S219 = false;
    }
    if(_S219)
    {
        var dummy_u_1 : vec2<f32>;
        var dummy_h_1 : f32;
        folded_outline_grad_0(local_3, centre_9, p_9, _S212, r_true_1, _S218, true, ((_S210 & (u32(32)))) != u32(0), &(d_12), &(dummy_u_1), &(dummy_h_1));
    }
    else
    {
        d_12 = rounded_box_0(local_3, _S212, r_true_1);
    }
    return clamp(0.5f - d_12, 0.0f, 1.0f) * clamp(_S218.w, 0.0f, 1.0f);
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
fn material_glass_punch_main( _S220 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S221 : Out_0 = Out_0( position_6, _S220.index_7, _S220.turned_6 );
    var _S222 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f, 0.0f, 0.0f, eval_material_glass_cover_0(_S221)) );
    return _S222;
}

fn side_edge_pos_0( coord_0 : f32,  lo_5 : f32,  hi_6 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_6 - lo_5);
    var _S223 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S223 = true;
    }
    else
    {
        _S223 = (coord_0 <= lo_5);
    }
    if(_S223)
    {
        _S223 = true;
    }
    else
    {
        _S223 = (coord_0 >= hi_6);
    }
    if(_S223)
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

fn continuous_edge_taper_0( local_4 : vec2<f32>,  half_size_8 : vec2<f32>,  r_5 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S224 : f32 = local_4.x;
    var _S225 : f32 = half_size_8.x;
    var _S226 : f32 = - _S225;
    var _S227 : f32 = r_5.x;
    var _S228 : f32 = r_5.y;
    var _S229 : f32 = r_5.w;
    var _S230 : f32 = r_5.z;
    var _S231 : f32 = local_4.y;
    var _S232 : f32 = half_size_8.y;
    var _S233 : f32 = - _S232;
    var _S234 : f32 = n_unit_0.y;
    var _S235 : f32 = max(- _S234, 0.0f);
    var _S236 : f32 = max(_S234, 0.0f);
    var _S237 : f32 = n_unit_0.x;
    var _S238 : f32 = max(- _S237, 0.0f);
    var _S239 : f32 = max(_S237, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S235 * _S235 * smoothstep01_0(side_edge_pos_0(_S224, _S226 + _S227, _S225 - _S228)) + _S236 * _S236 * smoothstep01_0(side_edge_pos_0(_S224, _S226 + _S229, _S225 - _S230)) + _S238 * _S238 * smoothstep01_0(side_edge_pos_0(_S231, _S233 + _S227, _S232 - _S229)) + _S239 * _S239 * smoothstep01_0(side_edge_pos_0(_S231, _S233 + _S228, _S232 - _S230)), 0.0f, 1.0f);
}

fn eval_dome_disp_0( rb_0 : f32,  local_5 : vec2<f32>,  py_2 : f32,  half_size_9 : vec2<f32>,  rho0_0 : f32,  fold_info_8 : vec4<f32>) -> vec2<f32>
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
    var d_13 : vec2<f32> = local_5;
    var _S240 : f32 = half_size_9.x;
    var _S241 : f32 = half_size_9.y;
    if((_S240 >= _S241))
    {
        var half_spine_0 : f32 = _S240 - _S241;
        d_13[i32(0)] = d_13[i32(0)] - clamp(d_13.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S241 - _S240;
        d_13[i32(1)] = d_13[i32(1)] - clamp(d_13.y, - half_spine_1, half_spine_1);
    }
    var n_5 : vec2<f32> = d_13 / vec2<f32>(rho0_0);
    var u_2 : f32 = dot(n_5, n_5);
    var _S242 : f32 = fold_info_8.y;
    if((_S242 > 0.0f))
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
        var wr_0 : f32 = clamp(_S242 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        if(dd_fold_safe_0(py_2, fold_info_8))
        {
            var w_1 : vec2<f32>;
            var w1_2 : vec2<f32>;
            var omt2_3 : vec2<f32>;
            var abs_t_1 : f32;
            var sgn_1 : f32;
            var _S243 : bool = dd_fold_eval_0(py_2, fold_info_8, &(w_1), &(w1_2), &(omt2_3), &(abs_t_1), &(sgn_1));
            if(_S243)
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
            has_fold_t_0 = _S243;
        }
        else
        {
            var df_3 : f32 = py_2 - fold_info_8.x;
            var _S244 : f32 = fold_info_8.z;
            var _S245 : bool = ((abs(df_3)) < _S244);
            if(_S245)
            {
                var t_10 : f32 = df_3 / _S244;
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
            has_fold_t_0 = _S245;
        }
    }
    else
    {
        has_fold_t_0 = false;
        fold_num_0 = 0.0f;
        u_3 = u_2;
    }
    var _S246 : f32 = max(1.0f - u_3, 0.0f);
    if((_S246 <= 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var s_9 : f32 = -2.0f * rb_0 * _S246;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_9)) * n_5;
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
    var _S247 : f32;
    if((x_2 <= 0.040449999272823334f))
    {
        _S247 = x_2 / 12.920000076293945f;
    }
    else
    {
        _S247 = pow((x_2 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S247;
}

fn mat_srgb_to_linear_0( c_7 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_srgb_to_linear_ch_0(c_7.x), mat_srgb_to_linear_ch_0(c_7.y), mat_srgb_to_linear_ch_0(c_7.z));
}

fn mat_linear_to_srgb_ch_0( c_8 : f32) -> f32
{
    var x_3 : f32 = clamp(c_8, 0.0f, 1.0f);
    var _S248 : f32;
    if((x_3 <= 0.0031308000907301903f))
    {
        _S248 = x_3 * 12.920000076293945f;
    }
    else
    {
        _S248 = 1.0549999475479126f * pow(x_3, 0.4166666567325592f) - 0.054999999701976776f;
    }
    return _S248;
}

fn mat_linear_to_srgb_0( c_9 : vec3<f32>) -> vec3<f32>
{
    return vec3<f32>(mat_linear_to_srgb_ch_0(c_9.x), mat_linear_to_srgb_ch_0(c_9.y), mat_linear_to_srgb_ch_0(c_9.z));
}

fn sample_material_backdrop_0( _S249 : u32,  _S250 : vec2<f32>,  _S251 : vec2<f32>) -> vec4<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S249].meta_0.y + frame_0.lens_base_0);
    var _S252 : vec2<f32> = instances_0[_S249].p1_0.xy;
    var _S253 : vec2<f32> = instances_0[_S249].p1_0.zw;
    var _S254 : vec4<f32> = sample_page_0(slot_1, (_S250 - _S252) / _S253);
    var c_10 : vec4<f32>;
    if(((dot(_S251, _S251)) > 0.0f))
    {
        var s_10 : i32 = i32(1);
        c_10 = _S254;
        loop
        {
            if((s_10 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_11 : vec4<f32> = c_10 + sample_page_0(slot_1, (_S250 + _S251 * vec2<f32>((f32(s_10) / 7.0f)) - _S252) / _S253);
            s_10 = s_10 + i32(1);
            c_10 = c_11;
        }
        c_10 = c_10 / vec4<f32>(8.0f);
    }
    else
    {
        c_10 = _S254;
    }
    return c_10;
}

fn eval_material_rim_0( _S255 : u32,  _S256 : vec2<f32>,  _S257 : vec2<f32>,  _S258 : vec2<f32>,  _S259 : vec2<f32>,  _S260 : f32,  _S261 : vec4<f32>,  _S262 : vec4<f32>,  _S263 : ptr<function, vec2<f32>>,  _S264 : ptr<function, vec2<f32>>)
{
    var _S265 : vec2<f32> = vec2<f32>(0.0f);
    (*_S263) = _S265;
    (*_S264) = _S265;
    var _S266 : vec4<f32> = materials_0[_S255].optics_0;
    var _S267 : f32 = min(max(materials_0[_S255].optics_0.z, 0.0f), _S260);
    if((_S267 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S268 : vec4<f32> = min(max(_S261, vec4<f32>(_S267)), vec4<f32>(_S260));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    var _S269 : bool;
    if(((_S262.y) > 0.0f))
    {
        _S269 = ((_S262.z) > 0.0f);
    }
    else
    {
        _S269 = false;
    }
    var taper_1 : f32;
    if(_S269)
    {
        folded_outline_grad_0(_S256, _S257, _S258, _S259, _S268, _S262, false, false, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        var g_rim_0 : vec2<f32>;
        rounded_box_grad_0(_S256, _S259, _S268, &(d_rim_0), &(g_rim_0));
        var n_rim_0 : f32 = length(g_rim_0);
        var _S270 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S271 : vec2<f32>;
        if(_S270)
        {
            _S271 = g_rim_0 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S271 = _S265;
        }
        n_unit_1 = _S271;
        if(_S270)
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
    if((s_rim_0 >= _S267))
    {
        _S269 = true;
    }
    else
    {
        _S269 = (has_grad_0 <= 0.0f);
    }
    if(_S269)
    {
        return;
    }
    var k_4 : f32 = clamp(1.0f - s_rim_0 / _S267, 0.0f, 1.0f);
    if((k_4 <= 0.0f))
    {
        return;
    }
    var c_12 : f32 = clamp(_S266.w, 0.0f, 1.0f);
    var _S272 : f32 = k_4 * k_4;
    var w_2 : f32 = mix(_S272, _S272 * k_4, c_12);
    var _S273 : vec4<f32> = materials_0[_S255].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S255].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S256, _S259, _S268, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S263) = vec2<f32>((- w_2 * taper_1)) * n_unit_1;
    (*_S264) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S273.y) * vec2<f32>((mix(k_4, _S272, 0.5f * c_12) * taper_1));
    return;
}

fn eval_material_glass_0( input_1 : Out_0,  out_premul_0 : ptr<function, vec4<f32>>,  out_cover_0 : ptr<function, f32>)
{
    var _S274 : u32 = input_1.index_0;
    var _S275 : u32 = instances_0[_S274].meta_0.w;
    var _S276 : u32 = (_S275 >> (u32(8)));
    var p_10 : vec2<f32> = input_1.position_0.xy;
    var _S277 : vec4<f32> = instances_0[_S274].c0_0;
    var opacity_1 : f32 = instances_0[_S274].c0_0.w;
    var dither_2 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_2 = 0.0f;
    }
    else
    {
        dither_2 = instances_0[_S274].p0_0.x;
    }
    var _S278 : vec4<f32> = materials_0[_S276].grade_0;
    var vivid_1 : f32 = materials_0[_S276].grade_0.z;
    var _S279 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S274].box_0.zw;
    var centre_10 : vec2<f32> = instances_0[_S274].box_0.xy + _S279;
    var _S280 : f32 = min(_S279.x, _S279.y);
    if(!(_S280 > 0.0f))
    {
        (*out_premul_0) = vec4<f32>(0.0f);
        (*out_cover_0) = 0.0f;
        return;
    }
    var _S281 : vec4<u32> = materials_0[_S276].meta_1;
    var d_14 : f32;
    var rim_active_1 : bool;
    if((materials_0[_S276].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S276].optics_0.y;
        var band_1 : f32 = materials_0[_S276].optics_0.z;
        var scatter_1 : f32 = _S278.y;
        var rim_curve_1 : f32 = materials_0[_S276].optics_0.w;
        var _S282 : vec2<f32> = vec2<f32>(0.0f);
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
        var n_6 : f32;
        var g_4 : vec2<f32>;
        if(((_S277.y) > 0.0f))
        {
            var _S283 : f32 = lens_outline_0(input_1.index_0, p_10);
            const _S284 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S285 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_5 : vec2<f32> = vec2<f32>(lens_outline_0(input_1.index_0, p_10 + _S284) - lens_outline_0(input_1.index_0, p_10 - _S284), lens_outline_0(input_1.index_0, p_10 + _S285) - lens_outline_0(input_1.index_0, p_10 - _S285));
            var n_7 : f32 = length(g_5);
            if((n_7 > 0.0f))
            {
                d_14 = _S283 / n_7;
            }
            else
            {
                d_14 = _S283;
            }
            n_6 = n_7;
            g_4 = g_5;
        }
        else
        {
            var _S286 : vec4<f32> = instances_0[_S274].radii_0;
            var d_15 : f32 = rounded_box_0(p_10 - centre_10, _S279, instances_0[_S274].radii_0);
            var _S287 : bool;
            if(rim_active_1)
            {
                _S287 = ((- d_15) < band_1);
            }
            else
            {
                _S287 = false;
            }
            if(_S287)
            {
                const _S288 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S289 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_6 : vec2<f32> = vec2<f32>(rounded_box_0(p_10 + _S288 - centre_10, _S279, _S286) - rounded_box_0(p_10 - _S288 - centre_10, _S279, _S286), rounded_box_0(p_10 + _S289 - centre_10, _S279, _S286) - rounded_box_0(p_10 - _S289 - centre_10, _S279, _S286));
                d_14 = length(g_6);
                g_4 = g_6;
            }
            else
            {
                d_14 = 0.0f;
                g_4 = _S282;
            }
            var _S290 : f32 = d_14;
            d_14 = d_15;
            n_6 = _S290;
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_14) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        var q_6 : vec2<f32>;
        var smear_1 : vec2<f32>;
        if(rim_active_1)
        {
            var k_5 : f32 = clamp(1.0f - - d_14 / band_1, 0.0f, 1.0f);
            if((n_6 > 0.0f))
            {
                rim_active_1 = (k_5 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_6 : vec2<f32> = p_10 - centre_10;
                    var _S291 : f32 = local_6.x;
                    var r_corner_1 : f32;
                    if((_S291 < 0.0f))
                    {
                        if(((local_6.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S274].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S274].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_6.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S274].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S274].radii_0.z;
                        }
                    }
                    var _S292 : vec2<f32> = max(_S279 - vec2<f32>(min(r_corner_1, _S280)), _S282);
                    var _S293 : f32 = _S292.x;
                    var _S294 : f32 = _S292.y;
                    var edge_pos_1 : f32;
                    if((_S293 >= _S294))
                    {
                        if((_S293 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S291)) < _S293);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S291) / max(_S293, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S294 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_6.y)) < _S294);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_6.y) / max(_S294, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S295 : f32 = k_5 * k_5;
                    var _S296 : vec2<f32> = (vec2<f32>(0) - g_4) / vec2<f32>(n_6) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_5, _S295, 0.5f * rim_curve_1) * taper_2));
                    q_6 = p_10 + g_4 / vec2<f32>(n_6) * vec2<f32>(reach_1) * vec2<f32>((mix(_S295, _S295 * k_5, rim_curve_1) * taper_2));
                    smear_1 = _S296;
                }
                else
                {
                    var _S297 : vec2<f32> = vec2<f32>(k_5);
                    var _S298 : vec2<f32> = (vec2<f32>(0) - g_4) / vec2<f32>(n_6) * vec2<f32>(scatter_1) * _S297;
                    q_6 = p_10 + g_4 / vec2<f32>(n_6) * vec2<f32>(reach_1) * _S297 * _S297;
                    smear_1 = _S298;
                }
            }
            else
            {
                q_6 = p_10;
                smear_1 = _S282;
            }
        }
        else
        {
            q_6 = p_10;
            smear_1 = _S282;
        }
        var c_13 : vec3<f32> = sample_material_backdrop_0(input_1.index_0, q_6, smear_1).xyz;
        var _S299 : vec3<f32> = vec3<f32>(dot(c_13, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        var c_14 : vec3<f32> = mix(clamp(_S299 + (c_13 - _S299) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S276].tint_0.xyz, vec3<f32>(materials_0[_S276].tint_0.w)) + vec3<f32>(((ig_dither_noise_0(p_10) - 0.5f) * dither_2 / 255.0f));
        var coverage_1 : f32 = clamp(0.5f - d_14, 0.0f, 1.0f) * opacity_1;
        (*out_cover_0) = coverage_1;
        (*out_premul_0) = vec4<f32>(c_14 * vec3<f32>(coverage_1), coverage_1);
        return;
    }
    var local_7 : vec2<f32> = p_10 - centre_10;
    var _S300 : vec4<f32> = vec4<f32>(0.0f);
    var r_true_2 : vec4<f32> = clamp(instances_0[_S274].radii_0, _S300, vec4<f32>(_S280));
    var d_16 : f32;
    if(((_S277.y) > 0.0f))
    {
        rim_active_1 = ((_S277.z) > 0.0f);
    }
    else
    {
        rim_active_1 = false;
    }
    if(rim_active_1)
    {
        var dummy_u_2 : vec2<f32>;
        var dummy_h_2 : f32;
        folded_outline_grad_0(local_7, centre_10, p_10, _S279, r_true_2, _S277, true, ((_S275 & (u32(32)))) != u32(0), &(d_16), &(dummy_u_2), &(dummy_h_2));
    }
    else
    {
        d_16 = rounded_box_0(local_7, _S279, r_true_2);
    }
    var _S301 : vec2<f32> = vec2<f32>(0.0f);
    var disp_rim_0 : vec2<f32> = _S301;
    var smear_2 : vec2<f32> = _S301;
    var _S302 : f32 = materials_0[_S276].optics_0.y;
    if(_S302 != 0.0f)
    {
        rim_active_1 = true;
    }
    else
    {
        rim_active_1 = ((_S278.y) > 0.0f);
    }
    if(rim_active_1)
    {
        eval_material_rim_0(_S276, local_7, centre_10, p_10, _S279, _S280, r_true_2, _S277, &(disp_rim_0), &(smear_2));
    }
    var q_7 : vec2<f32> = p_10 + vec2<f32>(_S302) * disp_rim_0 + eval_dome_disp_0((bitcast<f32>((_S281.z))), local_7, p_10.y, _S279, _S280, _S277);
    var cover_6 : f32 = clamp(0.5f - d_16, 0.0f, 1.0f) * clamp(opacity_1, 0.0f, 1.0f);
    (*out_cover_0) = cover_6;
    var _S303 : vec4<f32> = sample_material_backdrop_0(input_1.index_0, q_7, smear_2);
    var tra_0 : f32 = clamp(_S303.w, 0.0f, 1.0f);
    var tint_1 : vec4<f32> = clamp(materials_0[_S276].tint_0, _S300, vec4<f32>(1.0f));
    var ta_0 : f32 = tint_1.w;
    var _S304 : vec4<f32> = materials_0[_S276].base_colour_0;
    var f_a_0 : f32 = (1.0f - clamp(materials_0[_S276].surface_0.z, 0.0f, 1.0f)) * clamp(materials_0[_S276].base_colour_0.w, 0.0f, 1.0f);
    var noise_0 : f32 = (ig_dither_noise_0(p_10) - 0.5f) * dither_2 / 255.0f;
    var srgb_0 : vec3<f32>;
    var trgb_lin_0 : vec3<f32>;
    var enc_0 : vec3<f32>;
    if((((_S281.x) & (u32(1)))) != u32(0))
    {
        var _S305 : vec3<f32> = vec3<f32>(0.0f);
        if((tra_0 > 9.99999997475242708e-07f))
        {
            var _S306 : vec3<f32> = vec3<f32>(tra_0);
            var _S307 : vec3<f32> = vec3<f32>(1.0f);
            var st_0 : vec3<f32> = clamp(_S303.xyz / _S306, _S305, _S307);
            var _S308 : vec3<f32> = vec3<f32>(dot(st_0, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
            srgb_0 = clamp(_S308 + (st_0 - _S308) * vec3<f32>((1.0f + vivid_1)), _S305, _S307) * _S306;
        }
        else
        {
            srgb_0 = _S305;
        }
        var _S309 : f32 = 1.0f - ta_0;
        var srgb_1 : vec3<f32> = tint_1.xyz * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S309);
        var tra_1 : f32 = clamp(ta_0 + tra_0 * _S309, 0.0f, 1.0f);
        if((f_a_0 > 0.0f))
        {
            if((tra_1 > 9.99999997475242708e-07f))
            {
                var _S310 : vec3<f32> = vec3<f32>(tra_1);
                trgb_lin_0 = mat_srgb_to_linear_0(srgb_1 / _S310) * _S310;
            }
            else
            {
                trgb_lin_0 = _S305;
            }
            var _S311 : f32 = 1.0f - f_a_0;
            var body_lin_0 : vec3<f32> = mat_srgb_to_linear_0(clamp(_S304.xyz, _S305, vec3<f32>(1.0f))) * vec3<f32>(f_a_0) + vec3<f32>(_S311) * trgb_lin_0;
            var sa_0 : f32 = clamp(f_a_0 + _S311 * tra_1, 0.0f, 1.0f);
            if((sa_0 > 9.99999997475242708e-07f))
            {
                var _S312 : vec3<f32> = vec3<f32>(sa_0);
                enc_0 = mat_linear_to_srgb_0(body_lin_0 / _S312) * _S312;
            }
            else
            {
                enc_0 = _S305;
            }
            (*out_premul_0) = vec4<f32>(clamp(enc_0 + vec3<f32>((noise_0 * sa_0)), _S305, vec3<f32>(sa_0)) * vec3<f32>(cover_6), sa_0 * cover_6);
        }
        else
        {
            (*out_premul_0) = vec4<f32>(clamp(srgb_1 + vec3<f32>((noise_0 * tra_1)), _S305, vec3<f32>(tra_1)) * vec3<f32>(cover_6), tra_1 * cover_6);
        }
        return;
    }
    var _S313 : vec3<f32> = vec3<f32>(0.0f);
    if((tra_0 > 9.99999997475242708e-07f))
    {
        var _S314 : vec3<f32> = vec3<f32>(tra_0);
        var st_1 : vec3<f32> = _S303.xyz / _S314;
        var _S315 : vec3<f32> = vec3<f32>(dot(st_1, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
        srgb_0 = max(_S315 + (st_1 - _S315) * vec3<f32>((1.0f + vivid_1)), _S313) * _S314;
    }
    else
    {
        srgb_0 = _S313;
    }
    var _S316 : f32 = 1.0f - ta_0;
    var trgb_0 : vec3<f32> = mat_srgb_to_linear_0(tint_1.xyz) * vec3<f32>(ta_0) + srgb_0 * vec3<f32>(_S316);
    var tra_2 : f32 = clamp(ta_0 + tra_0 * _S316, 0.0f, 1.0f);
    if((f_a_0 > 0.0f))
    {
        var _S317 : f32 = 1.0f - f_a_0;
        var _S318 : vec3<f32> = mat_srgb_to_linear_0(clamp(_S304.xyz, _S313, vec3<f32>(1.0f))) * vec3<f32>(f_a_0) + vec3<f32>(_S317) * trgb_0;
        d_14 = clamp(f_a_0 + _S317 * tra_2, 0.0f, 1.0f);
        trgb_lin_0 = _S318;
    }
    else
    {
        d_14 = tra_2;
        trgb_lin_0 = trgb_0;
    }
    if((d_14 > 9.99999997475242708e-07f))
    {
        enc_0 = mat_linear_to_srgb_0(trgb_lin_0 / vec3<f32>(d_14)) * vec3<f32>(d_14);
    }
    else
    {
        enc_0 = _S313;
    }
    (*out_premul_0) = vec4<f32>(clamp(enc_0 + vec3<f32>((noise_0 * d_14)), _S313, vec3<f32>(d_14)) * vec3<f32>(cover_6), d_14 * cover_6);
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
fn material_glass_main( _S319 : pixelInput_6, @builtin(position) position_7 : vec4<f32>) -> pixelOutput_6
{
    var _S320 : Out_0 = Out_0( position_7, _S319.index_8, _S319.turned_7 );
    var premul_0 : vec4<f32>;
    var cover_7 : f32;
    eval_material_glass_0(_S320, &(premul_0), &(cover_7));
    var _S321 : pixelOutput_6 = pixelOutput_6( premul_0 );
    return _S321;
}
