// ============================================================================
// File:    src/app/design.c
// Layer:   app
// Purpose: Reference tables, edits and files of the designs declared in
//          app/design.h.
// ============================================================================

#include "app/design.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <assert.h>
#include <string.h>

// Version of the format, on the first line of every file.
#define VOXEL_DESIGN_FILE_VERSION 1

// What each design is for and where it is kept. Rows are in DesignTarget order.
const DesignTargetRecord DESIGN_TARGET_TABLE[DESIGN_TARGET_COUNT] =
{
    {
        DESIGN_KIND_VOXEL, 0, ITEM_TYPE_JUDGE_CROWN,
        "Judge's Crown",
        "The crown your judge wears, the mark of who rules the tribe.",
        "judge_crown",
        "judge_crown.ldv",
        "Your judge now wears the crown you designed."
    },
    {
        DESIGN_KIND_VOXEL, 1, ITEM_TYPE_MILITARY_CAP,
        "Military Cap",
        "The cap your soldiers wear, the mark of the tribe's Military.",
        "military_cap",
        "military_cap.ldv",
        "Your soldiers now wear the cap you designed."
    },
    {
        DESIGN_KIND_VOXEL, 2, ITEM_TYPE_MERCHANT_CAP,
        "Merchant's Cap",
        "The cap your traders wear, the mark of the tribe's Economic agents.",
        "merchant_cap",
        "merchant_cap.ldv",
        "Your traders now wear the cap you designed."
    },
    {
        DESIGN_KIND_VOXEL, 3, ITEM_TYPE_HEAD_WRAP,
        "Head Wrap",
        "The wrap your faithful wear, the mark of the tribe's Religious agents.",
        "head_wrap",
        "head_wrap.ldv",
        "Your faithful now wear the wrap you designed."
    },
    {
        DESIGN_KIND_PATTERN, 0, ITEM_TYPE_COUNT,
        "Tribal Insignia",
        "Your tribe carves it into the totems before its temple.",
        "insignia",
        "insignia.png",
        "Your tribe now carves your insignia into its totems."
    },
    {
        DESIGN_KIND_PATTERN, 1, ITEM_TYPE_COUNT,
        "Corner Post",
        "The post your tribe sets at every corner of every room it builds.",
        "corner_post",
        "corner_post.png",
        "Your tribe now sets your corner post into what it builds."
    }
};

// The colors offered to the player to design with: red, green, blue. Rows are in the order of the
// swatches, row by row.
const u8 DESIGN_PALETTE[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS] =
{
    // Metals and stones.
    { 198, 156,  54 }, { 232, 200,  96 }, { 150, 104,  40 }, { 184, 188, 196 },
    { 120, 124, 132 }, {  92,  88,  82 }, {  58,  55,  51 }, {  24,  24,  28 },
    // Bone, cloth and wood.
    { 240, 236, 224 }, { 214, 204, 178 }, { 160, 120,  80 }, {  96,  68,  42 },
    // The colors of the four nations, and their dark shades.
    {  60, 160,  96 }, {  64, 116, 204 }, { 136,  82, 204 }, { 204,  64,  76 },
    {  36,  96,  58 }, {  38,  70, 122 }, {  82,  49, 122 }, { 122,  38,  46 },
    // Dyes.
    { 228, 132,  48 }, { 236, 212,  72 }, {  72, 188, 196 }, { 220, 120, 168 }
};

// How bright the face of a voxel is drawn, by the way it looks. The model shader does no lighting,
// so the shading is part of the color, as on the actor's texture: lightest on top, darker on the
// sides facing along Y than along X, and darkest underneath. Rows are in Direction order.
const f32 DESIGN_FACE_SHADE[DIRECTION_COUNT] = { 1.00f, 1.00f, 0.88f, 0.88f, 1.25f, 0.72f };

// The wearer's head as seen from the head slot: the actor model's body up to its brow and the two
// steps of its head above it. Nothing can be put inside it, and what is put against it rests on it.
// Rows are from the bottom up.
const DesignBox DESIGN_HEAD_BOX[DESIGN_HEAD_BOX_COUNT] =
{
    // min x, y, z            max x, y, z
    { { -18, -18, -200 }, { 18, 18,  9 } },
    { { -15, -15,    9 }, { 15, 15, 15 } },
    { { -11, -11,   15 }, { 11, 11, 21 } }
};

