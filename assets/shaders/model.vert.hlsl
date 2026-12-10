struct Input
{
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct Output
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float3 eye : TEXCOORD1;
    nointerpolation float4 haze_color : TEXCOORD2;
    nointerpolation float4 haze_range : TEXCOORD3;
    nointerpolation float4 light : TEXCOORD4;
};

cbuffer Camera : register(b0, space1)
{
    float4x4 projection;
    float4x4 view;
    // Color the far distance fades into.
    float4 haze_color;
    // Distance at which the haze starts, then one over the distance over which it
    // thickens until it hides everything. Zero when there is no haze.
    float4 haze_range;
    // Daylight falling on the world, which every surface's color is multiplied by.
    float4 light;
};

cbuffer Object : register(b1, space1)
{
    float4x4 model;
};

Output main(Input input)
{
    const float4 eye = mul(view, mul(model, float4(input.position, 1.0)));

    Output output;
    output.position = mul(projection, eye);
    output.uv = input.uv;
    output.eye = eye.xyz;
    output.haze_color = haze_color;
    output.haze_range = haze_range;
    output.light = light;
    return output;
}
