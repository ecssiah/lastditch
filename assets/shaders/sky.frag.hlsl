struct Input
{
    float4 position : SV_Position;
    float3 direction : TEXCOORD0;
};

Texture2DArray cloud_texture : register(t0, space2);
SamplerState cloud_sampler : register(s0, space2);

cbuffer Sky : register(b0, space3)
{
    float4 cloud_bright;
    float4 cloud_dark;
    float4 horizon;
    float4 drift;
};

static const float CLOUD_TEXTURE_SIZE = 256.0;
static const float CLOUD_SCALE_NEAR = 0.5;
static const float CLOUD_SCALE_FAR = 0.31;
static const float CLOUD_FAR_SHARE = 0.4;
static const float CLOUD_SHADES = 10.0;
static const float HORIZON_LOW = 0.03;
static const float HORIZON_HIGH = 0.40;
static const float CLOUD_PLANE_REACH = 40.0;

float4 main(Input input) : SV_Target0
{
    const float3 direction = normalize(input.direction);

    if (direction.z <= 0.0)
    {
        return float4(horizon.rgb, 1.0);
    }

    float2 plane = direction.xy / direction.z;
    const float reach = length(plane);

    if (reach > CLOUD_PLANE_REACH)
    {
        plane *= CLOUD_PLANE_REACH / reach;
    }

    const float2 near_uv = plane * CLOUD_SCALE_NEAR + drift.xy;
    const float2 texel = (floor(near_uv * CLOUD_TEXTURE_SIZE) + 0.5) / CLOUD_TEXTURE_SIZE;
    const float2 texel_plane = (texel - drift.xy) / CLOUD_SCALE_NEAR;
    const float2 far_uv = texel_plane * CLOUD_SCALE_FAR + drift.zw;

    const float near_cloud = cloud_texture.SampleLevel(cloud_sampler, float3(texel, 0.0), 0.0).r;
    const float far_cloud = cloud_texture.SampleLevel(cloud_sampler, float3(far_uv, 0.0), 0.0).r;

    float cloud = lerp(near_cloud, far_cloud, CLOUD_FAR_SHARE);
    cloud = floor(cloud * CLOUD_SHADES + 0.5) / CLOUD_SHADES;

    const float texel_up = 1.0 / sqrt(1.0 + dot(texel_plane, texel_plane));
    const float seen = smoothstep(HORIZON_LOW, HORIZON_HIGH, texel_up);
    const float3 color = lerp(cloud_dark.rgb, cloud_bright.rgb, cloud);

    return float4(lerp(horizon.rgb, color, seen), 1.0);
}
