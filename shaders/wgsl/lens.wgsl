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
    var _S2 : f32 = wa_0 + wb_0;
    return vec2<f32>(side_0 * (a_0 + wb_0 / _S2), _S2);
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
fn down_main( _S3 : pixelInput_0, @builtin(position) position_1 : vec4<f32>) -> pixelOutput_0
{
    var f_1 : i32 = i32(pass_0.factor_0 + 0.5f);
    if((f_1 <= i32(1)))
    {
        var _S4 : pixelOutput_0 = pixelOutput_0( (textureSampleLevel((source_texture_0), (source_sampler_0), (_S3.uv_2), (0.0f))) );
        return _S4;
    }
    var _S5 : vec4<f32> = vec4<f32>(0.0f);
    var j_0 : i32 = i32(0);
    var sum_0 : vec4<f32> = _S5;
    var total_0 : f32 = 0.0f;
    loop
    {
        if((j_0 < f_1))
        {
        }
        else
        {
            break;
        }
        var _S6 : vec2<f32> = tap_0(j_0, pass_0.factor_0);
        var i_0 : i32 = i32(0);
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
            var _S7 : f32 = ti_0.y * _S6.y;
            var sum_1 : vec4<f32> = sum_0 + (textureSampleLevel((source_texture_0), (source_sampler_0), (_S3.uv_2 + vec2<f32>(ti_0.x, _S6.x) * pass_0.texel_0), (0.0f))) * vec4<f32>(_S7);
            var total_1 : f32 = total_0 + _S7;
            i_0 = i_0 + i32(1);
            sum_0 = sum_1;
            total_0 = total_1;
        }
        j_0 = j_0 + i32(1);
    }
    var _S8 : vec4<f32> = sum_0 / vec4<f32>(total_0);
    var res_0 : vec4<f32> = _S8;
    var _S9 : vec3<f32> = clamp(_S8.xyz + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(position_1.xy), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) / 1023.0f)), vec3<f32>(0.0f), vec3<f32>(1.0f));
    res_0.x = _S9.x;
    res_0.y = _S9.y;
    res_0.z = _S9.z;
    var _S10 : pixelOutput_0 = pixelOutput_0( res_0 );
    return _S10;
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
fn blur_main( _S11 : pixelInput_1, @builtin(position) position_2 : vec4<f32>) -> pixelOutput_1
{
    var _S12 : vec4<f32> = (textureSampleLevel((source_texture_0), (source_sampler_0), (_S11.uv_3), (0.0f)));
    var _S13 : i32 = i32(pass_0.radius_0 + 0.5f);
    var step_0 : f32 = exp(-0.5f / (pass_0.factor_0 * pass_0.factor_0));
    var step2_0 : f32 = step_0 * step_0;
    var _S14 : f32 = step_0 * step2_0;
    var i_1 : i32 = i32(1);
    var w_0 : f32 = step_0;
    var d_0 : f32 = _S14;
    var sum_2 : vec4<f32> = _S12;
    var total_2 : f32 = 1.0f;
    loop
    {
        if((i_1 <= _S13))
        {
        }
        else
        {
            break;
        }
        var w_1 : f32 = w_0 * d_0;
        var d_1 : f32 = d_0 * step2_0;
        var b_0 : f32;
        if(((i_1 + i32(1)) <= _S13))
        {
            b_0 = w_1;
        }
        else
        {
            b_0 = 0.0f;
        }
        var w_2 : f32 = w_1 * d_1;
        var d_2 : f32 = d_1 * step2_0;
        var ab_0 : f32 = w_0 + b_0;
        var _S15 : vec2<f32> = vec2<f32>((f32(i_1) + b_0 / ab_0));
        var sum_3 : vec4<f32> = sum_2 + ((textureSampleLevel((source_texture_0), (source_sampler_0), (_S11.uv_3 + pass_0.texel_0 * _S15), (0.0f))) + (textureSampleLevel((source_texture_0), (source_sampler_0), (_S11.uv_3 - pass_0.texel_0 * _S15), (0.0f)))) * vec4<f32>(ab_0);
        var total_3 : f32 = total_2 + 2.0f * ab_0;
        i_1 = i_1 + i32(2);
        w_0 = w_2;
        d_0 = d_2;
        sum_2 = sum_3;
        total_2 = total_3;
    }
    var _S16 : vec4<f32> = sum_2 / vec4<f32>(total_2);
    var res_1 : vec4<f32> = _S16;
    var _S17 : vec3<f32> = clamp(_S16.xyz + vec3<f32>(((fract(52.982917785644531f * fract(dot(floor(position_2.xy), vec2<f32>(0.067110560834407806f, 0.0058371499180793762f)))) - 0.5f) / 1023.0f)), vec3<f32>(0.0f), vec3<f32>(1.0f));
    res_1.x = _S17.x;
    res_1.y = _S17.y;
    res_1.z = _S17.z;
    var _S18 : pixelOutput_1 = pixelOutput_1( res_1 );
    return _S18;
}
