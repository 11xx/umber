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
    if(((max(max(abs(y_1), abs(fold_info_0.x)), max(fold_info_0.y, _S94))) <= 9.99999986991104e+14f))
    {
        _S95 = (_S94 >= 1.00000000362749373e-15f);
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

fn dd_ge_zero_0( a_8 : vec2<f32>) -> bool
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
            _S97 = ((a_8.y) >= 0.0f);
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

fn dd_fold_waist_0( y_2 : f32,  fold_info_1 : vec4<f32>) -> vec2<f32>
{
    var df_0 : vec2<f32> = dd_sub_0(dd_from_0(y_2), dd_from_0(fold_info_1.x));
    var _S101 : f32 = df_0.x;
    var _S102 : bool;
    if((_S101 < 0.0f))
    {
        _S102 = true;
    }
    else
    {
        if(_S101 == 0.0f)
        {
            _S102 = ((df_0.y) < 0.0f);
        }
        else
        {
            _S102 = false;
        }
    }
    var adf_0 : vec2<f32>;
    if(_S102)
    {
        adf_0 = vec2<f32>(- _S101, - df_0.y);
    }
    else
    {
        adf_0 = df_0;
    }
    var _S103 : vec2<f32> = dd_from_0(fold_info_1.z);
    if(dd_ge_zero_0(dd_sub_0(adf_0, _S103)))
    {
        return vec2<f32>(0.0f);
    }
    var dt_0 : vec2<f32> = dd_div_0(df_0, _S103);
    var omt2_0 : vec2<f32> = dd_sub_0(dd_from_0(1.0f), dd_mul_0(dt_0, dt_0));
    return dd_mul_0(dd_from_0(fold_info_1.y), dd_mul_0(omt2_0, omt2_0));
}

fn dd_gt_zero_0( a_12 : vec2<f32>) -> bool
{
    var _S104 : f32 = a_12.x;
    var _S105 : bool;
    if((_S104 > 0.0f))
    {
        _S105 = true;
    }
    else
    {
        if(_S104 == 0.0f)
        {
            _S105 = ((a_12.y) > 0.0f);
        }
        else
        {
            _S105 = false;
        }
    }
    return _S105;
}

fn folded_peak_t_dd_0( span_0 : f32,  waist_0 : f32) -> vec2<f32>
{
    const t_mid_0 : vec2<f32> = vec2<f32>(0.57735025882720947f, 1.03624167024918279e-08f);
    const g_max_0 : vec2<f32> = vec2<f32>(0.38490018248558044f, -3.02582980893362219e-09f);
    var _S106 : bool;
    if(((max(span_0, waist_0)) <= 9.99999986991104e+14f))
    {
        _S106 = ((min(span_0, waist_0)) >= 1.00000000362749373e-15f);
    }
    else
    {
        _S106 = false;
    }
    var i_0 : i32;
    if(!_S106)
    {
        var target_0 : f32 = span_0 / (4.0f * waist_0);
        if((target_0 > 0.0f))
        {
            _S106 = (target_0 < 0.38490018248558044f);
        }
        else
        {
            _S106 = false;
        }
        if(!_S106)
        {
            return dd_from_0(1.0f);
        }
        var lo_2 : f32 = 0.57735025882720947f;
        var hi_2 : f32 = 1.0f;
        i_0 = i32(0);
        loop
        {
            if((i_0 < i32(20)))
            {
            }
            else
            {
                break;
            }
            var mid_0 : f32 = 0.5f * (lo_2 + hi_2);
            if(((mid_0 * (1.0f - mid_0 * mid_0)) > target_0))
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
    var target_1 : vec2<f32> = dd_div_0(dd_from_0(span_0), dd_from_0(4.0f * waist_0));
    if(!dd_gt_zero_0(target_1))
    {
        _S106 = true;
    }
    else
    {
        _S106 = !dd_gt_zero_0(dd_sub_0(g_max_0, target_1));
    }
    if(_S106)
    {
        return dd_from_0(1.0f);
    }
    var _S107 : vec2<f32> = dd_from_0(1.0f);
    var lo_3 : vec2<f32> = t_mid_0;
    var hi_3 : vec2<f32> = _S107;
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
        var mid_1 : vec2<f32> = vec2<f32>(0.5f) * dd_add_0(lo_3, hi_3);
        if(dd_gt_zero_0(dd_sub_0(dd_mul_0(mid_1, dd_sub_0(_S107, dd_mul_0(mid_1, mid_1))), target_1)))
        {
            lo_3 = mid_1;
        }
        else
        {
            hi_3 = mid_1;
        }
        i_0 = i_0 + i32(1);
    }
    return vec2<f32>(0.5f) * dd_add_0(lo_3, hi_3);
}

fn folded_build_crit_0( p_4 : vec2<f32>,  lo_4 : f32,  hi_4 : f32,  centre_2 : vec2<f32>,  half_size_2 : vec2<f32>,  radii_3 : vec4<f32>,  fold_info_2 : vec4<f32>,  crit_0 : ptr<function, array<f32, i32(21)>>)
{
    var _S108 : f32 = half_size_2.x;
    var _S109 : f32 = half_size_2.y;
    var r_4 : vec4<f32> = clamp(radii_3, vec4<f32>(0.0f), vec4<f32>(min(_S108, _S109)));
    var _S110 : f32 = fold_info_2.z;
    var _S111 : f32 = fold_info_2.y;
    var t_peak_0 : vec2<f32> = folded_peak_t_dd_0(_S110, _S111);
    var _S112 : f32 = fold_info_2.x;
    var _S113 : f32 = _S110 * t_peak_0.x;
    var _S114 : f32 = _S112 - _S113;
    var _S115 : f32 = _S112 + _S113;
    var _S116 : bool;
    if(((max(abs(_S112), _S110)) <= 9.99999986991104e+14f))
    {
        _S116 = (_S110 >= 1.00000000362749373e-15f);
    }
    else
    {
        _S116 = false;
    }
    var peak_lo_0 : f32;
    var peak_hi_0 : f32;
    if(_S116)
    {
        var span_tp_0 : vec2<f32> = dd_mul_0(dd_from_0(_S110), t_peak_0);
        var _S117 : vec2<f32> = dd_from_0(_S112);
        var _S118 : f32 = dd_add_0(_S117, span_tp_0).x;
        peak_lo_0 = dd_sub_0(_S117, span_tp_0).x;
        peak_hi_0 = _S118;
    }
    else
    {
        peak_lo_0 = _S114;
        peak_hi_0 = _S115;
    }
    if((_S111 > _S108))
    {
        _S116 = (_S108 >= 0.0f);
    }
    else
    {
        _S116 = false;
    }
    var t_width_0 : f32;
    if(_S116)
    {
        var inner_0 : f32 = 1.0f - sqrt(_S108 / _S111);
        if((inner_0 > 0.0f))
        {
            t_width_0 = sqrt(inner_0);
        }
        else
        {
            t_width_0 = 0.0f;
        }
    }
    else
    {
        t_width_0 = 1.0f;
    }
    var rem_x_0 : f32 = _S108 - abs(p_4.x - centre_2.x);
    if((rem_x_0 > 0.0f))
    {
        _S116 = (rem_x_0 < _S111);
    }
    else
    {
        _S116 = false;
    }
    var t_dx0_0 : f32;
    if(_S116)
    {
        var inner_1 : f32 = 1.0f - sqrt(rem_x_0 / _S111);
        if((inner_1 > 0.0f))
        {
            t_dx0_0 = sqrt(inner_1);
        }
        else
        {
            t_dx0_0 = 0.0f;
        }
    }
    else
    {
        t_dx0_0 = 1.0f;
    }
    var sh_y_0 : f32;
    if((_S109 > _S108))
    {
        sh_y_0 = _S109 - _S108;
    }
    else
    {
        sh_y_0 = 0.0f;
    }
    (*crit_0)[i32(0)] = p_4.y;
    var _S119 : f32 = centre_2.y;
    (*crit_0)[i32(1)] = _S119;
    (*crit_0)[i32(2)] = _S119 - sh_y_0;
    (*crit_0)[i32(3)] = _S119 + sh_y_0;
    (*crit_0)[i32(4)] = _S112;
    (*crit_0)[i32(5)] = _S112 - _S110;
    (*crit_0)[i32(6)] = _S112 + _S110;
    var _S120 : f32 = _S110 * 0.57735025882720947f;
    (*crit_0)[i32(7)] = _S112 - _S120;
    (*crit_0)[i32(8)] = _S112 + _S120;
    (*crit_0)[i32(9)] = peak_lo_0;
    (*crit_0)[i32(10)] = peak_hi_0;
    var _S121 : f32 = _S110 * t_width_0;
    (*crit_0)[i32(11)] = _S112 - _S121;
    (*crit_0)[i32(12)] = _S112 + _S121;
    var _S122 : f32 = _S110 * t_dx0_0;
    (*crit_0)[i32(13)] = _S112 - _S122;
    (*crit_0)[i32(14)] = _S112 + _S122;
    (*crit_0)[i32(15)] = _S119 - (_S109 - r_4.x);
    (*crit_0)[i32(16)] = _S119 - (_S109 - r_4.y);
    (*crit_0)[i32(17)] = _S119 + (_S109 - r_4.z);
    (*crit_0)[i32(18)] = _S119 + (_S109 - r_4.w);
    (*crit_0)[i32(19)] = lo_4;
    (*crit_0)[i32(20)] = hi_4;
    return;
}

fn folded_side_ext_dd_0( ay_dd_0 : vec2<f32>,  half_x_0 : f32,  half_y_0 : f32,  r_s_0 : f32,  w_dd_0 : vec2<f32>) -> f32
{
    var _S123 : vec2<f32> = dd_from_0(r_s_0);
    var qy_dd_0 : vec2<f32> = dd_sub_0(ay_dd_0, dd_sub_0(dd_from_0(half_y_0), _S123));
    if(!dd_gt_zero_0(qy_dd_0))
    {
        var slack_0 : vec2<f32> = dd_sub_0(dd_from_0(half_x_0), w_dd_0);
        var _S124 : f32;
        if(dd_ge_zero_0(slack_0))
        {
            _S124 = max(slack_0.x, 0.0f);
        }
        else
        {
            _S124 = -1.0f;
        }
        return _S124;
    }
    var rw_dd_0 : vec2<f32> = dd_sub_0(_S123, w_dd_0);
    var slack_1 : vec2<f32> = dd_sub_0(rw_dd_0, qy_dd_0);
    if(!dd_ge_zero_0(slack_1))
    {
        return -1.0f;
    }
    return half_x_0 - r_s_0 + sqrt(max(slack_1.x, 0.0f) * max(dd_add_0(rw_dd_0, qy_dd_0).x, 0.0f));
}

fn folded_row_dist_0( px_0 : f32,  py_0 : f32,  y_3 : f32,  centre_3 : vec2<f32>,  half_size_3 : vec2<f32>,  radii_4 : vec4<f32>,  fold_info_3 : vec4<f32>) -> f32
{
    var _S125 : f32 = half_size_3.x;
    var _S126 : f32 = half_size_3.y;
    var _S127 : f32 = min(_S125, _S126);
    var use_dd_0 : bool;
    if(dd_fold_safe_0(y_3, fold_info_3))
    {
        use_dd_0 = ((max(max(abs(centre_3.y), _S126), _S125)) <= 9.99999986991104e+14f);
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
        var w_dd_1 : vec2<f32> = dd_fold_waist_0(y_3, fold_info_3);
        var ly_dd_0 : vec2<f32> = dd_sub_0(dd_from_0(y_3), dd_from_0(centre_3.y));
        var _S128 : f32 = ly_dd_0.x;
        var neg_ly_0 : bool;
        if((_S128 < 0.0f))
        {
            neg_ly_0 = true;
        }
        else
        {
            if(_S128 == 0.0f)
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
            ay_dd_1 = vec2<f32>(- _S128, - ly_dd_0.y);
        }
        else
        {
            ay_dd_1 = ly_dd_0;
        }
        if(!dd_ge_zero_0(dd_sub_0(dd_sub_0(dd_from_0(_S126), ay_dd_1), w_dd_1)))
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
        var r_l_0 : f32 = clamp(dx_0, 0.0f, _S127);
        if(neg_ly_0)
        {
            dx_0 = radii_4.y;
        }
        else
        {
            dx_0 = radii_4.z;
        }
        var _S129 : f32 = folded_side_ext_dd_0(ay_dd_1, _S125, _S126, clamp(dx_0, 0.0f, _S127), w_dd_1);
        ext_l_0 = folded_side_ext_dd_0(ay_dd_1, _S125, _S126, r_l_0, w_dd_1);
        ext_r_0 = _S129;
    }
    else
    {
        var df_1 : f32 = y_3 - fold_info_3.x;
        var _S130 : f32 = fold_info_3.z;
        if(((abs(df_1)) < _S130))
        {
            var dt_1 : f32 = df_1 / _S130;
            var omt2_1 : f32 = 1.0f - dt_1 * dt_1;
            dx_0 = fold_info_3.y * omt2_1 * omt2_1;
        }
        else
        {
            dx_0 = 0.0f;
        }
        var ly_0 : f32 = y_3 - centre_3.y;
        var ay_0 : f32 = abs(ly_0);
        if((ay_0 > (_S126 - dx_0)))
        {
            return 1.0e+09f;
        }
        var _S131 : bool = (ly_0 < 0.0f);
        if(_S131)
        {
            ext_l_0 = radii_4.x;
        }
        else
        {
            ext_l_0 = radii_4.w;
        }
        var r_l_1 : f32 = clamp(ext_l_0, 0.0f, _S127);
        if(_S131)
        {
            ext_l_0 = radii_4.y;
        }
        else
        {
            ext_l_0 = radii_4.z;
        }
        var r_r_0 : f32 = clamp(ext_l_0, 0.0f, _S127);
        var _S132 : f32 = _S126 - r_l_1;
        if((ay_0 <= _S132))
        {
            if((_S125 >= dx_0))
            {
                ext_l_0 = _S125 - dx_0;
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        else
        {
            var qy_0 : f32 = ay_0 - _S132;
            var rw_0 : f32 = r_l_1 - dx_0;
            if((rw_0 >= qy_0))
            {
                ext_l_0 = _S125 - r_l_1 + sqrt(max((rw_0 - qy_0) * (rw_0 + qy_0), 0.0f));
            }
            else
            {
                ext_l_0 = -1.0f;
            }
        }
        var _S133 : f32 = _S126 - r_r_0;
        if((ay_0 <= _S133))
        {
            if((_S125 >= dx_0))
            {
                ext_r_0 = _S125 - dx_0;
            }
            else
            {
                ext_r_0 = -1.0f;
            }
        }
        else
        {
            var qy_1 : f32 = ay_0 - _S133;
            var rw_1 : f32 = r_r_0 - dx_0;
            if((rw_1 >= qy_1))
            {
                ext_r_0 = _S125 - r_r_0 + sqrt(max((rw_1 - qy_1) * (rw_1 + qy_1), 0.0f));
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
        var _S134 : f32 = - ext_l_0;
        if((lx_0 < _S134))
        {
            dx_0 = _S134 - lx_0;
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
    var _S135 : f32 = b_8 - a_13;
    if((_S135 <= 9.99999997475242708e-07f))
    {
        return min(fa_0, fb_0);
    }
    var _S136 : f32 = 0.6180340051651001f * _S135;
    var c_3 : f32 = b_8 - _S136;
    var d_7 : f32 = a_13 + _S136;
    var fc_0 : f32 = folded_row_dist_0(px_1, py_1, c_3, centre_4, half_size_4, radii_5, fold_info_4);
    var fd_0 : f32 = folded_row_dist_0(px_1, py_1, d_7, centre_4, half_size_4, radii_5, fold_info_4);
    var _S137 : f32 = min(min(fa_0, fb_0), min(fc_0, fd_0));
    var fc_1 : f32 = fc_0;
    var fd_1 : f32 = fd_0;
    var _S138 : f32 = fa_0;
    var _S139 : f32 = fb_0;
    var d_8 : f32 = d_7;
    var c_4 : f32 = c_3;
    var _S140 : f32 = a_13;
    var _S141 : f32 = b_8;
    var best_0 : f32 = _S137;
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
            var _S142 : bool;
            if(go_left_0)
            {
                _S142 = (_S138 < _S139);
            }
            else
            {
                _S142 = false;
            }
            go_left_0 = _S142;
        }
        var y_next_0 : f32;
        var fc_2 : f32;
        if(go_left_0)
        {
            var c_5 : f32 = d_8 - 0.6180340051651001f * (d_8 - _S140);
            var _S143 : f32 = d_8;
            y_next_0 = c_5;
            fc_2 = fc_1;
            _S139 = fd_1;
            d_8 = c_4;
            c_4 = c_5;
            _S141 = _S143;
        }
        else
        {
            var d_9 : f32 = c_4 + 0.6180340051651001f * (_S141 - c_4);
            var _S144 : f32 = d_8;
            var _S145 : f32 = c_4;
            y_next_0 = d_9;
            fc_2 = fd_1;
            _S138 = fc_1;
            d_8 = d_9;
            c_4 = _S144;
            _S140 = _S145;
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
        var _S146 : f32 = min(best_0, f_next_0);
        var _S147 : i32 = it_0 + i32(1);
        best_0 = _S146;
        it_0 = _S147;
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
        var _S148 : bool = side_0 == i32(0);
        var ya_0 : f32;
        if(_S148)
        {
            ya_0 = left_y_0;
        }
        else
        {
            ya_0 = best_y_0;
        }
        var yb_0 : f32;
        if(_S148)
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
            if(_S148)
            {
                y_end_0 = left_y_0;
            }
            else
            {
                y_end_0 = right_y_0;
            }
            var _S149 : f32 = p_5.x;
            var _S150 : f32 = p_5.y;
            var f_end_0 : f32 = folded_row_dist_0(_S149, _S150, y_end_0, centre_5, half_size_5, radii_6, fold_info_5);
            var fa_1 : f32;
            if(_S148)
            {
                fa_1 = f_end_0;
            }
            else
            {
                fa_1 = best_d_0;
            }
            var fb_1 : f32;
            if(_S148)
            {
                fb_1 = best_d_0;
            }
            else
            {
                fb_1 = f_end_0;
            }
            best_1 = min(best_1, folded_refine_bracket_0(ya_0, yb_0, fa_1, fb_1, _S149, _S150, centre_5, half_size_5, radii_6, fold_info_5));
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
    var _S151 : bool;
    var _S152 : bool;
    var bd_0 : f32;
    var ly_1 : f32;
    var ry_0 : f32;
    var _S153 : f32 = centre_6.y;
    var _S154 : f32 = half_size_6.y;
    var _S155 : f32 = p_6.y;
    var _S156 : f32 = max(_S153 - _S154, _S155 - 0.5f);
    var _S157 : f32 = min(_S153 + _S154, _S155 + 0.5f);
    if((_S157 < _S156))
    {
        return 1.0e+09f;
    }
    var crit_1 : array<f32, i32(21)>;
    folded_build_crit_0(p_6, _S156, _S157, centre_6, half_size_6, radii_7, fold_info_6, &(crit_1));
    var best_lo_d_1 : f32 = 1.0e+09f;
    var best_hi_d_1 : f32 = 1.0e+09f;
    var best_lo_y_1 : f32 = _S156;
    var best_hi_y_1 : f32 = _S157;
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
            y_4 = _S156 + (_S157 - _S156) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S156))
        {
            run_s_0 = (y_4 <= _S157);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            var d_10 : f32 = folded_row_dist_0(p_6.x, _S155, y_4, centre_6, half_size_6, radii_7, fold_info_6);
            var _S158 : f32 = fold_info_6.x;
            if((y_4 <= _S158))
            {
                _S151 = (d_10 < best_lo_d_1);
            }
            else
            {
                _S151 = false;
            }
            if(_S151)
            {
                best_lo_d_0 = d_10;
                best_lo_y_0 = y_4;
            }
            else
            {
                best_lo_d_0 = best_lo_d_1;
                best_lo_y_0 = best_lo_y_1;
            }
            if((y_4 >= _S158))
            {
                _S152 = (d_10 < best_hi_d_1);
            }
            else
            {
                _S152 = false;
            }
            if(_S152)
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
    var _S159 : f32 = min(best_lo_d_1, best_hi_d_1);
    var _S160 : f32 = fold_info_6.z;
    if((_S160 < 1.00000000362749373e-15f))
    {
        run_s_0 = (_S154 > _S160);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((abs(_S155 - fold_info_6.x)) < _S160);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) >= _S156);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        run_s_0 = ((fold_info_6.x) <= _S157);
    }
    else
    {
        run_s_0 = false;
    }
    if(run_s_0)
    {
        var _S161 : f32 = fold_info_6.x;
        var dx_1 : f32 = folded_row_dist_0(p_6.x, _S161, _S161, centre_6, half_size_6, radii_7, vec4<f32>(0.0f, 0.0f, 1.0f, 0.0f));
        if((dx_1 < 1.0e+08f))
        {
            best_lo_d_0 = min(_S159, length(vec2<f32>(dx_1, _S160 - abs(_S155 - _S161))));
        }
        else
        {
            best_lo_d_0 = _S159;
        }
    }
    else
    {
        best_lo_d_0 = _S159;
    }
    best_lo_y_0 = _S156;
    best_hi_d_0 = _S157;
    best_hi_y_0 = _S156;
    var right_hi_0 : f32 = _S157;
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
            y_4 = _S156 + (_S157 - _S156) * (f32(k_3) / 16.0f);
        }
        else
        {
            y_4 = crit_1[k_3 - i32(17)];
        }
        if((y_4 >= _S156))
        {
            run_s_0 = (y_4 <= _S157);
        }
        else
        {
            run_s_0 = false;
        }
        if(run_s_0)
        {
            if((y_4 < best_lo_y_1))
            {
                _S151 = (y_4 > best_lo_y_0);
            }
            else
            {
                _S151 = false;
            }
            if(_S151)
            {
                bd_0 = y_4;
            }
            else
            {
                bd_0 = best_lo_y_0;
            }
            if((y_4 > best_lo_y_1))
            {
                _S152 = (y_4 < best_hi_d_0);
            }
            else
            {
                _S152 = false;
            }
            if(_S152)
            {
                ly_1 = y_4;
            }
            else
            {
                ly_1 = best_hi_d_0;
            }
            var _S162 : bool;
            if((y_4 < best_hi_y_1))
            {
                _S162 = (y_4 > best_hi_y_0);
            }
            else
            {
                _S162 = false;
            }
            if(_S162)
            {
                ry_0 = y_4;
            }
            else
            {
                ry_0 = best_hi_y_0;
            }
            var _S163 : bool;
            if((y_4 > best_hi_y_1))
            {
                _S163 = (y_4 < right_hi_0);
            }
            else
            {
                _S163 = false;
            }
            var _S164 : f32;
            if(_S163)
            {
                _S164 = y_4;
            }
            else
            {
                _S164 = right_hi_0;
            }
            best_lo_y_0 = bd_0;
            best_hi_d_0 = ly_1;
            best_hi_y_0 = ry_0;
            right_hi_0 = _S164;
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
        var _S165 : bool = s_8 == i32(0);
        if(_S165)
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
            if(_S165)
            {
                y_4 = best_lo_y_1;
            }
            else
            {
                y_4 = best_hi_y_1;
            }
            if(_S165)
            {
                bd_0 = best_lo_d_1;
            }
            else
            {
                bd_0 = best_hi_d_1;
            }
            if(_S165)
            {
                ly_1 = best_lo_y_0;
            }
            else
            {
                ly_1 = best_hi_y_0;
            }
            if(_S165)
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
    var _S166 : bool = (d_box_0 > 0.0f);
    var _S167 : f32 = fold_info_7.y;
    var has_fold_0 : bool;
    if((_S167 > 0.0f))
    {
        has_fold_0 = ((fold_info_7.z) > 0.0f);
    }
    else
    {
        has_fold_0 = false;
    }
    var d_fold_pos_0 : bool;
    var huge_gy_0 : bool;
    var d_fold_1 : f32;
    var d_norm_0 : f32;
    var huge_sign_0 : f32;
    if(has_fold_0)
    {
        var _S168 : f32 = p_7.y;
        var df_2 : f32 = _S168 - fold_info_7.x;
        var _S169 : f32 = fold_info_7.z;
        if(((abs(df_2)) < _S169))
        {
            var t_8 : f32 = df_2 / _S169;
            var omt2_2 : f32 = 1.0f - t_8 * t_8;
            if(dd_fold_safe_0(_S168, fold_info_7))
            {
                d_fold_pos_0 = ((abs(d_box_0)) <= 9.99999986991104e+14f);
            }
            else
            {
                d_fold_pos_0 = false;
            }
            if(d_fold_pos_0)
            {
                var d_fold_dd_0 : vec2<f32> = dd_add_0(dd_from_0(d_box_0), dd_fold_waist_0(_S168, fold_info_7));
                var _S170 : f32 = d_fold_dd_0.x;
                d_fold_pos_0 = dd_gt_zero_0(d_fold_dd_0);
                d_fold_1 = _S170;
            }
            else
            {
                var d_fold_2 : f32 = d_fold_0 + _S167 * omt2_2 * omt2_2;
                d_fold_pos_0 = (d_fold_2 > 0.0f);
                d_fold_1 = d_fold_2;
            }
            var k_4 : f32 = - t_8 * omt2_2;
            if(k_4 != 0.0f)
            {
                var _S171 : bool = (_S169 >= 9.9999998430674944e+17f);
                if(_S171)
                {
                    d_norm_0 = _S167 / _S169 * (4.0f * abs(k_4));
                }
                else
                {
                    d_norm_0 = 0.0f;
                }
                if((_S169 < 9.9999998430674944e+17f))
                {
                    huge_gy_0 = ((_S167 * abs(k_4)) >= (2.4999999607668736e+17f * _S169));
                }
                else
                {
                    huge_gy_0 = (d_norm_0 >= 9.9999998430674944e+17f);
                }
                if(huge_gy_0)
                {
                    if((k_4 > 0.0f))
                    {
                        d_norm_0 = 1.0f;
                    }
                    else
                    {
                        d_norm_0 = -1.0f;
                    }
                    huge_gy_0 = true;
                    huge_sign_0 = d_norm_0;
                }
                else
                {
                    if(_S171)
                    {
                        huge_sign_0 = _S167 / _S169 * (4.0f * k_4);
                    }
                    else
                    {
                        huge_sign_0 = 4.0f * (_S167 * k_4) / _S169;
                    }
                    g_3[i32(1)] = g_3[i32(1)] + huge_sign_0;
                    huge_gy_0 = false;
                    huge_sign_0 = 0.0f;
                }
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
            d_fold_pos_0 = _S166;
            d_fold_1 = d_fold_0;
        }
    }
    else
    {
        huge_gy_0 = false;
        huge_sign_0 = 0.0f;
        d_fold_pos_0 = _S166;
        d_fold_1 = d_fold_0;
    }
    (*out_unit_0) = vec2<f32>(0.0f);
    (*out_has_grad_0) = 0.0f;
    if(huge_gy_0)
    {
        (*out_unit_0) = vec2<f32>(0.0f, huge_sign_0);
        (*out_has_grad_0) = 1.0f;
        d_norm_0 = 0.0f;
    }
    else
    {
        var n_2 : f32 = length(g_3);
        var _S172 : f32 = d_fold_1 / max(n_2, 1.0f);
        if((n_2 > 1.00000001168609742e-07f))
        {
            (*out_unit_0) = g_3 / vec2<f32>(n_2);
            (*out_has_grad_0) = 1.0f;
        }
        d_norm_0 = _S172;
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
                d_fold_1 = d_ext_0;
            }
            else
            {
                d_fold_1 = 1.0f;
            }
            (*out_d_1) = d_fold_1;
        }
    }
    else
    {
        (*out_d_1) = d_norm_0;
    }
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
fn material_opaque_main( _S173 : pixelInput_4, @builtin(position) position_5 : vec4<f32>) -> pixelOutput_4
{
    var _S174 : Out_0 = Out_0( position_5, _S173.index_6, _S173.turned_5 );
    var _S175 : u32 = _S173.index_6;
    var _S176 : u32 = instances_0[_S175].meta_0.w;
    var _S177 : u32 = (_S176 >> (u32(8)));
    var _S178 : vec2<f32> = shape_pos_0(_S173.index_6, _S174);
    var _S179 : vec4<f32> = instances_0[_S175].box_0;
    var _S180 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S175].box_0.zw;
    var centre_8 : vec2<f32> = instances_0[_S175].box_0.xy + _S180;
    var _S181 : f32 = min(_S180.x, _S180.y);
    if(!(_S181 > 0.0f))
    {
        var _S182 : pixelOutput_4 = pixelOutput_4( vec4<f32>(0.0f) );
        return _S182;
    }
    var r_true_0 : vec4<f32> = clamp(instances_0[_S175].radii_0, vec4<f32>(0.0f), vec4<f32>(_S181));
    var _S183 : vec4<f32> = instances_0[_S175].c0_0;
    var _S184 : bool;
    if(((instances_0[_S175].c0_0.y) > 0.0f))
    {
        _S184 = ((_S183.z) > 0.0f);
    }
    else
    {
        _S184 = false;
    }
    var cover_5 : f32;
    if(_S184)
    {
        var d_11 : f32;
        if((materials_0[_S177].meta_1.y) != u32(0))
        {
            d_11 = lens_outline_0(_S173.index_6, _S178);
            const _S185 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S186 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var n_3 : f32 = length(vec2<f32>(lens_outline_0(_S173.index_6, _S178 + _S185) - lens_outline_0(_S173.index_6, _S178 - _S185), lens_outline_0(_S173.index_6, _S178 + _S186) - lens_outline_0(_S173.index_6, _S178 - _S186)));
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
            folded_outline_grad_0(_S178 - centre_8, centre_8, _S178, _S180, r_true_0, _S183, true, ((_S176 & (u32(32)))) != u32(0), &(d_11), &(dummy_u_0), &(dummy_h_0));
        }
        cover_5 = clamp(0.5f - d_11, 0.0f, 1.0f);
    }
    else
    {
        var _S187 : f32 = min(_S179.z, _S179.w);
        cover_5 = clamp(span_over_0(min(- rounded_box_0(_S178 - centre_8, _S180, r_true_0), _S187 * 0.5f), 0.0f, _S187), 0.0f, 1.0f);
    }
    var col_0 : vec4<f32>;
    if(((_S176 & (u32(8)))) != u32(0))
    {
        col_0 = vec4<f32>(materials_0[_S177].fallback_tail_0.xyz, 1.0f);
    }
    else
    {
        col_0 = materials_0[_S177].base_colour_0;
    }
    var dither_1 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_1 = 0.0f;
    }
    else
    {
        dither_1 = instances_0[_S175].p0_0.x;
    }
    var a_14 : f32 = clamp(col_0.w, 0.0f, 1.0f) * cover_5 * clamp(_S183.w, 0.0f, 1.0f);
    var _S188 : pixelOutput_4 = pixelOutput_4( vec4<f32>(clamp(col_0.xyz + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(position_5.xy), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_1 / 255.0f)), vec3<f32>(0.0f), vec3<f32>(1.0f)) * vec3<f32>(a_14), a_14) );
    return _S188;
}

fn side_edge_pos_0( coord_0 : f32,  lo_5 : f32,  hi_5 : f32) -> f32
{
    var half_span_0 : f32 = 0.5f * (hi_5 - lo_5);
    var _S189 : bool;
    if(!(half_span_0 > 0.0f))
    {
        _S189 = true;
    }
    else
    {
        _S189 = (coord_0 <= lo_5);
    }
    if(_S189)
    {
        _S189 = true;
    }
    else
    {
        _S189 = (coord_0 >= hi_5);
    }
    if(_S189)
    {
        return 0.0f;
    }
    return clamp(1.0f - abs(coord_0 - 0.5f * (lo_5 + hi_5)) / half_span_0, 0.0f, 1.0f);
}

fn smoothstep01_0( x_1 : f32) -> f32
{
    var t_9 : f32 = clamp(x_1, 0.0f, 1.0f);
    return t_9 * t_9 * (3.0f - 2.0f * t_9);
}

fn continuous_edge_taper_0( local_3 : vec2<f32>,  half_size_8 : vec2<f32>,  r_5 : vec4<f32>,  n_unit_0 : vec2<f32>,  gain_0 : f32) -> f32
{
    var _S190 : f32 = local_3.x;
    var _S191 : f32 = half_size_8.x;
    var _S192 : f32 = - _S191;
    var _S193 : f32 = r_5.x;
    var _S194 : f32 = r_5.y;
    var _S195 : f32 = r_5.w;
    var _S196 : f32 = r_5.z;
    var _S197 : f32 = local_3.y;
    var _S198 : f32 = half_size_8.y;
    var _S199 : f32 = - _S198;
    var _S200 : f32 = n_unit_0.y;
    var _S201 : f32 = max(- _S200, 0.0f);
    var _S202 : f32 = max(_S200, 0.0f);
    var _S203 : f32 = n_unit_0.x;
    var _S204 : f32 = max(- _S203, 0.0f);
    var _S205 : f32 = max(_S203, 0.0f);
    return 1.0f - 0.44999998807907104f * gain_0 * clamp(_S201 * _S201 * smoothstep01_0(side_edge_pos_0(_S190, _S192 + _S193, _S191 - _S194)) + _S202 * _S202 * smoothstep01_0(side_edge_pos_0(_S190, _S192 + _S195, _S191 - _S196)) + _S204 * _S204 * smoothstep01_0(side_edge_pos_0(_S197, _S199 + _S193, _S198 - _S195)) + _S205 * _S205 * smoothstep01_0(side_edge_pos_0(_S197, _S199 + _S194, _S198 - _S196)), 0.0f, 1.0f);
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
    var d_12 : vec2<f32> = local_4;
    var _S206 : f32 = half_size_9.x;
    var _S207 : f32 = half_size_9.y;
    if((_S206 >= _S207))
    {
        var half_spine_0 : f32 = _S206 - _S207;
        d_12[i32(0)] = d_12[i32(0)] - clamp(d_12.x, - half_spine_0, half_spine_0);
    }
    else
    {
        var half_spine_1 : f32 = _S207 - _S206;
        d_12[i32(1)] = d_12[i32(1)] - clamp(d_12.y, - half_spine_1, half_spine_1);
    }
    var n_4 : vec2<f32> = d_12 / vec2<f32>(rho0_0);
    var u_0 : f32 = dot(n_4, n_4);
    var _S208 : f32 = fold_info_8.y;
    if((_S208 > 0.0f))
    {
        has_fold_t_0 = ((fold_info_8.z) > 0.0f);
    }
    else
    {
        has_fold_t_0 = false;
    }
    var fold_num_0 : f32;
    var u_1 : f32;
    if(has_fold_t_0)
    {
        var wr_0 : f32 = clamp(_S208 / rho0_0, 0.0f, 1.0f);
        var alpha_0 : f32 = wr_0 * (2.0f - wr_0);
        var df_3 : f32 = py_2 - fold_info_8.x;
        var _S209 : f32 = fold_info_8.z;
        var _S210 : bool = ((abs(df_3)) < _S209);
        if(_S210)
        {
            var t_10 : f32 = df_3 / _S209;
            var omt2_3 : f32 = 1.0f - t_10 * t_10;
            var u_2 : f32 = u_0 + alpha_0 * omt2_3 * omt2_3;
            fold_num_0 = alpha_0 * (-4.0f * t_10 * omt2_3);
            u_1 = u_2;
        }
        else
        {
            fold_num_0 = 0.0f;
            u_1 = u_0;
        }
        has_fold_t_0 = _S210;
    }
    else
    {
        has_fold_t_0 = false;
        fold_num_0 = 0.0f;
        u_1 = u_0;
    }
    var _S211 : f32 = max(1.0f - u_1, 0.0f);
    if((_S211 <= 0.0f))
    {
        return vec2<f32>(0.0f);
    }
    var s_9 : f32 = -2.0f * rb_0 * _S211;
    var disp_dome_0 : vec2<f32> = vec2<f32>((2.0f * s_9)) * n_4;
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

struct pixelOutput_5
{
    @location(0) output_5 : vec4<f32>,
};

struct pixelInput_5
{
    @interpolate(flat) @location(0) index_7 : u32,
    @location(1) turned_6 : vec2<f32>,
};

fn eval_material_rim_0( _S212 : u32,  _S213 : vec2<f32>,  _S214 : vec2<f32>,  _S215 : vec2<f32>,  _S216 : vec2<f32>,  _S217 : f32,  _S218 : vec4<f32>,  _S219 : vec4<f32>,  _S220 : ptr<function, vec2<f32>>,  _S221 : ptr<function, vec2<f32>>)
{
    var _S222 : vec2<f32> = vec2<f32>(0.0f);
    (*_S220) = _S222;
    (*_S221) = _S222;
    var _S223 : vec4<f32> = materials_0[_S212].optics_0;
    var _S224 : f32 = min(max(materials_0[_S212].optics_0.z, 0.0f), _S217);
    if((_S224 <= 1.00000004581370497e-18f))
    {
        return;
    }
    var _S225 : vec4<f32> = min(max(_S218, vec4<f32>(_S224)), vec4<f32>(_S217));
    var d_rim_0 : f32;
    var n_unit_1 : vec2<f32>;
    var has_grad_0 : f32;
    var _S226 : bool;
    if(((_S219.y) > 0.0f))
    {
        _S226 = ((_S219.z) > 0.0f);
    }
    else
    {
        _S226 = false;
    }
    var taper_1 : f32;
    if(_S226)
    {
        folded_outline_grad_0(_S213, _S214, _S215, _S216, _S225, _S219, false, false, &(d_rim_0), &(n_unit_1), &(has_grad_0));
    }
    else
    {
        var g_rim_0 : vec2<f32>;
        rounded_box_grad_0(_S213, _S216, _S225, &(d_rim_0), &(g_rim_0));
        var n_rim_0 : f32 = length(g_rim_0);
        var _S227 : bool = (n_rim_0 > 1.00000001168609742e-07f);
        var _S228 : vec2<f32>;
        if(_S227)
        {
            _S228 = g_rim_0 / vec2<f32>(n_rim_0);
        }
        else
        {
            _S228 = _S222;
        }
        n_unit_1 = _S228;
        if(_S227)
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
    if((s_rim_0 >= _S224))
    {
        _S226 = true;
    }
    else
    {
        _S226 = (has_grad_0 <= 0.0f);
    }
    if(_S226)
    {
        return;
    }
    var k_5 : f32 = clamp(1.0f - s_rim_0 / _S224, 0.0f, 1.0f);
    if((k_5 <= 0.0f))
    {
        return;
    }
    var c_6 : f32 = clamp(_S223.w, 0.0f, 1.0f);
    var _S229 : f32 = k_5 * k_5;
    var w_0 : f32 = mix(_S229, _S229 * k_5, c_6);
    var _S230 : vec4<f32> = materials_0[_S212].grade_0;
    var gain_1 : f32 = clamp(materials_0[_S212].grade_0.x, 0.0f, 1.0f);
    if((gain_1 > 0.0f))
    {
        taper_1 = continuous_edge_taper_0(_S213, _S216, _S225, n_unit_1, gain_1);
    }
    else
    {
        taper_1 = 1.0f;
    }
    (*_S220) = vec2<f32>((- w_0 * taper_1)) * n_unit_1;
    (*_S221) = (vec2<f32>(0) - n_unit_1) * vec2<f32>(_S230.y) * vec2<f32>((mix(k_5, _S229, 0.5f * c_6) * taper_1));
    return;
}

fn sample_material_backdrop_0( _S231 : u32,  _S232 : vec2<f32>,  _S233 : vec2<f32>) -> vec3<f32>
{
    var slot_1 : u32 = find_page_0(instances_0[_S231].meta_0.y + frame_0.lens_base_0);
    var _S234 : vec2<f32> = instances_0[_S231].p1_0.xy;
    var _S235 : vec2<f32> = instances_0[_S231].p1_0.zw;
    var _S236 : vec3<f32> = sample_page_0(slot_1, (_S232 - _S234) / _S235).xyz;
    var c_7 : vec3<f32>;
    if(((dot(_S233, _S233)) > 0.0f))
    {
        var s_10 : i32 = i32(1);
        c_7 = _S236;
        loop
        {
            if((s_10 < i32(8)))
            {
            }
            else
            {
                break;
            }
            var c_8 : vec3<f32> = c_7 + sample_page_0(slot_1, (_S232 + _S233 * vec2<f32>((f32(s_10) / 7.0f)) - _S234) / _S235).xyz;
            s_10 = s_10 + i32(1);
            c_7 = c_8;
        }
        c_7 = c_7 / vec3<f32>(8.0f);
    }
    else
    {
        c_7 = _S236;
    }
    return c_7;
}

@fragment
fn material_glass_main( _S237 : pixelInput_5, @builtin(position) position_6 : vec4<f32>) -> pixelOutput_5
{
    var _S238 : u32 = _S237.index_7;
    var _S239 : u32 = instances_0[_S238].meta_0.w;
    var _S240 : u32 = (_S239 >> (u32(8)));
    var p_8 : vec2<f32> = position_6.xy;
    var _S241 : vec4<f32> = instances_0[_S238].c0_0;
    var opacity_1 : f32 = instances_0[_S238].c0_0.w;
    var dither_2 : f32;
    if((studio_0.meta_2.x) == u32(4294967295))
    {
        dither_2 = 0.0f;
    }
    else
    {
        dither_2 = instances_0[_S238].p0_0.x;
    }
    var _S242 : vec4<f32> = materials_0[_S240].grade_0;
    var vivid_1 : f32 = materials_0[_S240].grade_0.z;
    var _S243 : vec2<f32> = vec2<f32>(0.5f) * instances_0[_S238].box_0.zw;
    var centre_9 : vec2<f32> = instances_0[_S238].box_0.xy + _S243;
    var _S244 : f32 = min(_S243.x, _S243.y);
    if(!(_S244 > 0.0f))
    {
        var _S245 : pixelOutput_5 = pixelOutput_5( vec4<f32>(0.0f) );
        return _S245;
    }
    var d_13 : f32;
    var _S246 : vec2<f32> = vec2<f32>(0.0f);
    var smear_1 : vec2<f32> = _S246;
    var _S247 : vec4<u32> = materials_0[_S240].meta_1;
    var rim_active_1 : bool;
    var q_4 : vec2<f32>;
    if((materials_0[_S240].meta_1.y) != u32(0))
    {
        var reach_1 : f32 = - materials_0[_S240].optics_0.y;
        var band_1 : f32 = materials_0[_S240].optics_0.z;
        var scatter_1 : f32 = _S242.y;
        var rim_curve_1 : f32 = materials_0[_S240].optics_0.w;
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
        var g_4 : vec2<f32>;
        if(((_S241.y) > 0.0f))
        {
            d_13 = lens_outline_0(_S237.index_7, p_8);
            const _S248 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
            const _S249 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
            var g_5 : vec2<f32> = vec2<f32>(lens_outline_0(_S237.index_7, p_8 + _S248) - lens_outline_0(_S237.index_7, p_8 - _S248), lens_outline_0(_S237.index_7, p_8 + _S249) - lens_outline_0(_S237.index_7, p_8 - _S249));
            var n_6 : f32 = length(g_5);
            if((n_6 > 0.0f))
            {
                n_5 = d_13 / n_6;
            }
            else
            {
                n_5 = d_13;
            }
            d_13 = n_5;
            n_5 = n_6;
            g_4 = g_5;
        }
        else
        {
            var _S250 : vec4<f32> = instances_0[_S238].radii_0;
            d_13 = rounded_box_0(p_8 - centre_9, _S243, instances_0[_S238].radii_0);
            var _S251 : bool;
            if(rim_active_1)
            {
                _S251 = ((- d_13) < band_1);
            }
            else
            {
                _S251 = false;
            }
            if(_S251)
            {
                const _S252 : vec2<f32> = vec2<f32>(0.5f, 0.0f);
                const _S253 : vec2<f32> = vec2<f32>(0.0f, 0.5f);
                var g_6 : vec2<f32> = vec2<f32>(rounded_box_0(p_8 + _S252 - centre_9, _S243, _S250) - rounded_box_0(p_8 - _S252 - centre_9, _S243, _S250), rounded_box_0(p_8 + _S253 - centre_9, _S243, _S250) - rounded_box_0(p_8 - _S253 - centre_9, _S243, _S250));
                n_5 = length(g_6);
                g_4 = g_6;
            }
            else
            {
                n_5 = 0.0f;
                g_4 = _S246;
            }
        }
        if(rim_active_1)
        {
            rim_active_1 = ((- d_13) < band_1);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var k_6 : f32 = clamp(1.0f - - d_13 / band_1, 0.0f, 1.0f);
            if((n_5 > 0.0f))
            {
                rim_active_1 = (k_6 > 0.0f);
            }
            else
            {
                rim_active_1 = false;
            }
            if(rim_active_1)
            {
                if((rim_curve_1 > 0.0f))
                {
                    var local_5 : vec2<f32> = p_8 - centre_9;
                    var _S254 : f32 = local_5.x;
                    var r_corner_1 : f32;
                    if((_S254 < 0.0f))
                    {
                        if(((local_5.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S238].radii_0.x;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S238].radii_0.w;
                        }
                    }
                    else
                    {
                        if(((local_5.y) < 0.0f))
                        {
                            r_corner_1 = instances_0[_S238].radii_0.y;
                        }
                        else
                        {
                            r_corner_1 = instances_0[_S238].radii_0.z;
                        }
                    }
                    var _S255 : vec2<f32> = max(_S243 - vec2<f32>(min(r_corner_1, _S244)), _S246);
                    var _S256 : f32 = _S255.x;
                    var _S257 : f32 = _S255.y;
                    var edge_pos_1 : f32;
                    if((_S256 >= _S257))
                    {
                        if((_S256 > 0.0f))
                        {
                            rim_active_1 = ((abs(_S254)) < _S256);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(_S254) / max(_S256, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    else
                    {
                        if((_S257 > 0.0f))
                        {
                            rim_active_1 = ((abs(local_5.y)) < _S257);
                        }
                        else
                        {
                            rim_active_1 = false;
                        }
                        if(rim_active_1)
                        {
                            edge_pos_1 = clamp(1.0f - abs(local_5.y) / max(_S257, 1.0f), 0.0f, 1.0f);
                        }
                        else
                        {
                            edge_pos_1 = 0.0f;
                        }
                    }
                    var taper_2 : f32 = 1.0f - 0.44999998807907104f * rim_curve_1 * (edge_pos_1 * edge_pos_1 * (3.0f - 2.0f * edge_pos_1));
                    var _S258 : f32 = k_6 * k_6;
                    var _S259 : vec2<f32> = p_8 + g_4 / vec2<f32>(n_5) * vec2<f32>(reach_1) * vec2<f32>((mix(_S258, _S258 * k_6, rim_curve_1) * taper_2));
                    smear_1 = (vec2<f32>(0) - g_4) / vec2<f32>(n_5) * vec2<f32>(scatter_1) * vec2<f32>((mix(k_6, _S258, 0.5f * rim_curve_1) * taper_2));
                    q_4 = _S259;
                }
                else
                {
                    var _S260 : vec2<f32> = vec2<f32>(k_6);
                    var _S261 : vec2<f32> = p_8 + g_4 / vec2<f32>(n_5) * vec2<f32>(reach_1) * _S260 * _S260;
                    smear_1 = (vec2<f32>(0) - g_4) / vec2<f32>(n_5) * vec2<f32>(scatter_1) * _S260;
                    q_4 = _S261;
                }
            }
            else
            {
                q_4 = p_8;
            }
        }
        else
        {
            q_4 = p_8;
        }
    }
    else
    {
        var local_6 : vec2<f32> = p_8 - centre_9;
        var r_true_1 : vec4<f32> = clamp(instances_0[_S238].radii_0, vec4<f32>(0.0f), vec4<f32>(_S244));
        if(((_S241.y) > 0.0f))
        {
            rim_active_1 = ((_S241.z) > 0.0f);
        }
        else
        {
            rim_active_1 = false;
        }
        if(rim_active_1)
        {
            var dummy_u_1 : vec2<f32>;
            var dummy_h_1 : f32;
            folded_outline_grad_0(local_6, centre_9, p_8, _S243, r_true_1, _S241, true, ((_S239 & (u32(32)))) != u32(0), &(d_13), &(dummy_u_1), &(dummy_h_1));
        }
        else
        {
            d_13 = rounded_box_0(local_6, _S243, r_true_1);
        }
        var disp_rim_0 : vec2<f32> = _S246;
        var _S262 : f32 = materials_0[_S240].optics_0.y;
        if(_S262 != 0.0f)
        {
            rim_active_1 = true;
        }
        else
        {
            rim_active_1 = ((_S242.y) > 0.0f);
        }
        if(rim_active_1)
        {
            eval_material_rim_0(_S240, local_6, centre_9, p_8, _S243, _S244, r_true_1, _S241, &(disp_rim_0), &(smear_1));
        }
        q_4 = p_8 + vec2<f32>(_S262) * disp_rim_0 + eval_dome_disp_0((bitcast<f32>((_S247.z))), local_6, p_8.y, _S243, _S244, _S241);
    }
    var _S263 : vec3<f32> = sample_material_backdrop_0(_S237.index_7, q_4, smear_1);
    var _S264 : vec3<f32> = vec3<f32>(dot(_S263, vec3<f32>(0.21299999952316284f, 0.7149999737739563f, 0.071999996900558472f)));
    var coverage_1 : f32 = clamp(0.5f - d_13, 0.0f, 1.0f) * opacity_1;
    var _S265 : pixelOutput_5 = pixelOutput_5( vec4<f32>((mix(clamp(_S264 + (_S263 - _S264) * vec3<f32>((1.0f + vivid_1)), vec3<f32>(0.0f), vec3<f32>(1.0f)), materials_0[_S240].tint_0.xyz, vec3<f32>(materials_0[_S240].tint_0.w)) + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(p_8), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) * dither_2 / 255.0f))) * vec3<f32>(coverage_1), coverage_1) );
    return _S265;
}
