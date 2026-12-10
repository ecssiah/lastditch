struct Input
{
    float2 position : TEXCOORD0;
};

struct Output
{
    float4 position : SV_Position;
    float3 direction : TEXCOORD0;
};

cbuffer Camera : register(b0, space1)
{
    float4x4 projection;
    float4x4 view;
};

// The sky covers the whole screen behind everything. Each corner looks along the
// direction in the world that the camera sees through it.
Output main(Input input)
{
    const float3 eye_direction = float3(input.position.x / projection[0][0], input.position.y / projection[1][1], -1.0);

    Output output;
    output.position = float4(input.position, 0.0, 1.0);
    output.direction = mul(eye_direction, (float3x3)view);
    return output;
}
