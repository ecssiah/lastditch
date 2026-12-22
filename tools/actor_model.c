#include "actor_model.h"

#include <stdio.h>

#include "app/constants.h"
#include "image.h"

typedef enum ActorFaceDirection
{
    ACTOR_FACE_POSITIVE_X,
    ACTOR_FACE_NEGATIVE_X,
    ACTOR_FACE_POSITIVE_Y,
    ACTOR_FACE_NEGATIVE_Y,
    ACTOR_FACE_POSITIVE_Z,
    ACTOR_FACE_NEGATIVE_Z,
    ACTOR_FACE_DIRECTION_COUNT
} ActorFaceDirection;

typedef struct ActorFaceDirectionRecord
{
    s32 normal_axis;
    s32 normal_sign;
    s32 u_axis;
    s32 u_sign;
    s32 v_axis;
    s32 v_sign;
    f64 light;
} ActorFaceDirectionRecord;

static const ActorFaceDirectionRecord ACTOR_FACE_DIRECTION_RECORD[ACTOR_FACE_DIRECTION_COUNT] =
{
    { 0, 1, 1, 1, 2, 1, 1.00 },
    { 0, -1, 1, -1, 2, 1, 1.00 },
    { 1, 1, 0, -1, 2, 1, 0.86 },
    { 1, -1, 0, 1, 2, 1, 0.86 },
    { 2, 1, 0, 1, 1, 1, 1.34 },
    { 2, -1, 0, 1, 1, -1, 0.62 }
};

#define ACTOR_MODEL_FOOT_LIGHT 0.94
#define ACTOR_MODEL_RISE_LIGHT 0.10
#define ACTOR_MODEL_EYE_WIDTH 8
#define ACTOR_MODEL_EYE_HEIGHT 6
#define ACTOR_MODEL_EYE_LEFT 13
#define ACTOR_MODEL_EYE_RIGHT 5

static const char *const ACTOR_MODEL_EYE[ACTOR_MODEL_EYE_HEIGHT] =
{
    "..WWWW..",
    ".WWWWWW.",
    "WWWddWWW",
    "WWWddWWW",
    ".WWWWWW.",
    "..WWWW.."
};

static const ToolColor ACTOR_MODEL_EYE_WHITE = { 236, 238, 240 };
static const ToolColor ACTOR_MODEL_EYE_PUPIL = { 26, 28, 34 };

typedef struct ActorFace
{
    s32 direction;
    s32 origin[3];
    s32 width;
    s32 height;
    s32 swatch_x;
    s32 swatch_y;
    int has_eyes;
} ActorFace;

typedef struct ActorLayout
{
    ActorFace face[ACTOR_MODEL_FACE_CAPACITY];
    s32 face_count;
    s32 z_min;
    s32 z_max;
} ActorLayout;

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
    const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_RECORD[direction];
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

static void
actor_model_lay_out(const ActorBodyRecord *body,
                    ActorLayout *layout)
{
    layout->face_count = 0;
    layout->z_min = body->layers[0].z0;
    layout->z_max = body->layers[body->layer_count - 1].z1;

    for (s32 i = 0; i < body->layer_count; ++i)
    {
        const ActorLayerRecord *layer = &body->layers[i];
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

        if (i > 0)
        {
            actor_model_add_ledge(layout, body, &body->layers[i - 1], layer);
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

    s32 order[ACTOR_MODEL_FACE_CAPACITY];

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        order[i] = i;
    }

    for (s32 i = 1; i < layout->face_count; ++i)
    {
        const s32 face = order[i];
        s32 slot = i;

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

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        ActorFace *face = &layout->face[order[i]];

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

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const ActorFace *face = &layout->face[i];
        const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_RECORD[face->direction];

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

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const ActorFace *face = &layout->face[i];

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

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const ActorFaceDirectionRecord *record =
            &ACTOR_FACE_DIRECTION_RECORD[layout->face[i].direction];
        f64 normal[3] = { 0.0, 0.0, 0.0 };

        normal[record->normal_axis] = (f64)record->normal_sign;

        for (s32 corner = 0; corner < 4; ++corner)
        {
            fprintf(file, "vn %.6f %.6f %.6f\n", normal[0], normal[1], normal[2]);
        }
    }

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const s32 first = i * 4 + 1;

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

static void
actor_model_paint(const ActorBodyRecord *body,
                  const ActorLayout *layout,
                  const ActorLookRecord *look,
                  const u32 seed,
                  Image *image)
{
    image_clear(image, ACTOR_TEXTURE_SIZE, ACTOR_TEXTURE_SIZE);

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const ActorFace *face = &layout->face[i];
        const ActorFaceDirectionRecord *record = &ACTOR_FACE_DIRECTION_RECORD[face->direction];

        for (s32 texel_y = 0; texel_y < face->height; ++texel_y)
        {
            for (s32 texel_x = 0; texel_x < face->width; ++texel_x)
            {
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

    for (s32 i = 0; i < look_count; ++i)
    {
        actor_model_paint(body, &layout, &looks[i], (u32)(i + 1) * 7919u, &image);

        tool_make_path(
            path,
            "%s/textures/actor/%s_%s.png",
            asset_directory,
            looks[i].name,
            body->name
        );
        image_save_png(&image, path);
    }
}
