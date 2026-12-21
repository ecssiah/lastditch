// ============================================================================
// File:    src/app/mesh.c
// Layer:   app
// Purpose: Implementation of CPU-side mesh generation declared in
//          app/mesh.h.
// ============================================================================

#include "app/mesh.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL_iostream.h>

#include "app/constants.h"
#include "app/direction.h"
#include "core/table.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Reference: VOXEL_VERTEX_TABLE
// Purpose:   Corner offsets of each face of a unit cube, relative to the
//            cell's lower corner. The corners of a face are listed
//            counter-clockwise as seen from outside the cube.
// Key:       Direction, then corner number, then Axis
// Order:     faces in Direction order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const s32
    VOXEL_VERTEX_TABLE[FACE_COUNT_PER_VOXEL][VERTEX_COUNT_PER_FACE][COORDINATES_PER_VERTEX] =
{
    { { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 } },
    { { 0, 1, 0 }, { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 1 } },
    { { 1, 1, 0 }, { 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 } },
    { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } },
    { { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } },
    { { 0, 1, 0 }, { 1, 1, 0 }, { 1, 0, 0 }, { 0, 0, 0 } }
};

// ----------------------------------------------------------------------------
// Reference: VOXEL_VERTEX_INDEX_TABLE
// Purpose:   The corners of a face, in the order that draws it as two
//            counter-clockwise triangles.
// Key:       vertex number within the quad
// Order:     first triangle, then second triangle
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const s32 VOXEL_VERTEX_INDEX_TABLE[SECTOR_VERTEX_COUNT_PER_QUAD] = { 0, 1, 2, 0, 2, 3 };

