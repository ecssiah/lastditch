// ============================================================================
// File:    tools/box_model.c
// Layer:   tool
// Purpose: Implementation of the box model generator declared in
//          tools/box_model.h.
// ============================================================================

#include "box_model.h"

#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "asset_data.h"
#include "image.h"

// ----------------------------------------------------------------------------
// Enum:    FaceDirection
// Purpose: The way a face of a box looks; the key of FACE_DIRECTION_TABLE.
// ----------------------------------------------------------------------------
typedef enum FaceDirection
{
    // Looking along +X.
    FACE_DIRECTION_POSITIVE_X,
    // Looking along -X.
    FACE_DIRECTION_NEGATIVE_X,
    // Looking along +Y.
    FACE_DIRECTION_POSITIVE_Y,
    // Looking along -Y.
    FACE_DIRECTION_NEGATIVE_Y,
    // Looking up.
    FACE_DIRECTION_POSITIVE_Z,
    // Looking down.
    FACE_DIRECTION_NEGATIVE_Z,
    // Number of directions.
    FACE_DIRECTION_COUNT
} FaceDirection;

// ----------------------------------------------------------------------------
// Record:  FaceDirectionRecord
// Purpose: Row type of FACE_DIRECTION_TABLE.
// ----------------------------------------------------------------------------
typedef struct FaceDirectionRecord
{
    // Name, which orders swatches of the same size and material.
    const char *name;

    // Axis the face looks along: 0, 1 or 2 for X, Y or Z.
    s32 axis;

    // Non-zero when it looks along the axis, not against it.
    s32 is_positive;

    // First axis the face spans.
    s32 a;

    // Second axis the face spans: a cross b is the outward normal, so that corners
    // taken in a, a + b, b order run counterclockwise seen from outside.
    s32 b;

    // Shade its color is multiplied by: lightest on top, darker on the sides
    // facing along Y than along X, and darkest underneath, as on the actor.
    f64 shade;
} FaceDirectionRecord;

// ----------------------------------------------------------------------------
// Reference: FACE_DIRECTION_TABLE
// Purpose:   How each direction a face looks is laid out and shaded.
// Key:       FaceDirection
// Order:     the order a box's faces are written in
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const FaceDirectionRecord FACE_DIRECTION_TABLE[FACE_DIRECTION_COUNT] =
{
    { "+x", 0, 1, 1, 2, 1.00 },
    { "-x", 0, 0, 2, 1, 1.00 },
    { "+y", 1, 1, 2, 0, 0.88 },
    { "-y", 1, 0, 0, 2, 0.88 },
    { "+z", 2, 1, 0, 1, 1.25 },
    { "-z", 2, 0, 1, 0, 0.72 },
};

// ----------------------------------------------------------------------------
// Constants: plate shades
// Purpose:   The shades the plates of MATERIAL_PATTERN_PLATES take in turn.
// ----------------------------------------------------------------------------
// Number of shades.
#define PLATE_SHADE_COUNT 5

static const f64 PLATE_SHADE[PLATE_SHADE_COUNT] = { 0.95, 1.0, 1.03, 0.98, 1.01 };

// ----------------------------------------------------------------------------
// Record:  Piece
// Purpose: A rectangle of a face, along its two axes, in pixels.
// ----------------------------------------------------------------------------
typedef struct Piece
{
    // Start along the face's first axis.
    s32 a0;
    // End along the face's first axis.
    s32 a1;
    // Start along the face's second axis.
    s32 b0;
    // End along the face's second axis.
    s32 b1;
} Piece;

// ----------------------------------------------------------------------------
// Record:  Face
// Purpose: One visible rectangle of a model's surface, ready to be written.
// ----------------------------------------------------------------------------
typedef struct Face
{
    // [FK -> FACE_DIRECTION_TABLE] Way it looks.
    s32 direction;

    // Corner it starts at, in pixels.
    s32 origin[3];

    // Length along the direction's first axis, in pixels.
    s32 length_a;

    // Length along the direction's second axis, in pixels.
    s32 length_b;

    // [FK -> Swatch row] Swatch of the texture it shares.
    s32 swatch;
} Face;

