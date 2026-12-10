struct Input
{
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 color : TEXCOORD2;
};

struct Output
{
    float4 position : SV_Position;
    float3 world : TEXCOORD0;
    float3 eye : TEXCOORD1;
    nointerpolation float3 normal : TEXCOORD2;
    nointerpolation float3 color : TEXCOORD3;
    nointerpolation float4 haze_color : TEXCOORD4;
    nointerpolation float4 haze_range : TEXCOORD5;
    nointerpolation float4 light : TEXCOORD6;
};

cbuffer Camera : register(b0, space1)
{
    float4x4 projection;
    float4x4 view;
    // Color the far distance fades into.
    float4 haze_color;
    // Distance at which the haze starts, then one over the distance over which it
    // thickens until it hides everything.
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
    const float4 world = mul(model, float4(input.position, 1.0));
    const float4 eye = mul(view, world);

    Output output;
    output.position = mul(projection, eye);
    output.world = world.xyz;
    output.eye = eye.xyz;
    output.normal = input.normal;
    output.color = input.color;
    output.haze_color = haze_color;
    output.haze_range = haze_range;
    output.light = light;
    return output;
}
