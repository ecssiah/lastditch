// ============================================================================
// File:    src/app/data/render/context.h
// Layer:   app
// Purpose: Tables and state that hold the renderer's GPU resources, grouped
//          by what they draw: the debug overlay, the voxel world, the actor
//          models and the screen text.
// ============================================================================

#ifndef APP_DATA_RENDER_CONTEXT_H
#define APP_DATA_RENDER_CONTEXT_H

#include <SDL3/SDL_gpu.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "app/data/constants.h"
#include "app/data/design.h"
#include "app/data/item.h"
#include "app/data/render/sector.h"
#include "app/data/render/vertex.h"
#include "app/screen.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// State:   DynamicGpuBuffer
// Purpose: A GPU buffer whose contents are replaced every frame, together
//          with the transfer buffer used to upload them. Both are created once,
//          at render_init, with room for the most the frame can hold.
// ----------------------------------------------------------------------------
typedef struct DynamicGpuBuffer
{
    // Buffer bound for drawing.
    SDL_GPUBuffer *buffer;
    // Staging buffer the data is copied through.
    SDL_GPUTransferBuffer *transfer;
    // Size of both buffers, in bytes.
    size_t capacity;
} DynamicGpuBuffer;

// ----------------------------------------------------------------------------
// Table:    SectorGpuTable
// Purpose:  The uploaded mesh of every sector of the world.
// Key:      sector index, implicit: the row number
// Order:    by sector index; the table always has WORLD_AREA_IN_SECTORS rows
// Lifetime: filled by render_init; read every frame; buffers released by
//           render_quit
// ----------------------------------------------------------------------------
typedef struct SectorGpuTable
{
    // Vertex buffer of the sector; NULL while the sector has never had a visible face.
    SDL_GPUBuffer *buffer[WORLD_AREA_IN_SECTORS];
    // Size of the buffer, in bytes: room to spare, so that it is rebuilt in place.
    u32 capacity[WORLD_AREA_IN_SECTORS];
    // Number of vertices in the buffer.
    u32 vertex_count[WORLD_AREA_IN_SECTORS];
} SectorGpuTable;