// ----------------------------------------------------------------------------
// Record:  Swatch
// Purpose: The part of a texture all faces of one material looking one way share,
//          as large as the largest of them, its longer side along U.
// ----------------------------------------------------------------------------
typedef struct Swatch
{
    // [FK -> BoxModelRecord.materials row] Material painted on it.
    s32 material;

    // [FK -> FACE_DIRECTION_TABLE] Way its faces look.
    s32 direction;

    // Width, in texels.
    s32 width;

    // Height, in texels.
    s32 height;

    // Column of its top left texel in the texture.
    s32 x;

    // Row of its top left texel in the texture, from the top.
    s32 y;
} Swatch;

// ----------------------------------------------------------------------------
// State:   BoxModelLayout
// Purpose: The faces and swatches of the model being written, held in fixed
//          buffers so that writing one never allocates.
// ----------------------------------------------------------------------------
typedef struct BoxModelLayout
{
    // Number of faces.
    s32 face_count;

    // The visible faces, in the order they are written.
    Face face[BOX_MODEL_FACE_CAPACITY];

    // Number of swatches.
    s32 swatch_count;

    // The swatches, in the order their first face was found.
    Swatch swatch[BOX_MODEL_SWATCH_CAPACITY];

    // The materials the swatches are named by, while they are sorted.
    const MaterialRecord *materials;
} BoxModelLayout;

// The layout of the model being written.
static BoxModelLayout box_model_layout;
// The texture being painted.
static Image box_model_image;
// The voxels of the design being written, with each its color, from 1, or 0.
static u8 box_model_voxel[BOX_MODEL_VOXEL_SPAN][BOX_MODEL_VOXEL_SPAN][BOX_MODEL_VOXEL_SPAN];

// ----------------------------------------------------------------------------
// Function: box_model_subtract
// Purpose:  Cuts a rectangle out of a piece, leaving the parts of the piece outside
//           it: the piece itself where they do not meet, nothing where it is
//           covered, and otherwise up to four parts: below the cut, above it, and
//           to either side of it between.
// Params:   piece  - the piece
//           cut    - the rectangle cut out
//           output - receives the parts
//           count  - number of parts in output, added to
// Returns:  nothing; the tool stops if the parts do not fit.
// Reads:    arguments only
// Writes:   output, count
// ----------------------------------------------------------------------------
static void
box_model_subtract(const Piece piece,
                   const Piece cut,
                   Piece *output,
                   s32 *count)
{
    Piece part[4];
    s32 part_count = 0;

    if (cut.a0 >= piece.a1 || cut.a1 <= piece.a0 || cut.b0 >= piece.b1 || cut.b1 <= piece.b0)
    {
        part[part_count++] = piece;
    }
    else
    {
        const s32 middle_b0 = cut.b0 > piece.b0 ? cut.b0 : piece.b0;
        const s32 middle_b1 = cut.b1 < piece.b1 ? cut.b1 : piece.b1;

        if (cut.b0 > piece.b0)
        {
            part[part_count++] = (Piece){ piece.a0, piece.a1, piece.b0, cut.b0 };
        }

        if (cut.b1 < piece.b1)
        {
            part[part_count++] = (Piece){ piece.a0, piece.a1, cut.b1, piece.b1 };
        }

        if (cut.a0 > piece.a0)
        {
            part[part_count++] = (Piece){ piece.a0, cut.a0, middle_b0, middle_b1 };
        }

        if (cut.a1 < piece.a1)
        {
            part[part_count++] = (Piece){ cut.a1, piece.a1, middle_b0, middle_b1 };
        }
    }

    for (s32 index = 0; index < part_count; ++index)
    {
        if (*count >= BOX_MODEL_PIECE_CAPACITY)
        {
            tool_fail("a face is cut into more than %d pieces", BOX_MODEL_PIECE_CAPACITY);
        }

        output[(*count)++] = part[index];
    }
}

