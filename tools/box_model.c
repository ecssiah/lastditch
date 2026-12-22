#include "box_model.h"

#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "asset_data.h"
#include "image.h"

typedef enum FaceDirection
{
    FACE_DIRECTION_POSITIVE_X,
    FACE_DIRECTION_NEGATIVE_X,
    FACE_DIRECTION_POSITIVE_Y,
    FACE_DIRECTION_NEGATIVE_Y,
    FACE_DIRECTION_POSITIVE_Z,
    FACE_DIRECTION_NEGATIVE_Z,
    FACE_DIRECTION_COUNT
} FaceDirection;

typedef struct FaceDirectionRecord
{
    const char *name;
    s32 axis;
    s32 is_positive;
    s32 a;
    s32 b;
    f64 shade;
} FaceDirectionRecord;

static const FaceDirectionRecord FACE_DIRECTION_RECORD[FACE_DIRECTION_COUNT] =
{
    { "+x", 0, 1, 1, 2, 1.00 },
    { "-x", 0, 0, 2, 1, 1.00 },
    { "+y", 1, 1, 2, 0, 0.88 },
    { "-y", 1, 0, 0, 2, 0.88 },
    { "+z", 2, 1, 0, 1, 1.25 },
    { "-z", 2, 0, 1, 0, 0.72 },
};

#define PLATE_SHADE_COUNT 5

static const f64 PLATE_SHADE[PLATE_SHADE_COUNT] = { 0.95, 1.0, 1.03, 0.98, 1.01 };

typedef struct Piece
{
    s32 a0;
    s32 a1;
    s32 b0;
    s32 b1;
} Piece;

typedef struct Face
{
    s32 direction;
    s32 origin[3];
    s32 length_a;
    s32 length_b;
    s32 swatch;
} Face;

typedef struct Swatch
{
    s32 material;
    s32 direction;
    s32 width;
    s32 height;
    s32 x;
    s32 y;
} Swatch;

typedef struct BoxModelLayout
{
    s32 face_count;
    Face face[BOX_MODEL_FACE_CAPACITY];
    s32 swatch_count;
    Swatch swatch[BOX_MODEL_SWATCH_CAPACITY];
    const MaterialRecord *materials;
} BoxModelLayout;

static BoxModelLayout box_model_layout;
static Image box_model_image;
static u8 box_model_voxel[BOX_MODEL_VOXEL_SPAN][BOX_MODEL_VOXEL_SPAN][BOX_MODEL_VOXEL_SPAN];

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

static void
box_model_hide(const BoxRecord *solid,
               const s32 direction,
               const s32 outside,
               Piece *piece,
               s32 *count)
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_RECORD[direction];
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

static s32
box_model_find_swatch(BoxModelLayout *layout,
                      const s32 material,
                      const s32 direction,
                      const s32 length_a,
                      const s32 length_b)
{
    const s32 width = length_a > length_b ? length_a : length_b;
    const s32 height = length_a > length_b ? length_b : length_a;
    s32 index = 0;

    while (
        index < layout->swatch_count &&
        (
            layout->swatch[index].material != material ||
            layout->swatch[index].direction != direction
        )
    )
    {
        ++index;
    }

    if (index == layout->swatch_count)
    {
        if (index >= BOX_MODEL_SWATCH_CAPACITY)
        {
            tool_fail("a model has more than %d swatches", BOX_MODEL_SWATCH_CAPACITY);
        }

        layout->swatch[index] = (Swatch){ material, direction, 0, 0, 0, 0 };
        layout->swatch_count += 1;
    }

    Swatch *swatch = &layout->swatch[index];

    swatch->width = width > swatch->width ? width : swatch->width;
    swatch->height = height > swatch->height ? height : swatch->height;

    return index;
}

static void
box_model_add_face(const BoxModelRecord *model,
                   BoxModelLayout *layout,
                   const BoxRecord *box,
                   const s32 direction,
                   const s32 plane,
                   const Piece piece)
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_RECORD[direction];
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

