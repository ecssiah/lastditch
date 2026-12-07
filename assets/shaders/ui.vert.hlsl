struct Input
{
    float2 position : TEXCOORD0;
    float4 color : TEXCOORD1;
};

struct Output
{
    float4 position : SV_Position;
    float4 color : TEXCOORD0;
};

cbuffer Projection : register(b0, space1)
{
    float4x4 projection;
};

Output main(Input input)
{
    Output output;
    output.position = mul(projection, float4(input.position, 0.0, 1.0));
    output.color = input.color;
    return output;
}