// ----------------------------------------------------------------------------
// Function: box_model_hide
// Purpose:  Cuts out of the pieces of a face whatever of them a solid lies against
//           from outside.
// Params:   solid     - the solid box
//           direction - the face's direction
//           outside   - the pixel just outside the face, along its normal
//           piece     - the pieces, replaced by what is left of them
//           count     - number of pieces, updated
// Returns:  nothing
// Reads:    FACE_DIRECTION_TABLE
// Writes:   piece, count
// ----------------------------------------------------------------------------
static void
box_model_hide(const BoxRecord *solid,
               const s32 direction,
               const s32 outside,
               Piece *piece,
               s32 *count)
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_TABLE[direction];
    static Piece left[BOX_MODEL_PIECE_CAPACITY];
    s32 left_count = 0;

    if (!(solid->low[record->axis] <= outside && outside < solid->high[record->axis]))
    {
        return;
    }

    const Piece cut =
    {
        solid->low[record->a],
        solid->high[record->a],
        solid->low[record->b],
        solid->high[record->b]
    };

    for (s32 index = 0; index < *count; ++index)
    {
        box_model_subtract(piece[index], cut, left, &left_count);
    }

    memcpy(piece, left, sizeof(Piece) * (size_t)left_count);
    *count = left_count;
}

// ----------------------------------------------------------------------------
// Function: box_model_find_swatch
// Purpose:  Finds the swatch of a material and direction, adding it if it is new,
//           and makes it large enough for a face.
// Params:   layout    - layout of the model
//           material  - material of the face
//           direction - direction of the face
//           length_a  - length of the face along its first axis
//           length_b  - length of the face along its second axis
// Returns:  Row of the swatch.
// Reads:    layout.swatch
// Writes:   layout.swatch, layout.swatch_count
// ----------------------------------------------------------------------------
static s32
box_model_find_swatch(BoxModelLayout *layout,
                      const s32 material,
                      const s32 direction,
                      const s32 length_a,
                      const s32 length_b)
{
    const s32 width = length_a > length_b ? length_a : length_b;
    const s32 height = length_a > length_b ? length_b : length_a;
    s32 row = 0;

    while (
        row < layout->swatch_count &&
        (
            layout->swatch[row].material != material ||
            layout->swatch[row].direction != direction
        )
    )
    {
        ++row;
    }

    if (row == layout->swatch_count)
    {
        if (row >= BOX_MODEL_SWATCH_CAPACITY)
        {
            tool_fail("a model has more than %d swatches", BOX_MODEL_SWATCH_CAPACITY);
        }

        layout->swatch[row] = (Swatch){ material, direction, 0, 0, 0, 0 };
        layout->swatch_count += 1;
    }

    Swatch *swatch = &layout->swatch[row];

    swatch->width = width > swatch->width ? width : swatch->width;
    swatch->height = height > swatch->height ? height : swatch->height;

    return row;
}

// ----------------------------------------------------------------------------
// Function: box_model_add_face
// Purpose:  Adds a visible piece of a face to the layout, cut into tiles of at most
//           the model's tile size a side, which share the swatch of their material:
//           the pattern carries on across them, and the texture stays small.
// Params:   model     - the model
//           layout    - layout to add to
//           box       - the box the face is of
//           direction - the face's direction
//           plane     - where the face lies along its axis, in pixels
//           piece     - the visible piece
// Returns:  nothing; the tool stops if the faces do not fit.
// Reads:    model.tile_size, FACE_DIRECTION_TABLE
// Writes:   layout.face, layout.face_count, layout.swatch
// ----------------------------------------------------------------------------
static void
box_model_add_face(const BoxModelRecord *model,
                   BoxModelLayout *layout,
                   const BoxRecord *box,
                   const s32 direction,
                   const s32 plane,
                   const Piece piece)
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_TABLE[direction];
    const s32 length_a = piece.a1 - piece.a0;
    const s32 length_b = piece.b1 - piece.b0;
    const s32 tile_a = model->tile_size > 0 ? model->tile_size : length_a;
    const s32 tile_b = model->tile_size > 0 ? model->tile_size : length_b;

    for (s32 start_a = 0; start_a < length_a; start_a += tile_a)
    {
        for (s32 start_b = 0; start_b < length_b; start_b += tile_b)
        {
            if (layout->face_count >= BOX_MODEL_FACE_CAPACITY)
            {
                tool_fail("%s has more than %d faces", model->name, BOX_MODEL_FACE_CAPACITY);
            }

            Face *face = &layout->face[layout->face_count++];

            face->direction = direction;
            face->origin[record->axis] = plane;
            face->origin[record->a] = piece.a0 + start_a;
            face->origin[record->b] = piece.b0 + start_b;
            face->length_a = length_a - start_a < tile_a ? length_a - start_a : tile_a;
            face->length_b = length_b - start_b < tile_b ? length_b - start_b : tile_b;
            face->swatch = box_model_find_swatch(
                layout,
                box->material,
                direction,
                face->length_a,
                face->length_b
            );
        }
    }
}

