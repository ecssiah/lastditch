struct Input
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float3 eye : TEXCOORD1;
    nointerpolation float4 haze_color : TEXCOORD2;
    nointerpolation float4 haze_range : TEXCOORD3;
    nointerpolation float4 light : TEXCOORD4;
};

Texture2DArray actor_texture : register(t0, space2);
SamplerState actor_sampler : register(s0, space2);
cbuffer Layer : register(b0, space3)
{
    int texture_layer;
    float3 padding;
};

float4 main(Input input) : SV_Target0
{
    const float4 color = actor_texture.Sample(actor_sampler, float3(input.uv, texture_layer));
    const float haze = smoothstep(0.0, 1.0, saturate((length(input.eye) - input.haze_range.x) * input.haze_range.y));

    return float4(lerp(color.rgb * input.light.rgb, input.haze_color.rgb, haze), color.a);
}
