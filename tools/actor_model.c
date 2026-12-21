// ============================================================================
// File:    tools/actor_model.c
// Layer:   tool
// Purpose: Implementation of the actor body generator declared in
//          tools/actor_model.h.
// ============================================================================

#include "actor_model.h"

#include <stdio.h>

#include "app/constants.h"
#include "image.h"

// ----------------------------------------------------------------------------
// Enum:    ActorFaceDirection
// Purpose: Which way a face of a body looks.
// ----------------------------------------------------------------------------
typedef enum ActorFaceDirection
{
    // The front.
    ACTOR_FACE_POSITIVE_X,
    // The back.
    ACTOR_FACE_NEGATIVE_X,
    // The left side.
    ACTOR_FACE_POSITIVE_Y,
    // The right side.
    ACTOR_FACE_NEGATIVE_Y,
    // Up.
    ACTOR_FACE_POSITIVE_Z,
    // Down.
    ACTOR_FACE_NEGATIVE_Z,
    // Number of directions.
    ACTOR_FACE_DIRECTION_COUNT
} ActorFaceDirection;

// ----------------------------------------------------------------------------
// Record:  ActorFaceDirectionRecord
// Purpose: Row type of ACTOR_FACE_DIRECTION_TABLE.
// ----------------------------------------------------------------------------
typedef struct ActorFaceDirectionRecord
{
    // Axis the face looks along.
    s32 normal_axis;

    // 1 when it looks the positive way, -1 when the negative.
    s32 normal_sign;

    // Axis the texture's U runs along, so that the swatch reads unmirrored from
    // outside.
    s32 u_axis;

    // 1 when U runs the positive way along its axis, -1 when the negative.
    s32 u_sign;

    // Axis the texture's V runs along.
    s32 v_axis;

    // 1 when V runs the positive way along its axis, -1 when the negative.
    s32 v_sign;

    // How light the face is painted, against a side facing along X.
    f64 light;
} ActorFaceDirectionRecord;

// ----------------------------------------------------------------------------
// Reference: ACTOR_FACE_DIRECTION_TABLE
// Purpose:   The axes of each direction's faces, chosen so that U crossed with V
//            points out of the face, which winds its corners counter-clockwise
//            seen from outside, and the light it is painted with.
// Key:       ActorFaceDirection
// Order:     rows in ActorFaceDirection order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const ActorFaceDirectionRecord ACTOR_FACE_DIRECTION_TABLE[ACTOR_FACE_DIRECTION_COUNT] =
{
    // normal, U, V, light
    { 0, 1, 1, 1, 2, 1, 1.00 },
    { 0, -1, 1, -1, 2, 1, 1.00 },
    { 1, 1, 0, -1, 2, 1, 0.86 },
    { 1, -1, 0, 1, 2, 1, 0.86 },
    { 2, 1, 0, 1, 1, 1, 1.34 },
    { 2, -1, 0, 1, 1, -1, 0.62 }
};

// ----------------------------------------------------------------------------
// Constants: actor painting
// Purpose:   How a body's texture is painted.
// ----------------------------------------------------------------------------
// Light at the feet, against the top of the head at 1.0 more.
#define ACTOR_MODEL_FOOT_LIGHT 0.94
// How much lighter the top of the head is than the feet.
#define ACTOR_MODEL_RISE_LIGHT 0.10
// Width of an eye, in pixels.
#define ACTOR_MODEL_EYE_WIDTH 8
// Height of an eye, in pixels.
#define ACTOR_MODEL_EYE_HEIGHT 6
// Distance of the left eye's near edge left of the middle of the face, in pixels.
#define ACTOR_MODEL_EYE_LEFT 13
// Distance of the right eye's near edge right of the middle of the face, in pixels.
#define ACTOR_MODEL_EYE_RIGHT 5

// ----------------------------------------------------------------------------
// Reference: ACTOR_MODEL_EYE
// Purpose:   An eye, from its bottom row up: W the white, d the pupil, and . the
//            face showing through.
// Key:       row, from the bottom
// Order:     bottom row first
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const char *const ACTOR_MODEL_EYE[ACTOR_MODEL_EYE_HEIGHT] =
{
    "..WWWW..",
    ".WWWWWW.",
    "WWWddWWW",
    "WWWddWWW",
    ".WWWWWW.",
    "..WWWW.."
};

