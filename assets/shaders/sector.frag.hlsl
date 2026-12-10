struct Input
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation uint block_type : TEXCOORD1;
    nointerpolation float4 light : TEXCOORD2;
};

Texture2DArray block_texture : register(t0, space2);
SamplerState block_sampler : register(s0, space2);

float4 main(Input input) : SV_Target0
{
    const float4 color = block_texture.Sample(block_sampler, float3(input.uv, input.block_type));

    return float4(color.rgb * input.light.rgb, color.a);
}