// ----------------------------------------------------------------------------
// Table:    ModelGpuTable
// Purpose:  The uploaded actor model of every look: each nation's, then the
//           raiders'.
// Key:      look, implicit: the row number, a NationType or NATION_TYPE_NONE
// Order:    by nation type, then the raiders; the table always has
//           ACTOR_LOOK_COUNT rows
// Lifetime: filled by render_init; read every frame; buffers released by
//           render_quit
// ----------------------------------------------------------------------------
typedef struct ModelGpuTable
{
    // Layer of the look's texture in the actor texture array.
    s32 texture_layer[ACTOR_LOOK_COUNT];
    // Vertex buffer of the look's model.
    SDL_GPUBuffer *buffer[ACTOR_LOOK_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[ACTOR_LOOK_COUNT];
} ModelGpuTable;

// ----------------------------------------------------------------------------
// Table:    ItemModelGpuTable
// Purpose:  The uploaded model of every type of item.
// Key:      item type, implicit: the row number
// Order:    by item type; the table always has ITEM_TYPE_COUNT rows
// Lifetime: filled by render_init; read every frame; buffers released by
//           render_quit
// ----------------------------------------------------------------------------
typedef struct ItemModelGpuTable
{
    // Vertex buffer of the item's model.
    SDL_GPUBuffer *buffer[ITEM_TYPE_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[ITEM_TYPE_COUNT];
} ItemModelGpuTable;

// ----------------------------------------------------------------------------
// Table:    TextCacheTable
// Purpose:  One SDL_ttf text object per screen label, kept between frames
//           so that a label is only laid out again when its text changes.
// Key:      label row, implicit: the row number matches ScreenLabelTable
// Order:    by label row
// Lifetime: rows are created and destroyed by the renderer each frame to
//           match the number of labels; emptied by render_quit
// ----------------------------------------------------------------------------
typedef struct TextCacheTable
{
    // Number of text objects alive.
    s32 row_count;
    // SDL_ttf text object of the label.
    TTF_Text *ttf_text[SCREEN_LABEL_CAPACITY];
    // Text the object was last laid out with.
    char text[SCREEN_LABEL_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];
} TextCacheTable;

// ----------------------------------------------------------------------------
// Table:    DrawBatchTable
// Purpose:  The indexed draw calls needed to draw this frame's text: one
//           row per run of glyphs that share an atlas texture.
// Key:      row number
// Order:    drawing order
// Lifetime: staging; emptied and refilled every frame
// ----------------------------------------------------------------------------
typedef struct DrawBatchTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // Number of indices the batch draws.
    u32 *index_count;
    // Position of the batch's first index in the text index buffer.
    u32 *first_index;
    // Value added to each index: the batch's first vertex.
    s32 *vertex_offset;
    // Glyph atlas texture the batch samples; owned by SDL_ttf.
    SDL_GPUTexture **texture;
} DrawBatchTable;

// ----------------------------------------------------------------------------
// Table:    TextVertexTable
// Purpose:  The vertices of this frame's text, in the layout uploaded to
//           the GPU.
// Key:      row number
// Order:    by label, then by glyph
// Lifetime: staging; emptied and refilled every frame
// ----------------------------------------------------------------------------
typedef struct TextVertexTable
{
    // Number of vertices stored.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Vertices, in GPU layout.
    TextVertex *vertex;
} TextVertexTable;

// ----------------------------------------------------------------------------
// Table:    TextIndexTable
// Purpose:  The triangle indices of this frame's text, in the layout
//           uploaded to the GPU.
// Key:      row number
// Order:    by label, then by glyph
// Lifetime: staging; emptied and refilled every frame
// ----------------------------------------------------------------------------
typedef struct TextIndexTable
{
    // Number of indices stored.
    s32 row_count;
    // Number of indices the column can hold.
    s32 row_capacity;
    // Vertex indices, relative to their batch's vertex_offset.
    u32 *index;
} TextIndexTable;

// ----------------------------------------------------------------------------
// State:   DebugContext
// Purpose: GPU resources of the debug overlay.
// ----------------------------------------------------------------------------
typedef struct DebugContext
{
    // The overlay's line vertices, uploaded every frame.
    DynamicGpuBuffer vertex_buffer;
    // Number of vertices uploaded this frame.
    u32 vertex_count;
} DebugContext;

// ----------------------------------------------------------------------------
// Table:    BlockGpuTable
// Purpose:  One uploaded cube per block type, for drawing a block that is not
//           part of the world, such as one an actor holds.
// Key:      block type, implicit: the row number
// Order:    by block type; BLOCK_TYPE_NONE has no buffer
// Lifetime: filled by render_init; read every frame; buffers released by
//           render_quit
// ----------------------------------------------------------------------------
typedef struct BlockGpuTable
{
    // The cube, or NULL.
    SDL_GPUBuffer *buffer[BLOCK_TYPE_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[BLOCK_TYPE_COUNT];
} BlockGpuTable;

// ----------------------------------------------------------------------------
// State:   VoxelContext
// Purpose: GPU resources of the voxel world.
// ----------------------------------------------------------------------------
typedef struct VoxelContext
{
    // Texture array with one layer per face type that has a texture.
    SDL_GPUTexture *texture;
    // The uploaded sector meshes.
    SectorGpuTable sector;
    // One uploaded cube per block type.
    BlockGpuTable block;
    // Staging: visible faces of the sector being meshed.
    SectorQuadTable quad;
    // Staging: vertices of the sector being meshed.
    VoxelVertexTable vertex;
} VoxelContext;

// ----------------------------------------------------------------------------
// State:   SkylineContext
// Purpose: GPU resources of the skyline: one static mesh of all its boxes, in
//          world space, drawn with one call.
// ----------------------------------------------------------------------------
typedef struct SkylineContext
{
    // Vertex buffer of the skyline.
    SDL_GPUBuffer *buffer;
    // Number of vertices in the buffer.
    u32 vertex_count;
} SkylineContext;

// ----------------------------------------------------------------------------
// State:   SkyContext
// Purpose: GPU resources of the sky: the triangle that covers the screen and the
//          texture of the clouds.
// ----------------------------------------------------------------------------
typedef struct SkyContext
{
    // Vertex buffer of the triangle.
    SDL_GPUBuffer *buffer;
    // Texture array with the one layer of the clouds.
    SDL_GPUTexture *cloud_texture;
} SkyContext;

// ----------------------------------------------------------------------------
// State:   ModelContext
// Purpose: GPU resources of the actor and item models.
// ----------------------------------------------------------------------------
typedef struct ModelContext
{
    // Texture array with one layer per nation.
    SDL_GPUTexture *texture;
    // The uploaded actor models.
    ModelGpuTable model;
    // Texture array with the layers item_get_texture_layer names.
    SDL_GPUTexture *item_texture;
    // The uploaded item models.
    ItemModelGpuTable item_model;
    // Texture array with the one layer of the ladder.
    SDL_GPUTexture *ladder_texture;
    // Vertex buffer of one cell of ladder.
    SDL_GPUBuffer *ladder_buffer;
    // Number of vertices in the buffer.
    u32 ladder_vertex_count;
    // Texture array with the one layer of the trader.
    SDL_GPUTexture *trader_texture;
    // Texture array with the one layer of the ship.
    SDL_GPUTexture *ship_texture;
    // Vertex buffer of the ship.
    SDL_GPUBuffer *ship_buffer;
    // Number of vertices in the buffer.
    u32 ship_vertex_count;
    // Texture array with the one layer of the raiders' hoverbike.
    SDL_GPUTexture *hoverbike_texture;
    // Vertex buffer of the hoverbike.
    SDL_GPUBuffer *hoverbike_buffer;
    // Number of vertices in the buffer.
    u32 hoverbike_vertex_count;
    // Staging: vertices of the model being loaded.
    ModelVertexTable vertex;
} ModelContext;

// ----------------------------------------------------------------------------
// Constants: design rendering limits
// Purpose:   Fixed sizes of the design context's staging.
// ----------------------------------------------------------------------------
// Most guide line vertices the editor's view draws: the edges of the volume.
#define DESIGN_LINE_VERTEX_CAPACITY 32
// Vertices of the highlighted side of the voxel pointed at: one square.
#define DESIGN_FACE_VERTEX_COUNT 6
// Layer of the design texture array that the editor's copy is drawn with: the one
// after every nation's voxel designs, which have layer slot * NATION_TYPE_COUNT +
// nation.
#define DESIGN_EDITOR_TEXTURE_LAYER (DESIGN_VOXEL_SLOT_COUNT * NATION_TYPE_COUNT)

// ----------------------------------------------------------------------------
// Table:    DesignGpuTable
// Purpose:  The uploaded voxel designs of each nation: its crown and class hats.
// Key:      (voxel slot of the target, nation type), implicit
// Order:    by slot, then nation type; every pair has a row
// Lifetime: filled when a culture's revision differs from the shown one, by
//           render_update; each buffer is refilled in place while the design fits
//           it, and released by render_quit
// ----------------------------------------------------------------------------
typedef struct DesignGpuTable
{
    // Vertex buffer of the nation's design, or NULL while it has never had voxels.
    SDL_GPUBuffer *buffer[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    // Size of the buffer, in bytes.
    u32 capacity[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    // Number of vertices in the buffer; 0 when the design has no voxels.
    u32 vertex_count[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
} DesignGpuTable;

// ----------------------------------------------------------------------------
// State:   DesignContext
// Purpose: GPU resources of the tribes' designs and of the design editor: the
//          crowns' models and colors, the canvas of a pattern being painted, and
//          the editor's view of a voxel design. Each resource remembers the
//          revision it shows, so it is rebuilt only when that changes.
// ----------------------------------------------------------------------------
typedef struct DesignContext
{
    // Texture array of the voxel designs' colors (mesh_build_voxel_design_texels):
    // one layer per voxel design of each nation, then DESIGN_EDITOR_TEXTURE_LAYER.
    SDL_GPUTexture *texture;
    // The uploaded voxel designs.
    DesignGpuTable voxel;
    // Revision of each culture design shown; keyed by DesignTarget, then
    // NationType. 0 before anything is shown.
    s32 revision[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];
    // Vertex buffer of the editor's copy of a voxel design, or NULL.
    SDL_GPUBuffer *editor_buffer;
    // Size of the buffer, in bytes.
    u32 editor_capacity;
    // Number of vertices in the buffer.
    u32 editor_vertex_count;
    // Editor revision the buffer shows.
    s32 editor_revision;
    // The canvas of the pattern being painted, as it is to be seen: a plain 2D
    // texture, which the text pipeline draws.
    SDL_GPUTexture *canvas_texture;
    // Editor view revision the canvas shows.
    s32 canvas_revision;
    // The editor view's guide lines, uploaded every frame the view is drawn.
    DynamicGpuBuffer line_buffer;
    // Number of guide line vertices this frame.
    u32 line_vertex_count;
    // Staging: this frame's guide line vertices.
    DebugVertex line_vertex[DESIGN_LINE_VERTEX_CAPACITY];
    // The highlighted side of the voxel pointed at, uploaded every frame the view
    // is drawn.
    DynamicGpuBuffer face_buffer;
    // Number of highlight vertices this frame: 0 or DESIGN_FACE_VERTEX_COUNT.
    u32 face_vertex_count;
    // Staging: this frame's highlight vertices.
    ModelVertex face_vertex[DESIGN_FACE_VERTEX_COUNT];
} DesignContext;

// ----------------------------------------------------------------------------
// Table:    UiVertexTable
// Purpose:  The vertices of this frame's screen panels, six per panel.
// Key:      row number
// Order:    the order of the panels, which is their drawing order
// Lifetime: storage taken from the renderer's arena by render_init; emptied and
//           refilled every frame
// ----------------------------------------------------------------------------
typedef struct UiVertexTable
{
    // Number of vertices this frame.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Panel corners, in GPU layout.
    UiVertex *vertex;
} UiVertexTable;

// ----------------------------------------------------------------------------
// State:   UiContext
// Purpose: GPU resources of the screen panels.
// ----------------------------------------------------------------------------
typedef struct UiContext
{
    // This frame's panel vertices.
    DynamicGpuBuffer vertex_buffer;
    // Staging: this frame's panel vertices.
    UiVertexTable vertex;
} UiContext;

// ----------------------------------------------------------------------------
// State:   TextContext
// Purpose: GPU and SDL_ttf resources of the screen text.
// ----------------------------------------------------------------------------
typedef struct TextContext
{
    // This frame's text vertices.
    DynamicGpuBuffer vertex_buffer;
    // This frame's text indices.
    DynamicGpuBuffer index_buffer;
    // Font of the heads-up display.
    TTF_Font *font;
    // SDL_ttf engine that lays text out for the GPU.
    TTF_TextEngine *engine;
    // Text objects kept between frames.
    TextCacheTable cache;
    // Staging: this frame's draw calls.
    DrawBatchTable batch;
    // Staging: this frame's vertices.
    TextVertexTable vertex;
    // Staging: this frame's indices.
    TextIndexTable index;
} TextContext;

#endif
