// ============================================================================
// File:    src/app/mesh.h
// Layer:   app
// Purpose: CPU-side mesh generation: turning the cell table into the vertices of
//          sector meshes and loading actor models from disk, through staging tables
//          refilled for each sector or model. The vertex formats here are shared with
//          the shaders: each struct is the exact byte layout of one vertex in a GPU
//          vertex buffer, so field order and types must match the vertex attributes
//          declared in render.c and the inputs of the corresponding shader. Nothing here
//          touches the GPU; the renderer uploads the results.
// ============================================================================

#ifndef APP_MESH_H
#define APP_MESH_H

#include "app/block.h"
#include "app/design.h"
#include "app/skyline.h"
#include "app/world.h"

#include "core/memory.h"
#include "core/types.h"

// One vertex of a block face, bit-packed. Input of the sector shader.
typedef struct VoxelVertex
{
    // Corner position within the sector: x in bits 0-5, y in bits 6-11, z in bits 12-19.
    u32 vertex;
    // Texture layer plus one in bits 0-7, Direction of the face in bits 8-10.
    u32 face_type;
} VoxelVertex;

// One vertex of an actor model. Input of the model shader.
typedef struct ModelVertex
{
    // Position in model space.
    f32 position[3];
    // Surface normal in model space.
    f32 normal[3];
    // Texture coordinate.
    f32 uv[2];
} ModelVertex;

// One vertex of a box of the skyline. Input of the skyline shader.
typedef struct SkylineVertex
{
    // Position in world space.
    f32 position[3];
    // Outward normal of the box side, along one axis.
    f32 normal[3];
    // Color of the box's facade, before shading: red, green, blue.
    f32 color[3];
} SkylineVertex;

// One corner of the triangle that covers the screen with the sky. Input of the sky shader.
typedef struct SkyVertex
{
    // Position in normalized device coordinates.
    f32 position[2];
} SkyVertex;

// One end point of a debug line. Input of the debug shader.
typedef struct DebugVertex
{
    // Position in world space.
    f32 position[3];
    // Line color: red, green, blue.
    f32 color[3];
} DebugVertex;

// One vertex of a glyph quad. Input of the text shader.
typedef struct TextVertex
{
    // Position in screen pixels; y grows downwards.
    f32 position[2];
    // Coordinate in the glyph atlas texture.
    f32 uv[2];
} TextVertex;

// One corner of a screen panel. Input of the ui shader.
typedef struct UiVertex
{
    // Position in screen pixels; y grows downwards.
    f32 position[2];
    // Color: red, green, blue, opacity.
    f32 color[4];
} UiVertex;

// How block faces become triangles.

// Vertices emitted per visible face: two triangles.
#define SECTOR_VERTEX_COUNT_PER_QUAD 6

// The visible block faces of one sector: one row per face that borders an empty cell and has a face
// type to show.
typedef struct SectorQuadTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // Cell X relative to the sector origin, 0 <= x < SECTOR_SIZE_IN_CELLS.
    u8 *local_x;

    // Cell Y relative to the sector origin, 0 <= y < SECTOR_SIZE_IN_CELLS.
    u8 *local_y;

    // Cell Z, 0 <= z < SECTOR_HEIGHT_IN_CELLS.
    u8 *local_z;

    // Direction the face points in.
    u8 *direction;

    // [FK -> FACE_TYPE_NAME] Appearance of the face; never FACE_TYPE_NONE.
    FaceType *face_type;
} SectorQuadTable;

// The vertices of one sector mesh, in the layout uploaded to the GPU: SECTOR_VERTEX_COUNT_PER_QUAD
// consecutive rows per quad.
typedef struct VoxelVertexTable
{
    // Number of vertices stored.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Packed vertices, in GPU layout.
    VoxelVertex *vertex;
} VoxelVertexTable;

// The vertices of one loaded model, in the layout uploaded to the GPU: three consecutive rows per
// triangle.
typedef struct ModelVertexTable
{
    // Number of vertices stored.
    s32 row_count;

    // Number of vertices the column can hold.
    s32 row_capacity;

    // Vertices, in GPU layout.
    ModelVertex *vertex;

    // Number of tuples each of the source columns can hold.
    s32 source_capacity;

    // Scratch of mesh_load_model: the positions of the file being read, three
    // values each.
    f32 *source_position;

    // Scratch: its normals, three values each.
    f32 *source_normal;

    // Scratch: its texture coordinates, two values each.
    f32 *source_uv;
} ModelVertexTable;

void mesh_build_sector_quads(const World *world,
                             s32 sector_index,
                             SectorQuadTable *quad);

void mesh_build_block_quads(BlockType block_type,
                            SectorQuadTable *quad);

// Size of the skyline's mesh.

// Sides drawn of each box of the skyline: all but the bottom, which is never seen
// from above.
#define MESH_SKYLINE_FACES_PER_BOX (FACE_COUNT_PER_VOXEL - 1)
// Vertices of the whole skyline.
#define MESH_SKYLINE_VERTEX_COUNT \
    (SKYLINE_BOX_COUNT * MESH_SKYLINE_FACES_PER_BOX * SECTOR_VERTEX_COUNT_PER_QUAD)

void mesh_build_skyline(SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT]);

// Size of the texture of the clouds.

// Edge length of the cloud texture, in texels. It tiles in both directions.
#define MESH_CLOUD_TEXTURE_SIZE 256

void mesh_build_cloud_texels(u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * 4]);

void mesh_build_sector_vertices(const SectorQuadTable *quad,
                                VoxelVertexTable *vertex);

u32 mesh_encode_face_texture_index(FaceType face_type);

int mesh_load_model(const char *path,
                    ModelVertexTable *vertex);

// Size of the texture a voxel design is drawn with: one column per color of the design and one row
// per Direction, each texel the color as a face looking that way shows it (DESIGN_FACE_SHADE).

// Texels across: one per color a design can have, and one to spare.
#define MESH_DESIGN_TEXTURE_WIDTH (VOXEL_DESIGN_COLOR_CAPACITY + 1)
// Texels down: one per Direction, and two to spare.
#define MESH_DESIGN_TEXTURE_HEIGHT 8
// Column no color of a design uses, which holds the editor's highlight colors.
#define MESH_DESIGN_HIGHLIGHT_COLUMN (MESH_DESIGN_TEXTURE_WIDTH - 1)
// Row of the highlight column with the color of the side a new voxel goes
// against.
#define MESH_DESIGN_HIGHLIGHT_PLACE 0
// Row of the highlight column with the color of the side of a voxel about to be
// erased.
#define MESH_DESIGN_HIGHLIGHT_ERASE 1

void mesh_build_voxel_design(const VoxelDesign *design,
                             ModelVertexTable *vertex);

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

// The room the meshing tables are given when the renderer starts.

// Most visible faces one sector can have: three a cell, which only a checkerboard of
// blocks reaches, so no sector ever has more.
#define MESH_SECTOR_QUAD_CAPACITY (SECTOR_VOLUME_IN_CELLS * 3)
// Most vertices one model or voxel design is drawn with.
#define MESH_MODEL_VERTEX_CAPACITY 262144
// Most positions, normals or texture coordinates one model file holds.
#define MESH_MODEL_SOURCE_CAPACITY 65536

void sector_quad_table_init(SectorQuadTable *table,
                            MemoryArena *arena,
                            s32 capacity);

void voxel_vertex_table_init(VoxelVertexTable *table,
                             MemoryArena *arena,
                             s32 capacity);

void model_vertex_table_init(ModelVertexTable *table,
                             MemoryArena *arena,
                             s32 capacity,
                             s32 source_capacity);

#endif