// The white of an eye.
static const ToolColor ACTOR_MODEL_EYE_WHITE = { 236, 238, 240 };
// The pupil of an eye.
static const ToolColor ACTOR_MODEL_EYE_PUPIL = { 26, 28, 34 };

// ----------------------------------------------------------------------------
// Record:  ActorFace
// Purpose: One face of a body that shows, and where its swatch lies.
// ----------------------------------------------------------------------------
typedef struct ActorFace
{
    // ActorFaceDirection the face looks.
    s32 direction;

    // Its corner where U and V are least, in pixels.
    s32 origin[3];

    // Its length along U, in pixels.
    s32 width;

    // Its length along V, in pixels.
    s32 height;

    // Column of its swatch's left edge in the texture.
    s32 swatch_x;

    // Row of its swatch's top edge in the texture, from the top.
    s32 swatch_y;

    // Non-zero for the front of the layer that holds the eyes.
    int has_eyes;
} ActorFace;

// ----------------------------------------------------------------------------
// Value:   ActorLayout
// Purpose: Every face of a body and the reach of the body in height.
// ----------------------------------------------------------------------------
typedef struct ActorLayout
{
    // The faces.
    ActorFace face[ACTOR_MODEL_FACE_CAPACITY];

    // Number of faces.
    s32 face_count;

    // Lowest point of the body, in pixels.
    s32 z_min;

    // Highest point of the body, in pixels.
    s32 z_max;
} ActorLayout;

// ----------------------------------------------------------------------------
// Function: actor_model_add_face
// Purpose:  Adds a face of a direction covering a rectangle of a plane: from a0 to
//           a1 along the first of the other two axes and b0 to b1 along the second,
//           taken in axis order. Its origin is the corner where U and V are least.
// Params:   layout    - layout to add to
//           body      - body, for the tool's errors
//           direction - ActorFaceDirection of the face
//           plane     - its coordinate along its normal, in pixels
//           a0, a1    - its reach along the lower of the other two axes
//           b0, b1    - its reach along the higher of the other two axes
//           has_eyes  - non-zero to paint the eyes on it
// Returns:  nothing; an empty rectangle adds nothing.
// Reads:    ACTOR_FACE_DIRECTION_TABLE
// Writes:   layout.face, layout.face_count
// ----------------------------------------------------------------------------
static void
actor_model_add_face(ActorLayout *layout,
                     const ActorBodyRecord *body,
                     const s32 direction,
                     const s32 plane,
                     const s32 a0,
                     const s32 a1,
                     const s32 b0,
                     const s32 b1,
                     const int has_eyes)
{
    const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_TABLE[direction];
    s32 low[3];
    s32 high[3];
    s32 other = 0;

    if (a1 <= a0 || b1 <= b0)
    {
        return;
    }

    if (layout->face_count >= ACTOR_MODEL_FACE_CAPACITY)
    {
        tool_fail("body %s has more than %d faces", body->name, ACTOR_MODEL_FACE_CAPACITY);
    }

    low[record->normal_axis] = plane;
    high[record->normal_axis] = plane;

    for (s32 axis = 0; axis < 3; ++axis)
    {
        if (axis != record->normal_axis)
        {
            low[axis] = other == 0 ? a0 : b0;
            high[axis] = other == 0 ? a1 : b1;
            ++other;
        }
    }

    ActorFace *face = &layout->face[layout->face_count++];

    face->direction = direction;
    face->width = high[record->u_axis] - low[record->u_axis];
    face->height = high[record->v_axis] - low[record->v_axis];
    face->has_eyes = has_eyes;

    for (s32 axis = 0; axis < 3; ++axis)
    {
        face->origin[axis] = low[axis];
    }

    face->origin[record->u_axis] = record->u_sign > 0 ? low[record->u_axis] : high[record->u_axis];
    face->origin[record->v_axis] = record->v_sign > 0 ? low[record->v_axis] : high[record->v_axis];
}