// Documented in src/app/mesh.h.
void
sector_quad_table_init(SectorQuadTable *table,
                       MemoryArena *arena,
                       const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->local_x = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->local_y = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->local_z = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->direction = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->face_type = (FaceType *)column_reserve(arena, sizeof(FaceType), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/mesh.h.
void
voxel_vertex_table_init(VoxelVertexTable *table,
                        MemoryArena *arena,
                        const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->vertex = (VoxelVertex *)column_reserve(arena, sizeof(VoxelVertex), capacity);
    table->row_capacity = capacity;
}

// Documented in src/app/mesh.h.
void
model_vertex_table_init(ModelVertexTable *table,
                        MemoryArena *arena,
                        const s32 capacity,
                        const s32 source_capacity)
{
    memset(table, 0, sizeof(*table));

    table->vertex = (ModelVertex *)column_reserve(arena, sizeof(ModelVertex), capacity);
    table->row_capacity = capacity;
    table->source_position = (f32 *)column_reserve(arena, sizeof(f32) * 3, source_capacity);
    table->source_normal = (f32 *)column_reserve(arena, sizeof(f32) * 3, source_capacity);
    table->source_uv = (f32 *)column_reserve(arena, sizeof(f32) * 2, source_capacity);
    table->source_capacity = source_capacity;
}

// Documented in src/app/mesh.h.
void
mesh_build_sector_quads(const World *world,
                        const s32 sector_index,
                        SectorQuadTable *quad)
{
    const IVec2 sector_coordinate = world_sector_index_to_coordinate(sector_index);
    const s32 origin_x = sector_coordinate.x * SECTOR_SIZE_IN_CELLS;
    const s32 origin_y = sector_coordinate.y * SECTOR_SIZE_IN_CELLS;

    quad->row_count = 0;

    for (s32 z = 0; z < SECTOR_HEIGHT_IN_CELLS; ++z)
    {
        for (s32 y = origin_y; y < origin_y + SECTOR_SIZE_IN_CELLS; ++y)
        {
            for (s32 x = origin_x; x < origin_x + SECTOR_SIZE_IN_CELLS; ++x)
            {
                if (!world_cell_coordinate_is_valid(x, y, z))
                {
                    continue;
                }

                s32 cell_index = world_cell_coordinate_to_index(x, y, z);
                BlockType block_type;
                block_type = world->cell.block_type[cell_index];

                if (block_type == BLOCK_TYPE_NONE)
                {
                    continue;
                }

                u8 mask = world->cell.direction_mask[cell_index];

                while (mask != 0)
                {
                    const Direction direction = direction_from_mask(mask);
                    const FaceType face_type = BLOCK_FACE_TYPE[block_type][direction];

                    if (face_type != FACE_TYPE_NONE)
                    {
                        const s32 row = quad->row_count;

                        table_require_room("sector quad", row + 1, quad->row_capacity);

                        quad->local_x[row] = (u8)(x - origin_x);
                        quad->local_y[row] = (u8)(y - origin_y);
                        quad->local_z[row] = (u8)z;
                        quad->direction[row] = (u8)direction;
                        quad->face_type[row] = face_type;

                        quad->row_count = row + 1;
                    }

                    // Clear the lowest set bit: the direction just handled.
                    mask &= (u8)(mask - 1);
                }
            }
        }
    }
}

// Documented in src/app/mesh.h.
void
mesh_build_block_quads(const BlockType block_type,
                       SectorQuadTable *quad)
{
    quad->row_count = 0;

    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const FaceType face_type = BLOCK_FACE_TYPE[block_type][direction];

        if (face_type != FACE_TYPE_NONE)
        {
            const s32 row = quad->row_count;

            table_require_room("sector quad", row + 1, quad->row_capacity);

            quad->local_x[row] = 0;
            quad->local_y[row] = 0;
            quad->local_z[row] = 0;
            quad->direction[row] = (u8)direction;
            quad->face_type[row] = face_type;

            quad->row_count = row + 1;
        }
    }
}

// Documented in src/app/mesh.h.
u32
mesh_encode_face_texture_index(const FaceType face_type)
{
    const u32 face_type_index = (u32)face_type;
    const u32 none_index = (u32)FACE_TYPE_NONE;
    const u32 texture_layer = face_type_index < none_index ? face_type_index : face_type_index - 1;

    assert(face_type != FACE_TYPE_NONE);

    // The sector shader expects a one-based value and subtracts one before
    // sampling.
    return texture_layer + 1;
}

// ----------------------------------------------------------------------------
// Function: mesh_cloud_lattice
// Purpose:  Gives the value of one point of a lattice of the cloud noise.
// Params:   x      - column of the point, wrapped into the lattice
//           y      - row of the point, wrapped into the lattice
//           octave - lattice the point belongs to
// Returns:  A value from 0.0 to 1.0, the same for the same arguments.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
mesh_cloud_lattice(const u32 x,
                   const u32 y,
                   const u32 octave)
{
    u32 hash = x * 374761393u + y * 668265263u + octave * 2246822519u;

    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;

    return (f32)(hash & 0xFFFFu) / 65535.0f;
}

// Documented in src/app/mesh.h.
void
mesh_build_cloud_texels(u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * 4])
{
    // Lattice points across the texture of the coarsest billows; each finer octave
    // has twice as many, so that every octave tiles with the texture.
    const u32 first_period = 4;
    const u32 octave_count = 5;

    for (s32 y = 0; y < MESH_CLOUD_TEXTURE_SIZE; ++y)
    {
        for (s32 x = 0; x < MESH_CLOUD_TEXTURE_SIZE; ++x)
        {
            f32 value = 0.0f;
            f32 amplitude = 0.5f;
            f32 amplitude_total = 0.0f;
            u32 period = first_period;

            for (u32 octave = 0; octave < octave_count; ++octave)
            {
                const f32 cell = (f32)MESH_CLOUD_TEXTURE_SIZE / (f32)period;
                const f32 lattice_x = (f32)x / cell;
                const f32 lattice_y = (f32)y / cell;
                const u32 x0 = (u32)lattice_x;
                const u32 y0 = (u32)lattice_y;
                const u32 x1 = (x0 + 1) % period;
                const u32 y1 = (y0 + 1) % period;
                f32 along_x = lattice_x - (f32)x0;
                f32 along_y = lattice_y - (f32)y0;

                along_x = along_x * along_x * (3.0f - 2.0f * along_x);
                along_y = along_y * along_y * (3.0f - 2.0f * along_y);

                const f32 bottom = (
                    mesh_cloud_lattice(x0, y0, octave) +
                    (mesh_cloud_lattice(x1, y0, octave) - mesh_cloud_lattice(x0, y0, octave)) *
                        along_x
                );
                const f32 top = (
                    mesh_cloud_lattice(x0, y1, octave) +
                    (mesh_cloud_lattice(x1, y1, octave) - mesh_cloud_lattice(x0, y1, octave)) *
                        along_x
                );

                value += amplitude * (bottom + (top - bottom) * along_y);
                amplitude_total += amplitude;
                amplitude *= 0.5f;
                period *= 2;
            }

            value /= amplitude_total;

            // Stretch the contrast, which averaging the octaves flattened.
            value = (value - 0.5f) * 1.8f + 0.5f;
            value = value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);

            u8 *texel = &texels[((size_t)y * MESH_CLOUD_TEXTURE_SIZE + (size_t)x) * 4];
            const u8 gray = (u8)(value * 255.0f + 0.5f);

            texel[0] = gray;
            texel[1] = gray;
            texel[2] = gray;
            texel[3] = 255;
        }
    }
}