// Finds where a voxel is kept in a design's voxel column. The coordinates must lie in the volume.
static s32
voxel_design_index(const s32 x,
                   const s32 y,
                   const s32 z)
{
    return (
        (((z - VOXEL_DESIGN_MIN_Z) * VOXEL_DESIGN_SIZE_Y + (y - VOXEL_DESIGN_MIN_Y)) *
            VOXEL_DESIGN_SIZE_X) +
        (x - VOXEL_DESIGN_MIN_X)
    );
}

// Finds a color in a design's table. Returns its number, from 1, or 0 when the table does not have
// it.
static s32
voxel_design_find_color(const VoxelDesign *design,
                        const u8 *color)
{
    for (s32 row = 0; row < design->color_count; ++row)
    {
        if (memcmp(design->color[row], color, DESIGN_COLOR_CHANNELS) == 0)
        {
            return row + 1;
        }
    }

    return 0;
}

// Finds the number of a color in a design's table, adding the color if it is not there, after
// dropping the colors no voxel uses if the table is full. Returns 0 when there is no room for it.
// Compacting the table renumbers the design's voxels.
static s32
voxel_design_take_color(VoxelDesign *design,
                        const u8 *color)
{
    s32 number = voxel_design_find_color(design, color);

    if (number == 0 && design->color_count == VOXEL_DESIGN_COLOR_CAPACITY)
    {
        voxel_design_compact(design);
    }

    if (number == 0 && design->color_count < VOXEL_DESIGN_COLOR_CAPACITY)
    {
        memcpy(design->color[design->color_count], color, DESIGN_COLOR_CHANNELS);
        design->color_count += 1;
        number = design->color_count;
    }

    return number;
}

// Finds the design that gives a worn item its look. Returns the target whose item_type is the item,
// or DESIGN_TARGET_COUNT when no design is of it.
DesignTarget
design_get_item_target(const ItemType item_type)
{
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        if (DESIGN_TARGET_TABLE[target].item_type == item_type)
        {
            return (DesignTarget)target;
        }
    }

    return DESIGN_TARGET_COUNT;
}

// Empties a voxel design: no voxels and no colors.
void
voxel_design_clear(VoxelDesign *design)
{
    memset(design, 0, sizeof(*design));
}

// Tests whether a voxel lies inside the volume of a voxel design.
int
voxel_design_contains(const s32 x,
                      const s32 y,
                      const s32 z)
{
    return x >= VOXEL_DESIGN_MIN_X && x < VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X &&
        y >= VOXEL_DESIGN_MIN_Y && y < VOXEL_DESIGN_MIN_Y + VOXEL_DESIGN_SIZE_Y &&
        z >= VOXEL_DESIGN_MIN_Z && z < VOXEL_DESIGN_MIN_Z + VOXEL_DESIGN_SIZE_Z;
}

// Tests whether a voxel lies inside the wearer's head, that is, inside one of DESIGN_HEAD_BOX.
int
voxel_design_is_head(const s32 x,
                     const s32 y,
                     const s32 z)
{
    for (s32 row = 0; row < DESIGN_HEAD_BOX_COUNT; ++row)
    {
        const DesignBox *box = &DESIGN_HEAD_BOX[row];

        if (x >= box->min[AXIS_X] && x < box->max[AXIS_X] &&
            y >= box->min[AXIS_Y] && y < box->max[AXIS_Y] &&
            z >= box->min[AXIS_Z] && z < box->max[AXIS_Z])
        {
            return true;
        }
    }

    return false;
}

// Finds the color number of a voxel, from 1. Returns 0 for an empty voxel or one outside the
// volume.
s32
voxel_design_get(const VoxelDesign *design,
                 const s32 x,
                 const s32 y,
                 const s32 z)
{
    if (!voxel_design_contains(x, y, z))
    {
        return 0;
    }

    return design->voxel[voxel_design_index(x, y, z)];
}

