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

// ----------------------------------------------------------------------------
// Record:  VoxelVertex
// Purpose: One vertex of a block face, bit-packed. Input of the sector
//          shader.
// ----------------------------------------------------------------------------
typedef struct VoxelVertex
{
    // Corner position within the sector: x in bits 0-5, y in bits 6-11, z in bits 12-19.
    u32 vertex;
    // Texture layer plus one in bits 0-7, Direction of the face in bits 8-10.
    u32 face_type;
} VoxelVertex;

// ----------------------------------------------------------------------------
// Record:  ModelVertex
// Purpose: One vertex of an actor model. Input of the model shader.
// ----------------------------------------------------------------------------
typedef struct ModelVertex
{
    // Position in model space.
    f32 position[3];
    // Surface normal in model space.
    f32 normal[3];
    // Texture coordinate.
    f32 uv[2];
} ModelVertex;

// ----------------------------------------------------------------------------
// Record:  SkylineVertex
// Purpose: One vertex of a box of the skyline. Input of the skyline shader.
// ----------------------------------------------------------------------------
typedef struct SkylineVertex
{
    // Position in world space.
    f32 position[3];
    // Outward normal of the box side, along one axis.
    f32 normal[3];
    // Color of the box's facade, before shading: red, green, blue.
    f32 color[3];
} SkylineVertex;

// ----------------------------------------------------------------------------
// Record:  SkyVertex
// Purpose: One corner of the triangle that covers the screen with the sky. Input
//          of the sky shader.
// ----------------------------------------------------------------------------
typedef struct SkyVertex
{
    // Position in normalized device coordinates.
    f32 position[2];
} SkyVertex;

// ----------------------------------------------------------------------------
// Record:  DebugVertex
// Purpose: One end point of a debug line. Input of the debug shader.
// ----------------------------------------------------------------------------
typedef struct DebugVertex
{
    // Position in world space.
    f32 position[3];
    // Line color: red, green, blue.
    f32 color[3];
} DebugVertex;

// ----------------------------------------------------------------------------
// Record:  TextVertex
// Purpose: One vertex of a glyph quad. Input of the text shader.
// ----------------------------------------------------------------------------
typedef struct TextVertex
{
    // Position in screen pixels; y grows downwards.
    f32 position[2];
    // Coordinate in the glyph atlas texture.
    f32 uv[2];
} TextVertex;

// ----------------------------------------------------------------------------
// Record:  UiVertex
// Purpose: One corner of a screen panel. Input of the ui shader.
// ----------------------------------------------------------------------------
typedef struct UiVertex
{
    // Position in screen pixels; y grows downwards.
    f32 position[2];
    // Color: red, green, blue, opacity.
    f32 color[4];
} UiVertex;

// ----------------------------------------------------------------------------
// Constants: sector mesh geometry
// Purpose:   How block faces become triangles.
// ----------------------------------------------------------------------------
// Vertices emitted per visible face: two triangles.
#define SECTOR_VERTEX_COUNT_PER_QUAD 6

// ----------------------------------------------------------------------------
// Table:    SectorQuadTable
// Purpose:  The visible block faces of one sector: one row per face that
//           borders an empty cell and has a face type to show.
// Key:      (local_x, local_y, local_z, direction)
// Order:    by cell (z, then y, then x), then by Direction
// Lifetime: staging; emptied and refilled by mesh_build_sector_quads for
//           each sector; room for the most a sector can have set up by
//           sector_quad_table_init from the renderer's arena
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Table:    VoxelVertexTable
// Purpose:  The vertices of one sector mesh, in the layout uploaded to the
//           GPU: SECTOR_VERTEX_COUNT_PER_QUAD consecutive rows per quad.
// Key:      row number
// Order:    the order of the quads they were generated from
// Lifetime: staging; emptied and refilled by mesh_build_sector_vertices for
//           each sector; room for the most a sector can have set up by
//           voxel_vertex_table_init from the renderer's arena
// ----------------------------------------------------------------------------
typedef struct VoxelVertexTable
{
    // Number of vertices stored.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Packed vertices, in GPU layout.
    VoxelVertex *vertex;
} VoxelVertexTable;

// ----------------------------------------------------------------------------
// Table:    ModelVertexTable
// Purpose:  The vertices of one loaded model, in the layout uploaded to the
//           GPU: three consecutive rows per triangle.
// Key:      row number
// Order:    the order of the faces in the model file
// Lifetime: staging; set up by model_vertex_table_init; emptied and refilled by
//           mesh_load_model and mesh_build_voxel_design
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: mesh_build_sector_quads
// Purpose:  Collects the visible block faces of one sector. A face is
//           visible when its bit is set in the cell's direction mask; its
//           appearance is found by joining the cell's block type with
//           BLOCK_FACE_TYPE.
// Params:   world        - world to mesh
//           sector_index - sector to mesh, 0 <= index < WORLD_AREA_IN_SECTORS
//           quad         - receives the faces; emptied first
// Returns:  nothing
// Reads:    world.cell.block_type, world.cell.direction_mask,
//           BLOCK_FACE_TYPE
// Writes:   quad
// ----------------------------------------------------------------------------
void mesh_build_sector_quads(const World *world,
                             s32 sector_index,
                             SectorQuadTable *quad);

