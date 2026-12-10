struct Input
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

// Height of a floor of the facade, in blocks: two floors of the tower, so that the
// towers around it look all the larger.
static const float FLOOR_HEIGHT = 12.0;
// Rows of blocks at the foot of each floor that make the dark band of its slab.
static const float SLAB_ROWS = 2.0;
// Shade of the slab band: a little darker than the floor above it.
static const float SLAB_SHADE = 0.88;
// Average shade over a whole floor, for when its bands are too thin to draw.
static const float FLOOR_AVERAGE = (SLAB_ROWS * SLAB_SHADE + FLOOR_HEIGHT - SLAB_ROWS) / FLOOR_HEIGHT;
// Half the width of the groove between two blocks, in blocks: two pixels of a block
// face texture.
static const float GROOVE_HALF_WIDTH = 2.0 / 64.0;
// Share of a facade covered by grooves, for when they are too fine to draw.
static const float GROOVE_SHARE = 0.12;
// How much darker a groove is than the block face: a faint seam.
static const float GROOVE_SHADE = 0.12;
// How much of the fixed differences between blocks is shown.
static const float BLOCK_VARIATION = 0.6;
// Width and height of the repeating set of small differences between blocks.
static const float BLOCK_SET_WIDTH = 4.0;
static const float BLOCK_SET_HEIGHT = 3.0;
// Z above which the facade is fully lit, and the depth below it over which it darkens
// into the street.
static const float STREET_LIGHT_Z = 96.0;
static const float STREET_DARK_DEPTH = 800.0;

// How much of a pattern repeating every period blocks may be drawn: all of it while
// one repeat spans several pixels, none once it shrinks to a couple of pixels and
// would only flicker.
float detail(float period, float footprint)
{
    return saturate((period / footprint - 2.0) / 4.0);
}

float side_light(float3 normal)
{
    if (normal.z > 0.5) return 1.0;
    if (normal.x > 0.5) return 0.95;
    if (normal.x < -0.5) return 0.89;
    if (normal.y > 0.5) return 0.92;
    return 0.86;
}

float wrap(float value, float period)
{
    return value - period * floor(value / period);
}

// How far one block's shade is from the facade's, by its place in a fixed set of
// blocks that repeats across the whole facade. Every row of the set sums to nothing,
// so the facade keeps its tone.
float block_offset(float column, float row)
{
    const float4 set_row[3] =
    {
        float4( 0.020, -0.010,  0.010, -0.020),
        float4(-0.010,  0.020, -0.020,  0.010),
        float4( 0.010, -0.020,  0.020, -0.010)
    };

    const float4 offsets = set_row[(int)row];
    const int index = (int)column;

    if (index == 0) return offsets.x;
    if (index == 1) return offsets.y;
    if (index == 2) return offsets.z;
    return offsets.w;
}

float4 main(Input input) : SV_Target0
{
    const bool is_side = abs(input.normal.z) < 0.5;

    float2 uv = input.world.xy;

    if (is_side)
    {
        uv = float2(abs(input.normal.x) > 0.5 ? input.world.y : input.world.x, input.world.z);
    }

    const float2 width = fwidth(uv);
    const float footprint = max(max(width.x, width.y), 1e-5);
    const float2 block = floor(uv);
    const float2 inside = uv - block;

    // The blocks differ from one another only a little, in shade and in tone.
    const float offset = block_offset(wrap(block.x, BLOCK_SET_WIDTH), wrap(block.y, BLOCK_SET_HEIGHT)) * BLOCK_VARIATION * detail(1.0, footprint);
    float3 tint = float3(1.0 + offset, 1.0 + 0.5 * offset, 1.0 - 0.5 * offset);

    if (is_side)
    {
        // Each floor ends at a dark band of slab.
        const float is_slab = wrap(block.y, FLOOR_HEIGHT) < SLAB_ROWS ? 1.0 : 0.0;
        const float band = lerp(1.0, SLAB_SHADE, is_slab);

        tint *= lerp(FLOOR_AVERAGE, band, detail(SLAB_ROWS, footprint));

        // The streets fall away into the dark.
        tint *= lerp(0.6, 1.0, saturate((input.world.z - STREET_LIGHT_Z + STREET_DARK_DEPTH) / STREET_DARK_DEPTH));
    }

    // Faint seams between blocks, faded to their average when too fine to draw.
    const float2 edge = min(inside, 1.0 - inside);
    const float2 groove = 1.0 - smoothstep(GROOVE_HALF_WIDTH - width, GROOVE_HALF_WIDTH + width, edge);
    const float groove_cover = lerp(GROOVE_SHARE, max(groove.x, groove.y), detail(1.0, footprint));
    tint *= 1.0 - GROOVE_SHADE * groove_cover;

    const float3 color = input.color * tint * side_light(input.normal) * input.light.rgb;
    const float haze = smoothstep(0.0, 1.0, saturate((length(input.eye) - input.haze_range.x) * input.haze_range.y));

    return float4(lerp(color, input.haze_color.rgb, haze), 1.0);
}
