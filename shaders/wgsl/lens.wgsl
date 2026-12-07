struct Pass_std140_0
{
    @align(16) uv_0 : vec4<f32>,
    @align(16) texel_0 : vec2<f32>,
    @align(8) factor_0 : f32,
    @align(4) radius_0 : f32,
};

@binding(2) @group(0) var<uniform> pass_0 : Pass_std140_0;
@binding(0) @group(0) var source_texture_0 : texture_2d<f32>;

@binding(1) @group(0) var source_sampler_0 : sampler;

struct Out_0
{
    @builtin(position) position_0 : vec4<f32>,
    @location(0) uv_1 : vec2<f32>,
};

@vertex
fn cover_main(@builtin(vertex_index) vertex_0 : u32) -> Out_0
{
    var t_0 : vec2<f32> = vec2<f32>(f32((((vertex_0 << (u32(1)))) & (u32(2)))), f32((vertex_0 & (u32(2)))));
    var o_0 : Out_0;
    var _S1 : vec4<f32> = vec4<f32>(t_0 * vec2<f32>(2.0f) - vec2<f32>(1.0f), 0.0f, 1.0f);
    o_0.position_0 = _S1;
    o_0.position_0[i32(1)] = - _S1.y;
    o_0.uv_1 = mix(pass_0.uv_0.xy, pass_0.uv_0.zw, t_0);
    return o_0;
}

fn srgb_to_linear_ch_0( c_0 : f32) -> f32
{
    var x_0 : f32 = clamp(c_0, 0.0f, 1.0f);
    var _S2 : f32;
    if((x_0 <= 0.040449999272823334f))
    {
        _S2 = x_0 / 12.920000076293945f;
    }
    else
    {
        _S2 = pow((x_0 + 0.054999999701976776f) / 1.0549999475479126f, 2.4000000953674316f);
    }
    return _S2;
}

fn decode_premul_linear_0( s_0 : vec4<f32>) -> vec4<f32>
{
    var _S3 : f32 = s_0.w;
    if((_S3 > 9.99999997475242708e-07f))
    {
        var st_0 : vec3<f32> = clamp(s_0.xyz / vec3<f32>(_S3), vec3<f32>(0.0f), vec3<f32>(1.0f));
        return vec4<f32>(srgb_to_linear_ch_0(st_0.x) * _S3, srgb_to_linear_ch_0(st_0.y) * _S3, srgb_to_linear_ch_0(st_0.z) * _S3, _S3);
    }
    return vec4<f32>(0.0f, 0.0f, 0.0f, _S3);
}

fn tap_0( k_0 : i32,  f_0 : f32) -> vec2<f32>
{
    var a_0 : f32 = 2.0f * f32((k_0 >> (u32(1)))) + 0.5f;
    var wa_0 : f32 = 1.0f - a_0 / f_0;
    var wb_0 : f32 = 1.0f - (a_0 + 1.0f) / f_0;
    var side_0 : f32;
    if(((k_0 & (i32(1)))) == i32(0))
    {
        side_0 = 1.0f;
    }
    else
    {
        side_0 = -1.0f;
    }
    var _S4 : f32 = wa_0 + wb_0;
    return vec2<f32>(side_0 * (a_0 + wb_0 / _S4), _S4);
}

struct pixelOutput_0
{
    @location(0) output_0 : vec4<f32>,
};

struct pixelInput_0
{
    @location(0) uv_2 : vec2<f32>,
};