static void
box_model_build_faces(const BoxModelRecord *model,
                      BoxModelLayout *layout)
{
    static Piece piece[BOX_MODEL_PIECE_CAPACITY];

    layout->face_count = 0;
    layout->swatch_count = 0;
    layout->materials = model->materials;

    for (s32 i = 0; i < model->box_count; ++i)
    {
        const BoxRecord *box = &model->boxes[i];

        for (s32 direction = 0; direction < FACE_DIRECTION_COUNT; ++direction)
        {
            const FaceDirectionRecord *record = &FACE_DIRECTION_RECORD[direction];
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
                if (other != i)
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

    return strcmp(
        FACE_DIRECTION_RECORD[a->direction].name,
        FACE_DIRECTION_RECORD[b->direction].name
    );
}

static void
box_model_place_swatches(const BoxModelRecord *model,
                         BoxModelLayout *layout)
{
    const s32 size = model->texture_size;
    s32 order[BOX_MODEL_SWATCH_CAPACITY];
    static s32 skyline[IMAGE_SIZE_CAPACITY];
    s32 shelf_x = 0;
    s32 shelf_y = 0;
    s32 shelf_height = 0;

    for (s32 i = 0; i < layout->swatch_count; ++i)
    {
        order[i] = i;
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

static void
box_model_get_corner(const BoxModelLayout *layout,
                     const Face *face,
                     const s32 corner,
                     const s32 size,
                     f64 position[3],
                     f64 uv[2])
{
    const FaceDirectionRecord *record = &FACE_DIRECTION_RECORD[face->direction];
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

    uv[0] = (f64)(swatch->x + (a_is_u ? step_a : step_b)) / (f64)size;
    uv[1] = (f64)(size - (swatch->y + height) + (a_is_u ? step_b : step_a)) / (f64)size;
}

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

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        for (s32 corner = 0; corner < 4; ++corner)
        {
            box_model_get_corner(
                layout,
                &layout->face[i],
                corner,
                model->texture_size,
                position,
                uv
            );
            fprintf(file, "v %.6f %.6f %.6f\n", position[0], position[1], position[2]);
        }
    }

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        for (s32 corner = 0; corner < 4; ++corner)
        {
            box_model_get_corner(
                layout,
                &layout->face[i],
                corner,
                model->texture_size,
                position,
                uv
            );
            fprintf(file, "vt %.10f %.10f\n", uv[0], uv[1]);
        }
    }

    for (s32 i = 0; i < layout->face_count; ++i)
    {
        const FaceDirectionRecord *record = &FACE_DIRECTION_RECORD[layout->face[i].direction];
        f64 normal[3] = { 0.0, 0.0, 0.0 };

        normal[record->axis] = record->is_positive ? 1.0 : -1.0;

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

static void
box_model_write_texture(const BoxModelRecord *model,
                        const BoxModelLayout *layout,
                        const s32 nation,
                        const char *path)
{
    Image *image = &box_model_image;

    image_clear(image, model->texture_size, model->texture_size);

    for (s32 i = 0; i < layout->swatch_count; ++i)
    {
        const Swatch *swatch = &layout->swatch[i];
        const MaterialRecord *material = &model->materials[swatch->material];
        const ToolColor base =
            material->takes_nation_color
            ? TOOL_NATION_COLOR[nation]
            : material->color;
        const int is_glow = material->pattern == MATERIAL_PATTERN_GLOW;
        const f64 shade = is_glow ? 1.0 : FACE_DIRECTION_RECORD[swatch->direction].shade;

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

    for (s32 i = 0; i < model->box_count; ++i)
    {
        const BoxRecord *box = &model->boxes[i];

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

    for (s32 i = 0; i < model->material_count; ++i)
    {
        const MaterialRecord *material = &model->materials[i];
        const ToolColor color =
            material->takes_nation_color
            ? TOOL_NATION_COLOR[nation]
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

void
box_model_generate(const BoxModelRecord *model,
                   const char *asset_directory)
{
    BoxModelLayout *layout = &box_model_layout;
    char path[TOOL_PATH_CAPACITY];
    int has_nation_color = false;

    for (s32 i = 0; i < model->material_count; ++i)
    {
        has_nation_color = has_nation_color || model->materials[i].takes_nation_color;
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

        tool_make_path(name, "%s_%s", model->name, TOOL_NATION_NAME[nation]);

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