// Drops the colors no voxel uses from a design's table, keeping the order of the others and
// renumbering the voxels to match.
void
voxel_design_compact(VoxelDesign *design)
{
    s32 used[VOXEL_DESIGN_COLOR_CAPACITY + 1];
    s32 renumber[VOXEL_DESIGN_COLOR_CAPACITY + 1];
    s32 kept_count = 0;

    memset(used, 0, sizeof(used));
    memset(renumber, 0, sizeof(renumber));

    for (s32 index = 0; index < VOXEL_DESIGN_VOLUME; ++index)
    {
        used[design->voxel[index]] = true;
    }

    for (s32 row = 0; row < design->color_count; ++row)
    {
        if (used[row + 1])
        {
            memmove(design->color[kept_count], design->color[row], DESIGN_COLOR_CHANNELS);
            renumber[row + 1] = kept_count + 1;
            ++kept_count;
        }
    }

    for (s32 index = 0; index < VOXEL_DESIGN_VOLUME; ++index)
    {
        design->voxel[index] = (u8)renumber[design->voxel[index]];
    }

    design->color_count = kept_count;
}

// Fills a voxel with a color, adding the color to the design's table if it is not there yet.
// Returns false when the voxel lies outside the volume or inside the wearer's head, or when the
// table has no room for another color even after dropping the colors no voxel uses.
int
voxel_design_paint(VoxelDesign *design,
                   const s32 x,
                   const s32 y,
                   const s32 z,
                   const u8 *color)
{
    if (!voxel_design_contains(x, y, z) || voxel_design_is_head(x, y, z))
    {
        return false;
    }

    const s32 number = voxel_design_take_color(design, color);

    if (number == 0)
    {
        return false;
    }

    design->voxel[voxel_design_index(x, y, z)] = (u8)number;

    return true;
}

// Gives a color to a filled voxel and to every voxel joined to it, side to side, through voxels of
// the color it had. Returns the number of voxels that changed, which is 0 when the voxel is empty,
// already has the color, or the table has no room for another color.
s32
voxel_design_fill(VoxelDesign *design,
                  const s32 x,
                  const s32 y,
                  const s32 z,
                  const u8 *color)
{
    // Voxels still to spread from; each is pushed once, as it is recolored.
    static s32 stack[VOXEL_DESIGN_VOLUME][AXIS_COUNT];

    if (voxel_design_get(design, x, y, z) == 0)
    {
        return 0;
    }

    // Taking the color may compact the table, which renumbers the voxels, so the
    // color to replace is read after it.
    const s32 number = voxel_design_take_color(design, color);
    const s32 target = voxel_design_get(design, x, y, z);
    s32 count = 0;
    s32 stack_count = 0;

    if (number == 0 || number == target)
    {
        return 0;
    }

    design->voxel[voxel_design_index(x, y, z)] = (u8)number;
    stack[0][AXIS_X] = x;
    stack[0][AXIS_Y] = y;
    stack[0][AXIS_Z] = z;
    stack_count = 1;

    while (stack_count > 0)
    {
        const s32 *cell = stack[--stack_count];
        const s32 cell_x = cell[AXIS_X];
        const s32 cell_y = cell[AXIS_Y];
        const s32 cell_z = cell[AXIS_Z];

        ++count;

        for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
        {
            const s32 next_x = cell_x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = cell_y + DIRECTION_NORMAL[direction][AXIS_Y];
            const s32 next_z = cell_z + DIRECTION_NORMAL[direction][AXIS_Z];

            if (voxel_design_get(design, next_x, next_y, next_z) == target)
            {
                design->voxel[voxel_design_index(next_x, next_y, next_z)] = (u8)number;
                stack[stack_count][AXIS_X] = next_x;
                stack[stack_count][AXIS_Y] = next_y;
                stack[stack_count][AXIS_Z] = next_z;
                ++stack_count;
            }
        }
    }

    return count;
}

// Empties a voxel. Returns true when a filled voxel was emptied.
int
voxel_design_erase(VoxelDesign *design,
                   const s32 x,
                   const s32 y,
                   const s32 z)
{
    if (voxel_design_get(design, x, y, z) == 0)
    {
        return false;
    }

    design->voxel[voxel_design_index(x, y, z)] = 0;

    return true;
}

// Counts the filled voxels of a design.
s32
voxel_design_count(const VoxelDesign *design)
{
    s32 count = 0;

    for (s32 index = 0; index < VOXEL_DESIGN_VOLUME; ++index)
    {
        count += design->voxel[index] != 0;
    }

    return count;
}

