#ifndef APP_MESH_H
#define APP_MESH_H

#include "app/block.h"
#include "app/design.h"
#include "app/skyline.h"
#include "app/world.h"

#include "core/memory.h"
#include "core/types.h"

typedef struct VoxelVertex
{
    u32 vertex;
    u32 face_type;
} VoxelVertex;

typedef struct ModelVertex
{
    f32 position[3];
    f32 normal[3];
    f32 uv[2];
} ModelVertex;

typedef struct SkylineVertex
{
    f32 position[3];
    f32 normal[3];
    f32 color[3];
} SkylineVertex;

typedef struct SkyVertex
{
    f32 position[2];
} SkyVertex;

typedef struct DebugVertex
{
    f32 position[3];
    f32 color[3];
} DebugVertex;

typedef struct TextVertex
{
    f32 position[2];
    f32 uv[2];
} TextVertex;

typedef struct UiVertex
{
    f32 position[2];
    f32 color[4];
} UiVertex;

#define SECTOR_VERTEX_COUNT_PER_QUAD 6

typedef struct SectorQuad
{
    u8 local_x;
    u8 local_y;
    u8 local_z;
    u8 direction;
    FaceType face_type;
} SectorQuad;

typedef struct SectorQuadList
{
    SectorQuad *quad;
    s32 count;
    s32 capacity;
} SectorQuadList;

typedef struct VoxelVertexList
{
    VoxelVertex *vertex;
    s32 count;
    s32 capacity;
} VoxelVertexList;

typedef struct ModelVertexList
{
    ModelVertex *vertex;
    s32 count;
    s32 capacity;
    s32 source_capacity;
    f32 *source_position;
    f32 *source_normal;
    f32 *source_uv;
} ModelVertexList;

void mesh_build_sector_quads(const World *world,
                             s32 sector_index,
                             SectorQuadList *quad);

void mesh_build_block_quads(BlockType block_type,
                            SectorQuadList *quad);

#define MESH_SKYLINE_FACES_PER_BOX (FACE_COUNT_PER_VOXEL - 1)
#define MESH_SKYLINE_VERTEX_COUNT \
    (SKYLINE_BOX_COUNT * MESH_SKYLINE_FACES_PER_BOX * SECTOR_VERTEX_COUNT_PER_QUAD)

void mesh_build_skyline(SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT]);

#define MESH_CLOUD_TEXTURE_SIZE 256

void mesh_build_cloud_texels(u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * 4]);

void mesh_build_sector_vertices(const SectorQuadList *quad,
                                VoxelVertexList *vertex);

u32 mesh_encode_face_texture_index(FaceType face_type);

int mesh_load_model(const char *path,
                    ModelVertexList *vertex);

#define MESH_DESIGN_TEXTURE_WIDTH (VOXEL_DESIGN_COLOR_CAPACITY + 1)
#define MESH_DESIGN_TEXTURE_HEIGHT 8
#define MESH_DESIGN_HIGHLIGHT_COLUMN (MESH_DESIGN_TEXTURE_WIDTH - 1)
#define MESH_DESIGN_HIGHLIGHT_PLACE 0
#define MESH_DESIGN_HIGHLIGHT_ERASE 1

void mesh_build_voxel_design(const VoxelDesign *design,
                             ModelVertexList *vertex);

void mesh_build_design_face(s32 x,
                            s32 y,
                            s32 z,
                            s32 direction,
                            f32 lift,
                            s32 column,
                            s32 row,
                            ModelVertex *vertex);

void mesh_build_voxel_design_texels(const VoxelDesign *design,
                                    u8 *texels);

#define MESH_SECTOR_QUAD_CAPACITY (SECTOR_VOLUME_IN_CELLS * 3)
#define MESH_MODEL_VERTEX_CAPACITY 262144
#define MESH_MODEL_SOURCE_CAPACITY 65536

void sector_quad_list_init(SectorQuadList *list,
                           MemoryArena *arena,
                           s32 capacity);

void voxel_vertex_list_init(VoxelVertexList *list,
                            MemoryArena *arena,
                            s32 capacity);

void model_vertex_list_init(ModelVertexList *list,
                            MemoryArena *arena,
                            s32 capacity,
                            s32 source_capacity);

#endif