// ----------------------------------------------------------------------------
// Function: actor_model_add_ledge
// Purpose:  Adds the ledge between two layers that meet at a height: the frame of
//           the larger one that the smaller does not cover, looking up when the
//           larger is below and down when it is above, as strips.
// Params:   layout - layout to add to
//           body   - body, for the tool's errors
//           below  - the lower layer
//           above  - the upper layer
// Returns:  nothing; the tool stops on layers that cross, larger along one axis
//           and smaller along the other.
// Reads:    below, above
// Writes:   layout.face, layout.face_count
// ----------------------------------------------------------------------------
static void
actor_model_add_ledge(ActorLayout *layout,
                      const ActorBodyRecord *body,
                      const ActorLayerRecord *below,
                      const ActorLayerRecord *above)
{
    const int below_larger = below->half_x >= above->half_x && below->half_y >= above->half_y;
    const int above_larger = above->half_x >= below->half_x && above->half_y >= below->half_y;

    if (below->z1 != above->z0)
    {
        tool_fail("body %s has a gap between layers at %d", body->name, (int)below->z1);
    }

    if (!below_larger && !above_larger)
    {
        tool_fail("body %s has layers that cross at %d", body->name, (int)below->z1);
    }

    const ActorLayerRecord *outer = below_larger ? below : above;
    const ActorLayerRecord *inner = below_larger ? above : below;
    const s32 direction = below_larger ? ACTOR_FACE_POSITIVE_Z : ACTOR_FACE_NEGATIVE_Z;
    const s32 z = below->z1;

    // The strips across the front and back, the whole depth of the frame, then those
    // along the sides between them.
    actor_model_add_face(
        layout,
        body,
        direction,
        z,
        -outer->half_x,
        outer->half_x,
        -outer->half_y,
        -inner->half_y,
        false
    );
    actor_model_add_face(
        layout,
        body,
        direction,
        z,
        -outer->half_x,
        outer->half_x,
        inner->half_y,
        outer->half_y,
        false
    );
    actor_model_add_face(
        layout,
        body,
        direction,
        z,
        -outer->half_x,
        -inner->half_x,
        -inner->half_y,
        inner->half_y,
        false
    );
    actor_model_add_face(
        layout,
        body,
        direction,
        z,
        inner->half_x,
        outer->half_x,
        -inner->half_y,
        inner->half_y,
        false
    );
}

// ----------------------------------------------------------------------------
// Function: actor_model_lay_out
// Purpose:  Finds every face of a body that shows: the four sides of each layer,
//           the ledges between layers, and the bottom and top of the stack; then
//           lays their swatches out in the texture in shelves, tallest first.
// Params:   body   - the body
//           layout - receives the faces
// Returns:  nothing; the tool stops on a body whose swatches do not fit.
// Reads:    body
// Writes:   layout
// ----------------------------------------------------------------------------
static void
actor_model_lay_out(const ActorBodyRecord *body,
                    ActorLayout *layout)
{
    layout->face_count = 0;
    layout->z_min = body->layers[0].z0;
    layout->z_max = body->layers[body->layer_count - 1].z1;

    for (s32 row = 0; row < body->layer_count; ++row)
    {
        const ActorLayerRecord *layer = &body->layers[row];
        const int has_eyes = (
            body->eye_z >= layer->z0 &&
            body->eye_z + ACTOR_MODEL_EYE_HEIGHT <= layer->z1
        );

        actor_model_add_face(
            layout,
            body,
            ACTOR_FACE_POSITIVE_X,
            layer->half_x,
            -layer->half_y,
            layer->half_y,
            layer->z0,
            layer->z1,
            has_eyes
        );
        actor_model_add_face(
            layout,
            body,
            ACTOR_FACE_NEGATIVE_X,
            -layer->half_x,
            -layer->half_y,
            layer->half_y,
            layer->z0,
            layer->z1,
            false
        );
        actor_model_add_face(
            layout,
            body,
            ACTOR_FACE_POSITIVE_Y,
            layer->half_y,
            -layer->half_x,
            layer->half_x,
            layer->z0,
            layer->z1,
            false
        );
        actor_model_add_face(
            layout,
            body,
            ACTOR_FACE_NEGATIVE_Y,
            -layer->half_y,
            -layer->half_x,
            layer->half_x,
            layer->z0,
            layer->z1,
            false
        );

        if (row > 0)
        {
            actor_model_add_ledge(layout, body, &body->layers[row - 1], layer);
        }
    }

    const ActorLayerRecord *bottom = &body->layers[0];
    const ActorLayerRecord *top = &body->layers[body->layer_count - 1];

    actor_model_add_face(
        layout,
        body,
        ACTOR_FACE_NEGATIVE_Z,
        bottom->z0,
        -bottom->half_x,
        bottom->half_x,
        -bottom->half_y,
        bottom->half_y,
        false
    );
    actor_model_add_face(
        layout,
        body,
        ACTOR_FACE_POSITIVE_Z,
        top->z1,
        -top->half_x,
        top->half_x,
        -top->half_y,
        top->half_y,
        false
    );

    // Shelves, tallest swatch first, ties in the order the faces were found.
    s32 order[ACTOR_MODEL_FACE_CAPACITY];

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        order[row] = row;
    }

    for (s32 row = 1; row < layout->face_count; ++row)
    {
        const s32 face = order[row];
        s32 slot = row;

        while (slot > 0 && layout->face[order[slot - 1]].height < layout->face[face].height)
        {
            order[slot] = order[slot - 1];
            --slot;
        }

        order[slot] = face;
    }

    s32 x = 0;
    s32 y = 0;
    s32 shelf_height = 0;

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        ActorFace *face = &layout->face[order[row]];

        if (x + face->width > ACTOR_TEXTURE_SIZE)
        {
            x = 0;
            y += shelf_height;
            shelf_height = 0;
        }

        if (face->width > ACTOR_TEXTURE_SIZE || y + face->height > ACTOR_TEXTURE_SIZE)
        {
            tool_fail(
            "the swatches of body %s do not fit in a texture of %d",
            body->name,
            ACTOR_TEXTURE_SIZE
        );
        }

        face->swatch_x = x;
        face->swatch_y = y;
        x += face->width;
        shelf_height = face->height > shelf_height ? face->height : shelf_height;
    }
}