// Documented in src/app/mesh.h.
void
mesh_build_skyline(SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT])
{
    s32 row = 0;

    for (s32 box = 0; box < SKYLINE_BOX_COUNT; ++box)
    {
        Vec3 min;
        Vec3 max;
        Color tone;
        skyline_get_box(box, &min, &max, &tone);

        const f32 low[AXIS_COUNT] = { min.x, min.y, min.z };
        const f32 size[AXIS_COUNT] = { max.x - min.x, max.y - min.y, max.z - min.z };

        for (s32 direction = 0; direction < FACE_COUNT_PER_VOXEL; ++direction)
        {
            if (direction == DIRECTION_DOWN)
            {
                continue;
            }

            for (s32 index = 0; index < SECTOR_VERTEX_COUNT_PER_QUAD; ++index)
            {
                const s32 *corner = VOXEL_VERTEX_TABLE[direction][VOXEL_VERTEX_INDEX_TABLE[index]];
                SkylineVertex *out = &vertex[row++];

                for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
                {
                    out->position[axis] = low[axis] + (f32)corner[axis] * size[axis];
                    out->normal[axis] = (f32)DIRECTION_NORMAL[direction][axis];
                }

                out->color[0] = tone.r;
                out->color[1] = tone.g;
                out->color[2] = tone.b;
            }
        }
    }

    assert(row == MESH_SKYLINE_VERTEX_COUNT);
}