// ----------------------------------------------------------------------------
// Function: mesh_build_block_quads
// Purpose:  Fills a quad table with the six faces of one block standing alone at
//           the origin, for drawing a block that is not part of the world.
// Params:   block_type - block to build; must not be BLOCK_TYPE_NONE
//           quad       - receives the block's faces; emptied first
// Returns:  nothing
// Reads:    BLOCK_FACE_TYPE
// Writes:   quad
// ----------------------------------------------------------------------------
void mesh_build_block_quads(BlockType block_type,
                            SectorQuadTable *quad);

// ----------------------------------------------------------------------------
// Constants: skyline mesh
// Purpose:   Size of the skyline's mesh.
// ----------------------------------------------------------------------------
// Sides drawn of each box of the skyline: all but the bottom, which is never seen
// from above.
#define MESH_SKYLINE_FACES_PER_BOX (FACE_COUNT_PER_VOXEL - 1)
// Vertices of the whole skyline.
#define MESH_SKYLINE_VERTEX_COUNT \
    (SKYLINE_BOX_COUNT * MESH_SKYLINE_FACES_PER_BOX * SECTOR_VERTEX_COUNT_PER_QUAD)

// ----------------------------------------------------------------------------
// Function: mesh_build_skyline
// Purpose:  Builds the mesh of the skyline: every box of it, as triangles in world
//           space, counter-clockwise as seen from outside.
// Params:   vertex - receives MESH_SKYLINE_VERTEX_COUNT vertices
// Returns:  nothing
// Reads:    skyline_get_box, VOXEL_VERTEX_TABLE, DIRECTION_NORMAL
// Writes:   vertex
// ----------------------------------------------------------------------------
void mesh_build_skyline(SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT]);

// ----------------------------------------------------------------------------
// Constants: cloud texture
// Purpose:   Size of the texture of the clouds.
// ----------------------------------------------------------------------------
// Edge length of the cloud texture, in texels. It tiles in both directions.
#define MESH_CLOUD_TEXTURE_SIZE 256

// ----------------------------------------------------------------------------
// Function: mesh_build_cloud_texels
// Purpose:  Builds the texture of the clouds: a gray field of soft billows at
//           several sizes that tiles seamlessly, white where the clouds are
//           thickest and lit and dark where they are thin and shadowed. The sky
//           tints it with the daylight. The same every time.
// Params:   texels - receives MESH_CLOUD_TEXTURE_SIZE by MESH_CLOUD_TEXTURE_SIZE
//                    texels of red, green, blue and opacity, rows in order
// Returns:  nothing
// Reads:    arguments only
// Writes:   texels
// ----------------------------------------------------------------------------
void mesh_build_cloud_texels(u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * 4]);

// ----------------------------------------------------------------------------
// Function: mesh_build_sector_vertices
// Purpose:  Expands the faces of a sector into packed triangle vertices.
// Params:   quad   - faces of the sector
//           vertex - receives the vertices; emptied first
// Returns:  nothing
// Reads:    quad, VOXEL_VERTEX_TABLE, VOXEL_VERTEX_INDEX_TABLE
// Writes:   vertex
// ----------------------------------------------------------------------------
void mesh_build_sector_vertices(const SectorQuadTable *quad,
                                VoxelVertexTable *vertex);

// ----------------------------------------------------------------------------
// Function: mesh_encode_face_texture_index
// Purpose:  Converts a face type to the value stored in a voxel vertex: the
//           layer of the face's texture in the block texture array, plus
//           one. FACE_TYPE_NONE has no texture, so the face types after it
//           move down by one layer.
// Params:   face_type - face type to encode; must not be FACE_TYPE_NONE
// Returns:  The texture layer of the face type plus one.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
u32 mesh_encode_face_texture_index(FaceType face_type);

// ----------------------------------------------------------------------------
// Function: mesh_load_model
// Purpose:  Loads a triangulated Wavefront OBJ file whose faces reference a
//           position, a texture coordinate and a normal per corner.
// Params:   path   - path of the file to load
//           vertex - receives the model's vertices; emptied first
// Returns:  true when the file could be read.
// Reads:    the file at path
// Writes:   vertex
// Notes:    Lines that are not "v", "vn", "vt" or complete "f" records are
//           skipped, as are faces that reference elements the file has not
//           defined.
// ----------------------------------------------------------------------------
int mesh_load_model(const char *path,
                    ModelVertexTable *vertex);