// Reads a voxel design from a text file of one record to a line: "ldv 1" first, then "color <red>
// <green> <blue>" for each color in order, and "run <x> <y> <z> <length> <color number>" for each
// run of voxels of one color along X. A line starting with # is a comment. The design is emptied
// first. Runs outside the volume, inside the head or with an unknown color are left out, and so are
// lines that cannot be read. Returns true when the file could be read and starts with the "ldv 1"
// line.
int
voxel_design_load(VoxelDesign *design,
                  const char *path)
{
    voxel_design_clear(design);

    size_t file_size = 0;
    char *file_data = (char *)SDL_LoadFile(path, &file_size);

    if (file_data == NULL)
    {
        return false;
    }

    int has_header = false;
    char *line = file_data;

    while (line != NULL && *line != '\0')
    {
        char *next_line = SDL_strchr(line, '\n');

        if (next_line != NULL)
        {
            *next_line = '\0';
            ++next_line;
        }

        int version = 0;
        int red = 0;
        int green = 0;
        int blue = 0;
        int x = 0;
        int y = 0;
        int z = 0;
        int length = 0;
        int number = 0;

        if (line[0] == '#')
        {
            // A comment.
        }
        else if (!has_header)
        {
            // Nothing is read from a file that does not say what it is.
            if (SDL_sscanf(line, "ldv %d", &version) != 1 || version != VOXEL_DESIGN_FILE_VERSION)
            {
                break;
            }

            has_header = true;
        }
        else if (SDL_sscanf(line, "color %d %d %d", &red, &green, &blue) == 3)
        {
            if (design->color_count < VOXEL_DESIGN_COLOR_CAPACITY)
            {
                design->color[design->color_count][0] = (u8)SDL_clamp(red, 0, 255);
                design->color[design->color_count][1] = (u8)SDL_clamp(green, 0, 255);
                design->color[design->color_count][2] = (u8)SDL_clamp(blue, 0, 255);
                design->color_count += 1;
            }
        }
        else if (SDL_sscanf(line, "run %d %d %d %d %d", &x, &y, &z, &length, &number) == 5)
        {
            if (
                number >= 1 &&
                number <= design->color_count &&
                length > 0 &&
                length <= VOXEL_DESIGN_SIZE_X
            )
            {
                for (s32 step = 0; step < length; ++step)
                {
                    if (
                        voxel_design_contains(x + step, y, z) &&
                        !voxel_design_is_head(x + step, y, z)
                    )
                    {
                        design->voxel[voxel_design_index(x + step, y, z)] = (u8)number;
                    }
                }
            }
        }

        line = next_line;
    }

    SDL_free(file_data);

    if (!has_header)
    {
        voxel_design_clear(design);
    }

    return has_header;
}

// Writes a voxel design to a file, replacing it if it exists, in the format voxel_design_load
// reads. Returns true when the file was written.
int
voxel_design_save(const VoxelDesign *design,
                  const char *path)
{
    SDL_IOStream *stream = SDL_IOFromFile(path, "w");

    if (stream == NULL)
    {
        return false;
    }

    int is_written = SDL_IOprintf(
        stream,
        "# Last Ditch voxel design\nldv %d\n",
        VOXEL_DESIGN_FILE_VERSION
    ) > 0;

    for (s32 row = 0; is_written && row < design->color_count; ++row)
    {
        is_written = SDL_IOprintf(
            stream, "color %d %d %d\n",
            (int)design->color[row][0], (int)design->color[row][1], (int)design->color[row][2]
        ) > 0;
    }

    for (
        s32 z = VOXEL_DESIGN_MIN_Z;
        is_written && z < VOXEL_DESIGN_MIN_Z + VOXEL_DESIGN_SIZE_Z;
        ++z
    )
    {
        for (
            s32 y = VOXEL_DESIGN_MIN_Y;
            is_written && y < VOXEL_DESIGN_MIN_Y + VOXEL_DESIGN_SIZE_Y;
            ++y
        )
        {
            s32 x = VOXEL_DESIGN_MIN_X;

            while (is_written && x < VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X)
            {
                const s32 number = voxel_design_get(design, x, y, z);
                s32 length = 1;

                while (
                    voxel_design_get(design, x + length, y, z) == number &&
                    voxel_design_contains(x + length, y, z)
                )
                {
                    ++length;
                }

                if (number != 0)
                {
                    is_written = SDL_IOprintf(
                        stream,
                        "run %d %d %d %d %d\n",
                        (int)x,
                        (int)y,
                        (int)z,
                        (int)length,
                        (int)number
                    ) > 0;
                }

                x += length;
            }
        }
    }

    return SDL_CloseIO(stream) && is_written;
}