@fragment
fn down_main( _S5 : pixelInput_0, @builtin(position) position_1 : vec4<f32>) -> pixelOutput_0
{
    var f_1 : i32 = i32(pass_0.factor_0 + 0.5f);
    var linear_light_0 : bool = ((pass_0.radius_0) > 0.5f);
    var sum_0 : vec4<f32>;
    if((f_1 <= i32(1)))
    {
        var _S6 : vec4<f32> = (textureSampleLevel((source_texture_0), (source_sampler_0), (_S5.uv_2), (0.0f)));
        if(linear_light_0)
        {
            sum_0 = decode_premul_linear_0(_S6);
        }
        else
        {
            sum_0 = _S6;
        }
        var _S7 : pixelOutput_0 = pixelOutput_0( sum_0 );
        return _S7;
    }
    var _S8 : vec4<f32> = vec4<f32>(0.0f);
    var j_0 : i32;
    var i_0 : i32;
    var total_0 : f32;
    if(linear_light_0)
    {
        var _S9 : i32 = i32(2) * f_1;
        j_0 = i32(0);
        sum_0 = _S8;
        total_0 = 0.0f;
        loop
        {
            if((j_0 < _S9))
            {
            }
            else
            {
                break;
            }
            var oy_0 : f32 = f32(j_0) - pass_0.factor_0 + 0.5f;
            var _S10 : f32 = 1.0f - abs(oy_0) / pass_0.factor_0;
            i_0 = i32(0);
            loop
            {
                if((i_0 < _S9))
                {
                }
                else
                {
                    break;
                }
                var ox_0 : f32 = f32(i_0) - pass_0.factor_0 + 0.5f;
                var w_0 : f32 = (1.0f - abs(ox_0) / pass_0.factor_0) * _S10;
                var sum_1 : vec4<f32> = sum_0 + decode_premul_linear_0((textureSampleLevel((source_texture_0), (source_sampler_0), (_S5.uv_2 + vec2<f32>(ox_0, oy_0) * pass_0.texel_0), (0.0f)))) * vec4<f32>(w_0);
                var total_1 : f32 = total_0 + w_0;
                i_0 = i_0 + i32(1);
                sum_0 = sum_1;
                total_0 = total_1;
            }
            j_0 = j_0 + i32(1);
        }
        var _S11 : pixelOutput_0 = pixelOutput_0( sum_0 / vec4<f32>(total_0) );
        return _S11;
    }
    j_0 = i32(0);
    sum_0 = _S8;
    total_0 = 0.0f;
    loop
    {
        if((j_0 < f_1))
        {
        }
        else
        {
            break;
        }
        var _S12 : vec2<f32> = tap_0(j_0, pass_0.factor_0);
        i_0 = i32(0);
        loop
        {
            if((i_0 < f_1))
            {
            }
            else
            {
                break;
            }
            var ti_0 : vec2<f32> = tap_0(i_0, pass_0.factor_0);
            var _S13 : f32 = ti_0.y * _S12.y;
            var sum_2 : vec4<f32> = sum_0 + (textureSampleLevel((source_texture_0), (source_sampler_0), (_S5.uv_2 + vec2<f32>(ti_0.x, _S12.x) * pass_0.texel_0), (0.0f))) * vec4<f32>(_S13);
            var total_2 : f32 = total_0 + _S13;
            i_0 = i_0 + i32(1);
            sum_0 = sum_2;
            total_0 = total_2;
        }
        j_0 = j_0 + i32(1);
    }
    var _S14 : pixelOutput_0 = pixelOutput_0( sum_0 / vec4<f32>(total_0) );
    return _S14;
}

struct pixelOutput_1
{
    @location(0) output_1 : vec4<f32>,
};

struct pixelInput_1
{
    @location(0) uv_3 : vec2<f32>,
};

@fragment
fn blur_main( _S15 : pixelInput_1, @builtin(position) position_2 : vec4<f32>) -> pixelOutput_1
{
    var half_step_0 : vec2<f32> = vec2<f32>(0.5f) * abs(pass_0.texel_0);
    var uv_lo_0 : vec2<f32> = pass_0.uv_0.xy + half_step_0;
    var uv_hi_0 : vec2<f32> = pass_0.uv_0.zw - half_step_0;
    var _S16 : vec4<f32> = (textureSampleLevel((source_texture_0), (source_sampler_0), (clamp(_S15.uv_3, uv_lo_0, uv_hi_0)), (0.0f)));
    var _S17 : i32 = i32(pass_0.radius_0 + 0.5f);
    var step_0 : f32 = exp(-0.5f / (pass_0.factor_0 * pass_0.factor_0));
    var step2_0 : f32 = step_0 * step_0;
    var _S18 : f32 = step_0 * step2_0;
    var i_1 : i32 = i32(1);
    var w_1 : f32 = step_0;
    var d_0 : f32 = _S18;
    var sum_3 : vec4<f32> = _S16;
    var total_3 : f32 = 1.0f;
    loop
    {
        if((i_1 <= _S17))
        {
        }
        else
        {
            break;
        }
        var w_2 : f32 = w_1 * d_0;
        var d_1 : f32 = d_0 * step2_0;
        var b_0 : f32;
        if(((i_1 + i32(1)) <= _S17))
        {
            b_0 = w_2;
        }
        else
        {
            b_0 = 0.0f;
        }
        var w_3 : f32 = w_2 * d_1;
        var d_2 : f32 = d_1 * step2_0;
        var ab_0 : f32 = w_1 + b_0;
        var _S19 : vec2<f32> = vec2<f32>((f32(i_1) + b_0 / ab_0));
        var sum_4 : vec4<f32> = sum_3 + ((textureSampleLevel((source_texture_0), (source_sampler_0), (clamp(_S15.uv_3 + pass_0.texel_0 * _S19, uv_lo_0, uv_hi_0)), (0.0f))) + (textureSampleLevel((source_texture_0), (source_sampler_0), (clamp(_S15.uv_3 - pass_0.texel_0 * _S19, uv_lo_0, uv_hi_0)), (0.0f)))) * vec4<f32>(ab_0);
        var total_4 : f32 = total_3 + 2.0f * ab_0;
        i_1 = i_1 + i32(2);
        w_1 = w_3;
        d_0 = d_2;
        sum_3 = sum_4;
        total_3 = total_4;
    }
    var _S20 : pixelOutput_1 = pixelOutput_1( sum_3 / vec4<f32>(total_3) );
    return _S20;
}