// ----------------------------------------------------------------------------
// Function: actor_model_write_obj
// Purpose:  Writes a body's model: four corners and two triangles a face, in cells,
//           each corner with its texture coordinates and normal, as the models of
//           tools/box_model.h are written.
// Params:   body   - the body
//           layout - its faces
//           path   - path of the file
// Returns:  nothing
// Reads:    layout, ACTOR_FACE_DIRECTION_TABLE
// Writes:   the file
// ----------------------------------------------------------------------------
static void
actor_model_write_obj(const ActorBodyRecord *body,
                      const ActorLayout *layout,
                      const char *path)
{
    static const s32 corner_u[4] = { 0, 1, 1, 0 };
    static const s32 corner_v[4] = { 0, 0, 1, 1 };

    FILE *file = tool_open_output(path);
    const f64 size = (f64)ACTOR_TEXTURE_SIZE;

    fprintf(
        file,
        "# Last Ditch actor model: %s, generated by "
        "build/lastditch_assets from tools/model_data.c\n",
        body->name
    );
    fprintf(file, "o actor_%s\n", body->name);

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const ActorFace *face = &layout->face[row];
        const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_TABLE[face->direction];

        for (s32 corner = 0; corner < 4; ++corner)
        {
            s32 point[3] = { face->origin[0], face->origin[1], face->origin[2] };

            point[record->u_axis] += record->u_sign * corner_u[corner] * face->width;
            point[record->v_axis] += record->v_sign * corner_v[corner] * face->height;

            fprintf(
                file, "v %.6f %.6f %.6f\n",
                (f64)point[0] / (f64)CELL_SIZE_IN_PIXELS,
                (f64)point[1] / (f64)CELL_SIZE_IN_PIXELS,
                (f64)point[2] / (f64)CELL_SIZE_IN_PIXELS
            );
        }
    }

    // Texture rows run down from the top of the image; V runs up from its bottom.
    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const ActorFace *face = &layout->face[row];

        for (s32 corner = 0; corner < 4; ++corner)
        {
            fprintf(
                file, "vt %.10f %.10f\n",
                (f64)(face->swatch_x + corner_u[corner] * face->width) / size,
                (f64)(
                    ACTOR_TEXTURE_SIZE -
                    face->swatch_y -
                    face->height +
                    corner_v[corner] * face->height
                ) / size
            );
        }
    }

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const ActorFaceDirectionRecord *record =
            &ACTOR_FACE_DIRECTION_TABLE[layout->face[row].direction];
        f64 normal[3] = { 0.0, 0.0, 0.0 };

        normal[record->normal_axis] = (f64)record->normal_sign;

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
// Function: actor_model_eye_texel
// Purpose:  Finds what of an eye, if anything, covers a texel of the front of the
//           head.
// Params:   body   - the body, for the height of its eyes
//           face   - the face, which must hold the eyes
//           column - texel's distance along the face from its origin
//           height - texel's height, in pixels from the actor's center
// Returns:  'W' for the white, 'd' for the pupil, or '.' for none.
// Reads:    ACTOR_MODEL_EYE
// Writes:   nothing
// ----------------------------------------------------------------------------
static char
actor_model_eye_texel(const ActorBodyRecord *body,
                      const ActorFace *face,
                      const s32 column,
                      const s32 height)
{
    const s32 middle = face->width / 2;
    const s32 row = height - body->eye_z;
    const s32 starts[2] = { middle - ACTOR_MODEL_EYE_LEFT, middle + ACTOR_MODEL_EYE_RIGHT };

    if (row < 0 || row >= ACTOR_MODEL_EYE_HEIGHT)
    {
        return '.';
    }

    for (s32 eye = 0; eye < 2; ++eye)
    {
        const s32 offset = column - starts[eye];

        if (offset >= 0 && offset < ACTOR_MODEL_EYE_WIDTH)
        {
            return ACTOR_MODEL_EYE[row][offset];
        }
    }

    return '.';
}