// Finds one pixel of a pattern, by column from the left and row from the top. Returns a pointer to
// the pixel's red, green, blue and opacity, or NULL outside the pattern.
const u8 *
pattern_design_get(const PatternDesign *pattern,
                   const s32 x,
                   const s32 y)
{
    if (x < 0 || x >= PATTERN_DESIGN_SIZE || y < 0 || y >= PATTERN_DESIGN_SIZE)
    {
        return NULL;
    }

    return &pattern->pixel[(y * PATTERN_DESIGN_SIZE + x) * PATTERN_DESIGN_BYTES_PER_PIXEL];
}

// Paints one pixel of a pattern, fully opaque. Returns true when the pixel lies in the pattern and
// changed.
int
pattern_design_paint(PatternDesign *pattern,
                     const s32 x,
                     const s32 y,
                     const u8 *color)
{
    if (x < 0 || x >= PATTERN_DESIGN_SIZE || y < 0 || y >= PATTERN_DESIGN_SIZE)
    {
        return false;
    }

    u8 *pixel = &pattern->pixel[(y * PATTERN_DESIGN_SIZE + x) * PATTERN_DESIGN_BYTES_PER_PIXEL];

    if (memcmp(pixel, color, DESIGN_COLOR_CHANNELS) == 0 && pixel[3] == 255)
    {
        return false;
    }

    memcpy(pixel, color, DESIGN_COLOR_CHANNELS);
    pixel[3] = 255;

    return true;
}