// ----------------------------------------------------------------------------
// Constants: voxel design texture
// Purpose:   Size of the texture a voxel design is drawn with: one column per color
//            of the design and one row per Direction, each texel the color as a
//            face looking that way shows it (DESIGN_FACE_SHADE).
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: mesh_build_voxel_design
// Purpose:  Builds the model of a voxel design: a square face, one pixel of the
//           block grid to a side, for every side of a filled voxel that faces an
//           empty one. Sides against the wearer's head are hidden by it and left
//           out. Positions are in cells from the point the design stands on, and
//           each face samples the texel of its color and direction in the texture
//           mesh_build_voxel_design_texels fills.
// Params:   design - design to build
//           vertex - receives the vertices, three per triangle; emptied first
// Returns:  nothing
// Reads:    design, DIRECTION_NORMAL, DESIGN_HEAD_BOX
// Writes:   vertex
// ----------------------------------------------------------------------------
void mesh_build_voxel_design(const VoxelDesign *design,
                             ModelVertexTable *vertex);

// ----------------------------------------------------------------------------
// Function: mesh_build_design_face
// Purpose:  Builds one side of one voxel of a design: a square a pixel of the block
//           grid to a side, as two triangles that wind counterclockwise seen from
//           outside, all sampling one texel.
// Params:   x         - voxel coordinate along X
//           y         - voxel coordinate along Y
//           z         - voxel coordinate along Z
//           direction - the side
//           lift      - distance to move the square out along the side's normal, in
//                       pixels; 0 for a side of the design itself
//           column    - column of the texel in the design texture
//           row       - row of the texel in the design texture
//           vertex    - receives SECTOR_VERTEX_COUNT_PER_QUAD vertices
// Returns:  nothing
// Reads:    DIRECTION_NORMAL
// Writes:   vertex
// ----------------------------------------------------------------------------
void mesh_build_design_face(s32 x,
                            s32 y,
                            s32 z,
                            s32 direction,
                            f32 lift,
                            s32 column,
                            s32 row,
                            ModelVertex *vertex);

// ----------------------------------------------------------------------------
// Function: mesh_build_voxel_design_texels
// Purpose:  Fills the texture a voxel design is drawn with, and the editor's
//           highlight colors in MESH_DESIGN_HIGHLIGHT_COLUMN.
// Params:   design - design whose colors are used
//           texels - receives MESH_DESIGN_TEXTURE_WIDTH by MESH_DESIGN_TEXTURE_HEIGHT
//                    texels of red, green, blue and opacity, the top row first
// Returns:  nothing
// Reads:    design.color, design.color_count, DESIGN_FACE_SHADE
// Writes:   texels
// ----------------------------------------------------------------------------
void mesh_build_voxel_design_texels(const VoxelDesign *design,
                                    u8 *texels);

// ----------------------------------------------------------------------------
// Constants: mesh capacities
// Purpose:   The room the meshing tables are given when the renderer starts.
// ----------------------------------------------------------------------------
// Most visible faces one sector can have: three a cell, which only a checkerboard of
// blocks reaches, so no sector ever has more.
#define MESH_SECTOR_QUAD_CAPACITY (SECTOR_VOLUME_IN_CELLS * 3)
// Most vertices one model or voxel design is drawn with.
#define MESH_MODEL_VERTEX_CAPACITY 262144
// Most positions, normals or texture coordinates one model file holds.
#define MESH_MODEL_SOURCE_CAPACITY 65536

// ----------------------------------------------------------------------------
// Function: sector_quad_table_init
// Purpose:  Sets up an empty quad table with room for a number of faces, taken
//           from an arena.
// Params:   table    - table to set up
//           arena    - arena to take the columns from
//           capacity - most faces the table holds
// Returns:  nothing
// Reads:    nothing
// Writes:   table; arena.used
// ----------------------------------------------------------------------------
void sector_quad_table_init(SectorQuadTable *table,
                            MemoryArena *arena,
                            s32 capacity);

// ----------------------------------------------------------------------------
// Function: voxel_vertex_table_init
// Purpose:  Sets up an empty voxel vertex table with room for a number of
//           vertices, taken from an arena.
// Params:   table    - table to set up
//           arena    - arena to take the column from
//           capacity - most vertices the table holds
// Returns:  nothing
// Reads:    nothing
// Writes:   table; arena.used
// ----------------------------------------------------------------------------
void voxel_vertex_table_init(VoxelVertexTable *table,
                             MemoryArena *arena,
                             s32 capacity);

// ----------------------------------------------------------------------------
// Function: model_vertex_table_init
// Purpose:  Sets up an empty model vertex table with room for a number of
//           vertices, and the scratch that model files are read into, taken from
//           an arena.
// Params:   table           - table to set up
//           arena           - arena to take the columns from
//           capacity        - most vertices the table holds
//           source_capacity - most positions, normals or texture coordinates of
//                             one model file
// Returns:  nothing
// Reads:    nothing
// Writes:   table; arena.used
// ----------------------------------------------------------------------------
void model_vertex_table_init(ModelVertexTable *table,
                             MemoryArena *arena,
                             s32 capacity,
                             s32 source_capacity);

#endif