// ----------------------------------------------------------------------------
// Function: box_model_build_faces
// Purpose:  Finds the visible parts of the faces of every box of a model: a part is
//           hidden where another box of the model, or of its wearer, lies against
//           the face from outside.
// Params:   model  - the model
//           layout - receives the faces and their swatches
// Returns:  nothing
// Reads:    model.boxes, model.wearer, FACE_DIRECTION_TABLE
// Writes:   layout
// ----------------------------------------------------------------------------
static void
box_model_build_faces(const BoxModelRecord *model,
                      BoxModelLayout *layout)
{
    static Piece piece[BOX_MODEL_PIECE_CAPACITY];

    layout->face_count = 0;
    layout->swatch_count = 0;
    layout->materials = model->materials;

    for (s32 row = 0; row < model->box_count; ++row)
    {
        const BoxRecord *box = &model->boxes[row];

        for (s32 direction = 0; direction < FACE_DIRECTION_COUNT; ++direction)
        {
            const FaceDirectionRecord *record = &FACE_DIRECTION_TABLE[direction];
            const s32 plane =
                record->is_positive
                ? box->high[record->axis]
                : box->low[record->axis];
            const s32 outside = record->is_positive ? plane : plane - 1;
            s32 count = 1;

            piece[0] = (Piece)
            {
                box->low[record->a],
                box->high[record->a],
                box->low[record->b],
                box->high[record->b]
            };

            for (s32 other = 0; other < model->box_count; ++other)
            {
                if (other != row)
                {
                    box_model_hide(&model->boxes[other], direction, outside, piece, &count);
                }
            }

            for (s32 other = 0; other < model->wearer_count; ++other)
            {
                box_model_hide(&model->wearer[other], direction, outside, piece, &count);
            }

            for (s32 index = 0; index < count; ++index)
            {
                box_model_add_face(model, layout, box, direction, plane, piece[index]);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: box_model_compare_swatches
// Purpose:  Orders swatches for placing: the tallest first, then the widest, then
//           by material name and direction name.
// Params:   left  - row of one swatch in box_model_layout
//           right - row of the other
// Returns:  Negative, zero or positive, as for qsort.
// Reads:    box_model_layout, FACE_DIRECTION_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
box_model_compare_swatches(const void *left,
                           const void *right)
{
    const Swatch *a = &box_model_layout.swatch[*(const s32 *)left];
    const Swatch *b = &box_model_layout.swatch[*(const s32 *)right];

    if (a->height != b->height)
    {
        return b->height - a->height;
    }

    if (a->width != b->width)
    {
        return b->width - a->width;
    }

    const int by_material = strcmp(
        box_model_layout.materials[a->material].name,
        box_model_layout.materials[b->material].name
    );

    if (by_material != 0)
    {
        return by_material;
    }

    return strcmp(FACE_DIRECTION_TABLE[a->direction].name, FACE_DIRECTION_TABLE[b->direction].name);
}

// ----------------------------------------------------------------------------
// Function: box_model_place_swatches
// Purpose:  Places every swatch of the layout in the texture, the tallest first, by
//           the model's layout.
// Params:   model  - the model
//           layout - layout whose swatches are placed; must be box_model_layout
// Returns:  nothing; the tool stops if they do not fit.
// Reads:    model.texture_size, model.layout, layout.swatch
// Writes:   layout.swatch x and y
// ----------------------------------------------------------------------------
static void
box_model_place_swatches(const BoxModelRecord *model,
                         BoxModelLayout *layout)
{
    const s32 size = model->texture_size;
    s32 order[BOX_MODEL_SWATCH_CAPACITY];
    // The height of the texture filled so far, column by column.
    static s32 skyline[IMAGE_SIZE_CAPACITY];
    s32 shelf_x = 0;
    s32 shelf_y = 0;
    s32 shelf_height = 0;

    for (s32 row = 0; row < layout->swatch_count; ++row)
    {
        order[row] = row;
    }

    qsort(order, (size_t)layout->swatch_count, sizeof(order[0]), box_model_compare_swatches);
    memset(skyline, 0, sizeof(skyline));

    for (s32 index = 0; index < layout->swatch_count; ++index)
    {
        Swatch *swatch = &layout->swatch[order[index]];

        if (model->layout == SWATCH_LAYOUT_SHELVES)
        {
            if (shelf_x + swatch->width > size)
            {
                shelf_x = 0;
                shelf_y += shelf_height;
                shelf_height = 0;
            }

            if (shelf_y + swatch->height > size)
            {
                tool_fail(
                    "the swatches of %s do not fit in a texture of %d",
                    model->name,
                    (int)size
                );
            }

            swatch->x = shelf_x;
            swatch->y = shelf_y;
            shelf_x += swatch->width;
            shelf_height = swatch->height > shelf_height ? swatch->height : shelf_height;

            continue;
        }

        s32 best_x = -1;
        s32 best_y = 0;

        for (s32 x = 0; x + swatch->width <= size; ++x)
        {
            s32 y = 0;

            for (s32 column = x; column < x + swatch->width; ++column)
            {
                y = skyline[column] > y ? skyline[column] : y;
            }

            if (y + swatch->height <= size && (best_x < 0 || y < best_y))
            {
                best_x = x;
                best_y = y;
            }
        }

        if (best_x < 0)
        {
            tool_fail("the swatches of %s do not fit in a texture of %d", model->name, (int)size);
        }

        swatch->x = best_x;
        swatch->y = best_y;

        for (s32 column = best_x; column < best_x + swatch->width; ++column)
        {
            skyline[column] = best_y + swatch->height;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: box_model_get_corner
// Purpose:  Finds one corner of a face, in a, a + b, b order from its origin, and
//           where it falls in the texture: the face's longer side runs along U, in
//           its swatch.
// Params:   layout   - layout of the model
//           face     - the face
//           corner   - which corner, 0 to 3
//           size     - edge length of the texture, in texels
//           position - receives the corner, in cells
//           uv       - receives its texture coordinates, V up from the bottom
// Returns:  nothing
// Reads:    layout.swatch, FACE_DIRECTION_TABLE
// Writes:   position, uv
// ----------------------------------------------------------------------------
static void
box_model_get_corner(const BoxModelLayout *layout,
                     const Face *face,
                     const s32 corner,
                     const s32 size,
                     f64 position[3],
                     f64 uv[2])
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_TABLE[face->direction];
    const Swatch *swatch = &layout->swatch[face->swatch];
    const s32 step_a = corner == 1 || corner == 2 ? face->length_a : 0;
    const s32 step_b = corner == 2 || corner == 3 ? face->length_b : 0;
    const int a_is_u = face->length_a >= face->length_b;
    const s32 height = a_is_u ? face->length_b : face->length_a;
    s32 point[3] = { face->origin[0], face->origin[1], face->origin[2] };

    point[record->a] += step_a;
    point[record->b] += step_b;

    for (s32 axis = 0; axis < 3; ++axis)
    {
        position[axis] = (f64)point[axis] / (f64)CELL_SIZE_IN_PIXELS;
    }

    // Texture rows run down from the top of the image; V runs up from its bottom.
    uv[0] = (f64)(swatch->x + (a_is_u ? step_a : step_b)) / (f64)size;
    uv[1] = (f64)(size - (swatch->y + height) + (a_is_u ? step_b : step_a)) / (f64)size;
}

// ----------------------------------------------------------------------------
// Function: box_model_write_obj
// Purpose:  Writes the model file: four corners and two triangles a face, in
//           cells, each corner with its texture coordinates and normal. Texture
//           coordinates are written to ten places: a multiple of 1 / 1024 is exact
//           in them, so every face keeps one texel to a pixel.
// Params:   model  - the model
//           layout - its faces and swatches
//           path   - path of the file
// Returns:  nothing
// Reads:    model.name, model.texture_size, layout, FACE_DIRECTION_TABLE
// Writes:   the file
// ----------------------------------------------------------------------------
static void
box_model_write_obj(const BoxModelRecord *model,
                    const BoxModelLayout *layout,
                    const char *path)
{
    FILE *file = tool_open_output(path);
    f64 position[3];
    f64 uv[2];

    fprintf(
        file,
        "# Last Ditch model: %s, generated by build/lastditch_assets from tools/model_data.c\n",
        model->name
    );
    fprintf(file, "o %s\n", model->name);

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        for (s32 corner = 0; corner < 4; ++corner)
        {
            box_model_get_corner(
                layout,
                &layout->face[row],
                corner,
                model->texture_size,
                position,
                uv
            );
            fprintf(file, "v %.6f %.6f %.6f\n", position[0], position[1], position[2]);
        }
    }

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        for (s32 corner = 0; corner < 4; ++corner)
        {
            box_model_get_corner(
                layout,
                &layout->face[row],
                corner,
                model->texture_size,
                position,
                uv
            );
            fprintf(file, "vt %.10f %.10f\n", uv[0], uv[1]);
        }
    }

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const FaceDirectionRecord *record = &FACE_DIRECTION_TABLE[layout->face[row].direction];
        f64 normal[3] = { 0.0, 0.0, 0.0 };

        normal[record->axis] = record->is_positive ? 1.0 : -1.0;

        for (s32 corner = 0; corner < 4; ++corner)
        {
            fprintf(file, "vn %.6f %.6f %.6f\n", normal[0], normal[1], normal[2]);
        }
    }

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const s32 first = row * 4 + 1;

        fprintf(
            file,
            "f %d/%d/%d %d/%d/%d %d/%d/%d\n",
            first, first, first,
            first + 1, first + 1, first + 1,
            first + 2, first + 2, first + 2
        );
        fprintf(
            file,
            "f %d/%d/%d %d/%d/%d %d/%d/%d\n",
            first, first, first,
            first + 2, first + 2, first + 2,
            first + 3, first + 3, first + 3
        );
    }

    fclose(file);
}

// ----------------------------------------------------------------------------
// Function: box_model_get_light
// Purpose:  Gives how much lighter or darker a material's pattern makes one texel
//           of a swatch.
// Params:   model    - the model, for its seed
//           material - the material
//           u        - column of the texel in its swatch
//           v        - row of the texel in its swatch, from the top
//           width    - width of the swatch
//           height   - height of the swatch
// Returns:  The factor its color is multiplied by.
// Reads:    material, PLATE_SHADE
// Writes:   nothing
// ----------------------------------------------------------------------------
static f64
box_model_get_light(const BoxModelRecord *model,
                    const MaterialRecord *material,
                    const s32 u,
                    const s32 v,
                    const s32 width,
                    const s32 height)
{
    switch ((MaterialPattern)material->pattern)
    {
        case MATERIAL_PATTERN_PLATES:
        {
            const s32 plate_width = material->plate_width;
            const s32 plate_height = material->plate_height;
            const s32 row = v / plate_height;
            const s32 across = u + (row % 3) * (plate_width / 3);
            const s32 plate = across / plate_width;
            const int on_seam = v % plate_height == 0 || across % plate_width == 0;
            const int on_bolt = (across % plate_width == 5 || across % plate_width == 6) &&
                (v % plate_height == 8 || v % plate_height == plate_height - 8);
            f64 light = on_seam ? 0.80 : on_bolt ? 1.10 : 1.0;

            light *= PLATE_SHADE[(u32)(plate * 7 + row * 3 + (s32)model->seed) % PLATE_SHADE_COUNT];

            return light;
        }

        case MATERIAL_PATTERN_GLASS:
            return (u + v) % 24 < 3
                ? 1.45
                : 0.85 + 0.35 * ((f64)v / (f64)(height - 1 > 1 ? height - 1 : 1));

        case MATERIAL_PATTERN_RIBS:
            return v % 6 < 2 ? 0.75 : 1.0;

        case MATERIAL_PATTERN_GLOW:
        {
            const f64 du =
                SDL_fabs((f64)u - (f64)(width - 1) / 2.0) / SDL_max(1.0, (f64)width / 2.0);
            const f64 dv =
                SDL_fabs((f64)v - (f64)(height - 1) / 2.0) / SDL_max(1.0, (f64)height / 2.0);

            return 1.15 - 0.35 * SDL_max(du, dv);
        }

        case MATERIAL_PATTERN_STRIPE:
            return u % 32 < 2 ? 0.9 : 1.0;

        case MATERIAL_PATTERN_SPECKLE:
            return (u + v) % 16 == 0 ? 0.85 : 1.0;

        case MATERIAL_PATTERN_FLAT:
        default:
            return 1.0;
    }
}

// ----------------------------------------------------------------------------
// Function: box_model_write_texture
// Purpose:  Paints every swatch of the model with its material, shaded for the way
//           its faces look, and writes the texture. Texels no swatch covers are
//           black.
// Params:   model  - the model
//           layout - its swatches, placed
//           nation - nation whose color a material that takes one is painted in
//           path   - path of the file
// Returns:  nothing
// Reads:    model, layout.swatch, NATION_COLOR_TABLE, FACE_DIRECTION_TABLE
// Writes:   box_model_image, the file
// ----------------------------------------------------------------------------
static void
box_model_write_texture(const BoxModelRecord *model,
                        const BoxModelLayout *layout,
                        const s32 nation,
                        const char *path)
{
    Image *image = &box_model_image;

    image_clear(image, model->texture_size, model->texture_size);

    for (s32 row = 0; row < layout->swatch_count; ++row)
    {
        const Swatch *swatch = &layout->swatch[row];
        const MaterialRecord *material = &model->materials[swatch->material];
        const ToolColor base =
            material->takes_nation_color
            ? NATION_COLOR_TABLE[nation]
            : material->color;
        const int is_glow = material->pattern == MATERIAL_PATTERN_GLOW;
        // A light is not shaded, and has no wobble.
        const f64 shade = is_glow ? 1.0 : FACE_DIRECTION_TABLE[swatch->direction].shade;

        for (s32 v = 0; v < swatch->height; ++v)
        {
            for (s32 u = 0; u < swatch->width; ++u)
            {
                const s32 x = swatch->x + u;
                const s32 y = swatch->y + v;
                const s32 wobble = is_glow ? 0 :
                    model->wobble_space == WOBBLE_SPACE_SWATCH
                    ? tool_noise(u, v, model->seed)
                    : tool_noise(x, y, model->seed);
                const f64 light = box_model_get_light(
                    model,
                    material,
                    u,
                    v,
                    swatch->width,
                    swatch->height
                );
                ToolColor color;

                color.red = tool_channel((f64)base.red * shade * light, wobble);
                color.green = tool_channel((f64)base.green * shade * light, wobble);
                color.blue = tool_channel((f64)base.blue * shade * light, wobble);

                image_set_pixel(image, x, y, color);
            }
        }
    }

    image_save_png(image, path);
}

// ----------------------------------------------------------------------------
// Function: box_model_write_design
// Purpose:  Writes the model as a voxel design, one voxel to each pixel its boxes
//           fill, a later box over an earlier: the colors of its materials in
//           order, then each run of voxels of one color along X on a line, by Z,
//           then Y, then X. The format is read by voxel_design_load in
//           src/app/design.c.
// Params:   model  - the model
//           nation - nation whose color a material that takes one is written in
//           name   - name the design is written under
//           path   - path of the file
// Returns:  nothing; the tool stops on a model too large for the voxel space.
// Reads:    model.boxes, model.materials, NATION_COLOR_TABLE
// Writes:   box_model_voxel, the file
// ----------------------------------------------------------------------------
static void
box_model_write_design(const BoxModelRecord *model,
                       const s32 nation,
                       const char *name,
                       const char *path)
{
    const s32 half = BOX_MODEL_VOXEL_SPAN / 2;
    s32 low[3] = { half, half, half };
    s32 high[3] = { -half, -half, -half };

    memset(box_model_voxel, 0, sizeof(box_model_voxel));

    for (s32 row = 0; row < model->box_count; ++row)
    {
        const BoxRecord *box = &model->boxes[row];

        for (s32 axis = 0; axis < 3; ++axis)
        {
            if (box->low[axis] < -half || box->high[axis] > half)
            {
                tool_fail("%s does not fit in the voxel space", model->name);
            }

            low[axis] = box->low[axis] < low[axis] ? box->low[axis] : low[axis];
            high[axis] = box->high[axis] > high[axis] ? box->high[axis] : high[axis];
        }

        for (s32 z = box->low[2]; z < box->high[2]; ++z)
        {
            for (s32 y = box->low[1]; y < box->high[1]; ++y)
            {
                for (s32 x = box->low[0]; x < box->high[0]; ++x)
                {
                    box_model_voxel[z + half][y + half][x + half] = (u8)(box->material + 1);
                }
            }
        }
    }

    FILE *file = tool_open_output(path);

    fprintf(
        file,
        "# Last Ditch voxel design: %s, generated by "
        "build/lastditch_assets from tools/model_data.c\n",
        name
    );
    fprintf(file, "ldv 1\n");

    for (s32 row = 0; row < model->material_count; ++row)
    {
        const MaterialRecord *material = &model->materials[row];
        const ToolColor color =
            material->takes_nation_color
            ? NATION_COLOR_TABLE[nation]
            : material->color;

        fprintf(file, "color %d %d %d\n", color.red, color.green, color.blue);
    }

    for (s32 z = low[2]; z < high[2]; ++z)
    {
        for (s32 y = low[1]; y < high[1]; ++y)
        {
            const u8 *line = box_model_voxel[z + half][y + half];

            for (s32 x = low[0]; x < high[0]; ++x)
            {
                const u8 color = line[x + half];

                // A voxel continues the run of the one before it along X.
                if (color == 0 || line[x - 1 + half] == color)
                {
                    continue;
                }

                s32 length = 1;

                while (x + length < half && line[x + length + half] == color)
                {
                    ++length;
                }

                fprintf(
                    file,
                    "run %d %d %d %d %d\n",
                    (int)x,
                    (int)y,
                    (int)z,
                    (int)length,
                    (int)color
                );
            }
        }
    }

    fclose(file);
}

// Documented in tools/box_model.h.
void
box_model_generate(const BoxModelRecord *model,
                   const char *asset_directory)
{
    BoxModelLayout *layout = &box_model_layout;
    char path[TOOL_PATH_CAPACITY];
    int has_nation_color = false;

    for (s32 row = 0; row < model->material_count; ++row)
    {
        has_nation_color = has_nation_color || model->materials[row].takes_nation_color;
    }

    box_model_build_faces(model, layout);
    box_model_place_swatches(model, layout);

    tool_make_path(path, "%s/model/%s.obj", asset_directory, model->name);
    box_model_write_obj(model, layout, path);

    if (!has_nation_color)
    {
        tool_make_path(
            path,
            "%s/textures/%s/%s.png",
            asset_directory,
            model->texture_directory,
            model->name
        );
        box_model_write_texture(model, layout, 0, path);
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        char name[TOOL_PATH_CAPACITY];

        tool_make_path(name, "%s_%s", model->name, NATION_NAME_TABLE[nation]);

        // One with a nation's color has a texture of its own for every nation.
        if (has_nation_color)
        {
            tool_make_path(
                path,
                "%s/textures/%s/%s.png",
                asset_directory,
                model->texture_directory,
                name
            );
            box_model_write_texture(model, layout, nation, path);
        }

        // Every nation starts from the same design, and each changes its own.
        if (model->writes_designs)
        {
            tool_make_path(path, "%s/designs/%s.ldv", asset_directory, name);
            box_model_write_design(model, nation, name, path);
        }
    }

    printf(
        "%s: %d faces, %d swatches\n",
        model->name,
        (int)layout->face_count,
        (int)layout->swatch_count
    );
}