// Paints a pixel and every pixel joined to it, side to side, through pixels of exactly the color it
// had, fully opaque. Returns the number of pixels that changed, which is 0 outside the pattern or
// when the pixel already has the color.
s32
pattern_design_fill(PatternDesign *pattern,
                    const s32 x,
                    const s32 y,
                    const u8 *color)
{
    // Pixels still to spread from; each is pushed once, as it is painted.
    static s32 stack[PATTERN_DESIGN_SIZE * PATTERN_DESIGN_SIZE][2];
    static const s32 step[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    const u8 *start = pattern_design_get(pattern, x, y);
    u8 target[PATTERN_DESIGN_BYTES_PER_PIXEL];
    s32 count = 0;
    s32 stack_count = 0;

    if (start == NULL || (memcmp(start, color, DESIGN_COLOR_CHANNELS) == 0 && start[3] == 255))
    {
        return 0;
    }

    memcpy(target, start, sizeof(target));

    pattern_design_paint(pattern, x, y, color);
    stack[0][0] = x;
    stack[0][1] = y;
    stack_count = 1;

    while (stack_count > 0)
    {
        const s32 *cell = stack[--stack_count];
        const s32 cell_x = cell[0];
        const s32 cell_y = cell[1];

        ++count;

        for (s32 side = 0; side < 4; ++side)
        {
            const s32 next_x = cell_x + step[side][0];
            const s32 next_y = cell_y + step[side][1];
            const u8 *next = pattern_design_get(pattern, next_x, next_y);

            if (next != NULL && memcmp(next, target, sizeof(target)) == 0)
            {
                pattern_design_paint(pattern, next_x, next_y, color);
                stack[stack_count][0] = next_x;
                stack[stack_count][1] = next_y;
                ++stack_count;
            }
        }
    }

    return count;
}

// Reads a pattern from an image file, which must be PATTERN_DESIGN_SIZE pixels to a side. Returns
// true when the image could be read and has the right size; the pattern is left as it was
// otherwise.
int
pattern_design_load(PatternDesign *pattern,
                    const char *path)
{
    SDL_Surface *loaded = IMG_Load(path);

    if (loaded == NULL)
    {
        return false;
    }

    SDL_Surface *surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(loaded);

    if (surface == NULL)
    {
        return false;
    }

    int is_loaded = surface->w == PATTERN_DESIGN_SIZE && surface->h == PATTERN_DESIGN_SIZE;

    if (is_loaded && SDL_LockSurface(surface))
    {
        const size_t row_size = (size_t)PATTERN_DESIGN_SIZE * PATTERN_DESIGN_BYTES_PER_PIXEL;

        for (s32 row = 0; row < PATTERN_DESIGN_SIZE; ++row)
        {
            memcpy(
                &pattern->pixel[(size_t)row * row_size],
                (const u8 *)surface->pixels + (size_t)row * (size_t)surface->pitch,
                row_size
            );
        }

        SDL_UnlockSurface(surface);
    }
    else
    {
        is_loaded = false;
    }

    SDL_DestroySurface(surface);

    return is_loaded;
}

// Writes a pattern to a PNG image, replacing the file if it exists. Returns true when the image was
// written.
int
pattern_design_save(const PatternDesign *pattern,
                    const char *path)
{
    // The surface only borrows the pixels, and nothing writes through it.
    SDL_Surface *surface = SDL_CreateSurfaceFrom(
        PATTERN_DESIGN_SIZE, PATTERN_DESIGN_SIZE,
        SDL_PIXELFORMAT_RGBA32,
        (void *)pattern->pixel,
        PATTERN_DESIGN_SIZE * PATTERN_DESIGN_BYTES_PER_PIXEL
    );

    if (surface == NULL)
    {
        return false;
    }

    const int is_saved = IMG_SavePNG(surface, path);

    SDL_DestroySurface(surface);

    return is_saved;
}

// The generation rows of each nation lie together, in NationType order, with no others
// among them.
typedef char DesignGenerationFaceCheck[
    (FACE_TYPE_INSIGNIA_WOLF_G16 - FACE_TYPE_INSIGNIA_BEAR_G01 + 1 ==
        NATION_TYPE_COUNT * DESIGN_GENERATION_CAPACITY) ? 1 : -1
];
typedef char DesignGenerationBlockCheck[
    (BLOCK_TYPE_INSIGNIA_WOLF_G16 - BLOCK_TYPE_INSIGNIA_BEAR_G01 + 1 ==
        NATION_TYPE_COUNT * DESIGN_GENERATION_CAPACITY) ? 1 : -1
];
typedef char DesignPostFaceCheck[
    (FACE_TYPE_CORNER_POST_WOLF_G16 - FACE_TYPE_CORNER_POST_BEAR_G01 + 1 ==
        NATION_TYPE_COUNT * DESIGN_GENERATION_CAPACITY) ? 1 : -1
];
typedef char DesignPostBlockCheck[
    (BLOCK_TYPE_CORNER_POST_WOLF_G16 - BLOCK_TYPE_CORNER_POST_BEAR_G01 + 1 ==
        NATION_TYPE_COUNT * DESIGN_GENERATION_CAPACITY) ? 1 : -1
];

// Finds the face type that shows one generation of one of a nation's patterns, its insignia or its
// corner post (DESIGN_TARGET_INSIGNIA or DESIGN_TARGET_CORNER_POST). The generation is from 0 to
// DESIGN_GENERATION_CAPACITY - 1, and the result is FACE_TYPE_<target>_<nation>_G<generation + 1>.
FaceType
design_get_generation_face(const DesignTarget target,
                           const NationType nation_type,
                           const s32 generation)
{
    const FaceType first = target == DESIGN_TARGET_CORNER_POST
        ? FACE_TYPE_CORNER_POST_BEAR_G01
        : FACE_TYPE_INSIGNIA_BEAR_G01;

    return (FaceType)(first + nation_type * DESIGN_GENERATION_CAPACITY + generation);
}

// Finds the block that shows one generation of one of a nation's patterns, its insignia or its
// corner post (DESIGN_TARGET_INSIGNIA or DESIGN_TARGET_CORNER_POST). The generation is from 0 to
// DESIGN_GENERATION_CAPACITY - 1, and the result is BLOCK_TYPE_<target>_<nation>_G<generation + 1>.
BlockType
design_get_generation_block(const DesignTarget target,
                            const NationType nation_type,
                            const s32 generation)
{
    const BlockType first = target == DESIGN_TARGET_CORNER_POST
        ? BLOCK_TYPE_CORNER_POST_BEAR_G01
        : BLOCK_TYPE_INSIGNIA_BEAR_G01;

    return (BlockType)(first + nation_type * DESIGN_GENERATION_CAPACITY + generation);
}

// Finds the face type that shows the pattern a nation uses now, which the editor's changes are seen
// on at once: for the insignia, the one its totems show. The target is DESIGN_TARGET_INSIGNIA or
// DESIGN_TARGET_CORNER_POST, and the result is FACE_TYPE_<target>_<nation>.
FaceType
design_get_pattern_face(const DesignTarget target,
                        const NationType nation_type)
{
    return (FaceType)(
        (
            target == DESIGN_TARGET_CORNER_POST
                ? FACE_TYPE_CORNER_POST_BEAR
                : FACE_TYPE_INSIGNIA_BEAR
        ) +
        nation_type
    );
}