// ----------------------------------------------------------------------------
// Function: actor_model_paint
// Purpose:  Paints a body's texture in a look: every swatch the look's color in
//           the light of its face's direction, a little lighter the higher the
//           texel, with the textures' wobble, and the eyes on the front of the head.
//           What no face uses stays black.
// Params:   body   - the body
//           layout - its faces
//           look   - the look
//           seed   - seed of the wobble
//           image  - receives the texture
// Returns:  nothing
// Reads:    layout, look, ACTOR_FACE_DIRECTION_TABLE
// Writes:   image
// ----------------------------------------------------------------------------
static void
actor_model_paint(const ActorBodyRecord *body,
                  const ActorLayout *layout,
                  const ActorLookRecord *look,
                  const u32 seed,
                  Image *image)
{
    image_clear(image, ACTOR_TEXTURE_SIZE, ACTOR_TEXTURE_SIZE);

    for (s32 row = 0; row < layout->face_count; ++row)
    {
        const ActorFace *face = &layout->face[row];
        const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_TABLE[face->direction];

        for (s32 texel_y = 0; texel_y < face->height; ++texel_y)
        {
            for (s32 texel_x = 0; texel_x < face->width; ++texel_x)
            {
                // The texel's place along V from the face's origin, counted up from
                // the bottom of the swatch, and its height in the body.
                const s32 along_v = face->height - 1 - texel_y;
                const s32 height =
                    record->v_axis == 2
                    ? face->origin[2] + along_v
                    : face->origin[2];
                const f64 rise =
                    (f64)(height - layout->z_min) / (f64)(layout->z_max - layout->z_min);
                const f64 light =
                    record->light * (ACTOR_MODEL_FOOT_LIGHT + ACTOR_MODEL_RISE_LIGHT * rise);
                const s32 x = face->swatch_x + texel_x;
                const s32 y = face->swatch_y + texel_y;
                const char eye =
                    face->has_eyes
                    ? actor_model_eye_texel(body, face, texel_x, height)
                    : '.';

                if (eye == 'W')
                {
                    image_set_pixel(image, x, y, ACTOR_MODEL_EYE_WHITE);
                    continue;
                }

                if (eye == 'd')
                {
                    image_set_pixel(image, x, y, ACTOR_MODEL_EYE_PUPIL);
                    continue;
                }

                const s32 wobble = tool_noise(x, y, seed);
                ToolColor color;

                color.red = tool_channel((f64)look->color.red * light, wobble);
                color.green = tool_channel((f64)look->color.green * light, wobble);
                color.blue = tool_channel((f64)look->color.blue * light, wobble);

                image_set_pixel(image, x, y, color);
            }
        }
    }
}

// Documented in tools/actor_model.h.
void
actor_model_generate(const ActorBodyRecord *body,
                     const ActorLookRecord *looks,
                     const s32 look_count,
                     const char *asset_directory)
{
    static ActorLayout layout;
    static Image image;
    char path[TOOL_PATH_CAPACITY];

    actor_model_lay_out(body, &layout);

    tool_make_path(path, "%s/model/actor_%s.obj", asset_directory, body->name);
    actor_model_write_obj(body, &layout, path);

    for (s32 row = 0; row < look_count; ++row)
    {
        actor_model_paint(body, &layout, &looks[row], (u32)(row + 1) * 7919u, &image);

        tool_make_path(
            path,
            "%s/textures/actor/%s_%s.png",
            asset_directory,
            looks[row].name,
            body->name
        );
        image_save_png(&image, path);
    }
}