// Documented in src/app/mesh.h.
void
mesh_build_sector_vertices(const SectorQuadTable *quad,
                           VoxelVertexTable *vertex)
{
    table_require_room(
        "voxel vertex",
        quad->row_count * SECTOR_VERTEX_COUNT_PER_QUAD,
        vertex->row_capacity
    );

    vertex->row_count = 0;

    for (s32 row = 0; row < quad->row_count; ++row)
    {
        const u32 direction = quad->direction[row];
        const u32 face_texture_index = mesh_encode_face_texture_index(quad->face_type[row]);

        for (s32 index = 0; index < SECTOR_VERTEX_COUNT_PER_QUAD; ++index)
        {
            const s32 *corner = VOXEL_VERTEX_TABLE[direction][VOXEL_VERTEX_INDEX_TABLE[index]];
            const u32 position_x = (u32)(quad->local_x[row] + corner[0]);
            const u32 position_y = (u32)(quad->local_y[row] + corner[1]);
            const u32 position_z = (u32)(quad->local_z[row] + corner[2]);
            VoxelVertex *voxel_vertex = &vertex->vertex[vertex->row_count++];

            voxel_vertex->vertex =
                (position_x & 63u) |
                ((position_y & 63u) << 6u) |
                ((position_z & 255u) << 12u);

            voxel_vertex->face_type =
                (face_texture_index & 255u) |
                ((direction & 7u) << 8u);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: mesh_append_f32
// Purpose:  Appends a tuple to one of the scratch arrays a model file is read
//           into.
// Params:   column      - the scratch array
//           count       - number of tuples stored; incremented
//           capacity    - number of tuples the array holds
//           values      - the tuple to append
//           value_count - number of f32 values per tuple
// Returns:  nothing
// Reads:    values
// Writes:   column, count
// ----------------------------------------------------------------------------
static void
mesh_append_f32(f32 *column,
                s32 *count,
                const s32 capacity,
                const f32 *values,
                const s32 value_count)
{
    table_require_room("model source", *count + 1, capacity);

    for (s32 index = 0; index < value_count; ++index)
    {
        column[*count * value_count + index] = values[index];
    }

    *count += 1;
}

// Documented in src/app/mesh.h.
int
mesh_load_model(const char *path,
                ModelVertexTable *vertex)
{
    size_t file_size = 0;
    char *file_data = (char *)SDL_LoadFile(path, &file_size);
    f32 *position_array = vertex->source_position;
    f32 *normal_array = vertex->source_normal;
    f32 *uv_array = vertex->source_uv;
    s32 position_count = 0;
    s32 normal_count = 0;
    s32 uv_count = 0;

    vertex->row_count = 0;

    if (file_data == NULL)
    {
        return false;
    }

    // SDL_LoadFile terminates the data with a null byte, so the file can be
    // cut into lines in place.
    char *line = file_data;

    while (*line != '\0')
    {
        char *line_end = strchr(line, '\n');
        char *next_line = line_end != NULL ? line_end + 1 : line + strlen(line);

        if (line_end != NULL)
        {
            *line_end = '\0';
        }

        f32 values[3];
        if (strncmp(line, "v ", 2) == 0)
        {
            if (sscanf(line, "v %f %f %f", &values[0], &values[1], &values[2]) == 3)
            {
                mesh_append_f32(
                    position_array,
                    &position_count,
                    vertex->source_capacity,
                    values,
                    3
                );
            }
        }
        else if (strncmp(line, "vn ", 3) == 0)
        {
            if (sscanf(line, "vn %f %f %f", &values[0], &values[1], &values[2]) == 3)
            {
                mesh_append_f32(normal_array, &normal_count, vertex->source_capacity, values, 3);
            }
        }
        else if (strncmp(line, "vt ", 3) == 0)
        {
            if (sscanf(line, "vt %f %f", &values[0], &values[1]) == 2)
            {
                mesh_append_f32(uv_array, &uv_count, vertex->source_capacity, values, 2);
            }
        }
        else if (strncmp(line, "f ", 2) == 0)
        {
            int p[3];
            int n[3];
            int uv[3];
            const int scanned = sscanf(
                line, "f %d/%d/%d %d/%d/%d %d/%d/%d",
                &p[0], &uv[0], &n[0], &p[1], &uv[1], &n[1], &p[2], &uv[2], &n[2]
            );

            int is_valid = scanned == 9;

            for (s32 index = 0; is_valid && index < 3; ++index)
            {
                is_valid =
                    p[index] >= 1 && p[index] <= position_count &&
                    n[index] >= 1 && n[index] <= normal_count &&
                    uv[index] >= 1 && uv[index] <= uv_count;
            }

            if (is_valid)
            {
                table_require_room("model vertex", vertex->row_count + 3, vertex->row_capacity);

                for (s32 index = 0; index < 3; ++index)
                {
                    const f32 *position = &position_array[(p[index] - 1) * 3];
                    const f32 *normal = &normal_array[(n[index] - 1) * 3];
                    const f32 *texture_uv = &uv_array[(uv[index] - 1) * 2];
                    ModelVertex *model_vertex = &vertex->vertex[vertex->row_count++];

                    model_vertex->position[0] = position[0];
                    model_vertex->position[1] = position[1];
                    model_vertex->position[2] = position[2];

                    model_vertex->normal[0] = normal[0];
                    model_vertex->normal[1] = normal[1];
                    model_vertex->normal[2] = normal[2];

                    model_vertex->uv[0] = texture_uv[0];
                    model_vertex->uv[1] = texture_uv[1];
                }
            }
        }

        line = next_line;
    }

    SDL_free(file_data);

    return true;
}

// ----------------------------------------------------------------------------
// Function: mesh_voxel_design_face_is_shown
// Purpose:  Tests whether a side of a filled voxel of a design is seen.
// Params:   design    - design to read
//           x         - voxel coordinate along X
//           y         - voxel coordinate along Y
//           z         - voxel coordinate along Z
//           direction - side of the voxel
// Returns:  true when the voxel next to that side is empty and outside the head.
// Reads:    design.voxel, DIRECTION_NORMAL, DESIGN_HEAD_BOX
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
mesh_voxel_design_face_is_shown(const VoxelDesign *design,
                                const s32 x,
                                const s32 y,
                                const s32 z,
                                const s32 direction)
{
    const s32 *normal = DIRECTION_NORMAL[direction];
    const s32 next_x = x + normal[AXIS_X];
    const s32 next_y = y + normal[AXIS_Y];
    const s32 next_z = z + normal[AXIS_Z];

    return (
        voxel_design_get(design, next_x, next_y, next_z) == 0 &&
        !voxel_design_is_head(next_x, next_y, next_z)
    );
}

// Documented in src/app/mesh.h.
void
mesh_build_voxel_design(const VoxelDesign *design,
                        ModelVertexTable *vertex)
{
    s32 face_count = 0;

    vertex->row_count = 0;

    for (s32 pass = 0; pass < 2; ++pass)
    {
        // The first pass counts the faces. A design of more faces than the table
        // holds is drawn only as far as it fits.
        if (pass == 1 && face_count * SECTOR_VERTEX_COUNT_PER_QUAD > vertex->row_capacity)
        {
            LOG_WARN(
                "A design of %d faces is drawn with only its first %d",
                (int)face_count,
                (int)(vertex->row_capacity / SECTOR_VERTEX_COUNT_PER_QUAD)
            );
        }

        for (s32 z = VOXEL_DESIGN_MIN_Z; z < VOXEL_DESIGN_MIN_Z + VOXEL_DESIGN_SIZE_Z; ++z)
        {
            for (s32 y = VOXEL_DESIGN_MIN_Y; y < VOXEL_DESIGN_MIN_Y + VOXEL_DESIGN_SIZE_Y; ++y)
            {
                for (s32 x = VOXEL_DESIGN_MIN_X; x < VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X; ++x)
                {
                    const s32 number = voxel_design_get(design, x, y, z);

                    if (number == 0)
                    {
                        continue;
                    }

                    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
                    {
                        if (!mesh_voxel_design_face_is_shown(design, x, y, z, direction))
                        {
                            continue;
                        }

                        if (pass == 0)
                        {
                            ++face_count;
                            continue;
                        }

                        if (vertex->row_count + SECTOR_VERTEX_COUNT_PER_QUAD > vertex->row_capacity)
                        {
                            continue;
                        }

                        mesh_build_design_face(
                            x,
                            y,
                            z,
                            direction,
                            0.0f,
                            number - 1,
                            direction,
                            &vertex->vertex[vertex->row_count]
                        );
                        vertex->row_count += SECTOR_VERTEX_COUNT_PER_QUAD;
                    }
                }
            }
        }
    }
}

// Documented in src/app/mesh.h.
void
mesh_build_design_face(const s32 x,
                       const s32 y,
                       const s32 z,
                       const s32 direction,
                       const f32 lift,
                       const s32 column,
                       const s32 row,
                       ModelVertex *vertex)
{
    const s32 *normal = DIRECTION_NORMAL[direction];

    // Each face samples the middle of its texel.
    const f32 u = ((f32)column + 0.5f) / (f32)MESH_DESIGN_TEXTURE_WIDTH;
    const f32 v = ((f32)row + 0.5f) / (f32)MESH_DESIGN_TEXTURE_HEIGHT;

    for (s32 element = 0; element < SECTOR_VERTEX_COUNT_PER_QUAD; ++element)
    {
        const s32 *corner = VOXEL_VERTEX_TABLE[direction][VOXEL_VERTEX_INDEX_TABLE[element]];
        ModelVertex *model_vertex = &vertex[element];

        model_vertex->position[0] = (
            ((f32)(x + corner[0]) + lift * (f32)normal[AXIS_X]) / (f32)CELL_SIZE_IN_PIXELS
        );
        model_vertex->position[1] = (
            ((f32)(y + corner[1]) + lift * (f32)normal[AXIS_Y]) / (f32)CELL_SIZE_IN_PIXELS
        );
        model_vertex->position[2] = (
            ((f32)(z + corner[2]) + lift * (f32)normal[AXIS_Z]) / (f32)CELL_SIZE_IN_PIXELS
        );

        model_vertex->normal[0] = (f32)normal[AXIS_X];
        model_vertex->normal[1] = (f32)normal[AXIS_Y];
        model_vertex->normal[2] = (f32)normal[AXIS_Z];

        model_vertex->uv[0] = u;
        model_vertex->uv[1] = v;
    }
}

// Documented in src/app/mesh.h.
void
mesh_build_voxel_design_texels(const VoxelDesign *design,
                               u8 *texels)
{
    memset(texels, 0, (size_t)MESH_DESIGN_TEXTURE_WIDTH * MESH_DESIGN_TEXTURE_HEIGHT * 4);

    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        for (s32 row = 0; row < design->color_count; ++row)
        {
            u8 *texel = &texels[((size_t)direction * MESH_DESIGN_TEXTURE_WIDTH + (size_t)row) * 4];

            for (s32 channel = 0; channel < DESIGN_COLOR_CHANNELS; ++channel)
            {
                const f32 shaded = (
                    (f32)design->color[row][channel] * DESIGN_FACE_SHADE[direction] + 0.5f
                );

                texel[channel] = (u8)f32_clamp(shaded, 0.0f, 255.0f);
            }

            texel[3] = 255;
        }
    }

    // The editor's highlights: a pale gold for where a voxel goes, red for one about
    // to go.
    {
        static const u8 highlight[2][4] = { { 255, 244, 196, 255 }, { 236, 64, 52, 255 } };

        memcpy(
            &texels[
                ((size_t)MESH_DESIGN_HIGHLIGHT_PLACE * MESH_DESIGN_TEXTURE_WIDTH +
                 MESH_DESIGN_HIGHLIGHT_COLUMN) * 4
            ],
            highlight[0],
            4
        );
        memcpy(
            &texels[
                ((size_t)MESH_DESIGN_HIGHLIGHT_ERASE * MESH_DESIGN_TEXTURE_WIDTH +
                 MESH_DESIGN_HIGHLIGHT_COLUMN) * 4
            ],
            highlight[1],
            4
        );
    }
}
