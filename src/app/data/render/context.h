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
//          with the transfer buffer used to upload them. Both grow when the
//          data no longer fits.
// ----------------------------------------------------------------------------
typedef struct DynamicGpuBuffer
{
    SDL_GPUBuffer *buffer;              // Buffer bound for drawing; NULL until first used.
    SDL_GPUTransferBuffer *transfer;    // Staging buffer the data is copied through; NULL until first used.
    size_t capacity;                    // Size of both buffers, in bytes.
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
    SDL_GPUBuffer *buffer[WORLD_AREA_IN_SECTORS];   // Vertex buffer of the sector; NULL when the sector has no visible faces.
    u32 vertex_count[WORLD_AREA_IN_SECTORS];        // Number of vertices in the buffer.
} SectorGpuTable;

// ----------------------------------------------------------------------------
// Table:    ModelGpuTable
// Purpose:  The uploaded actor model of every nation.
// Key:      nation type, implicit: the row number
// Order:    by nation type; the table always has NATION_TYPE_COUNT rows
// Lifetime: filled by render_init; read every frame; buffers released by
//           render_quit
// ----------------------------------------------------------------------------
typedef struct ModelGpuTable
{
    s32 texture_layer[NATION_TYPE_COUNT];           // Layer of the nation's texture in the actor texture array.
    SDL_GPUBuffer *buffer[NATION_TYPE_COUNT];       // Vertex buffer of the nation's model.
    u32 vertex_count[NATION_TYPE_COUNT];            // Number of vertices in the buffer.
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
    s32 row_count;                                                  // Number of text objects alive.
    TTF_Text *ttf_text[SCREEN_LABEL_CAPACITY];                      // SDL_ttf text object of the label.
    char text[SCREEN_LABEL_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];   // Text the object was last laid out with.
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
    s32 row_count;                  // Number of rows stored.
    s32 row_capacity;               // Number of rows the columns can hold.
    u32 *index_count;               // Number of indices the batch draws.
    u32 *first_index;               // Position of the batch's first index in the text index buffer.
    s32 *vertex_offset;             // Value added to each index: the batch's first vertex.
    SDL_GPUTexture **texture;       // Glyph atlas texture the batch samples; owned by SDL_ttf.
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
    s32 row_count;                  // Number of vertices stored.
    s32 row_capacity;               // Number of vertices the column can hold.
    TextVertex *vertex;             // Vertices, in GPU layout.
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
    s32 row_count;                  // Number of indices stored.
    s32 row_capacity;               // Number of indices the column can hold.
    u32 *index;                     // Vertex indices, relative to their batch's vertex_offset.
} TextIndexTable;

// ----------------------------------------------------------------------------
// State:   DebugContext
// Purpose: GPU resources of the debug overlay.
// ----------------------------------------------------------------------------
typedef struct DebugContext
{
    DynamicGpuBuffer vertex_buffer; // The overlay's line vertices, uploaded every frame.
    u32 vertex_count;               // Number of vertices uploaded this frame.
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
    SDL_GPUBuffer *buffer[BLOCK_TYPE_COUNT];    // The cube, or NULL.
    u32 vertex_count[BLOCK_TYPE_COUNT];         // Number of vertices in the buffer.
} BlockGpuTable;

// ----------------------------------------------------------------------------
// State:   VoxelContext
// Purpose: GPU resources of the voxel world.
// ----------------------------------------------------------------------------
typedef struct VoxelContext
{
    SDL_GPUTexture *texture;        // Texture array with one layer per face type that has a texture.
    SectorGpuTable sector;          // The uploaded sector meshes.
    BlockGpuTable block;            // One uploaded cube per block type.
    SectorQuadTable quad;           // Staging: visible faces of the sector being meshed.
    VoxelVertexTable vertex;        // Staging: vertices of the sector being meshed.
} VoxelContext;

// ----------------------------------------------------------------------------
// State:   ModelContext
// Purpose: GPU resources of the actor and item models.
// ----------------------------------------------------------------------------
typedef struct ModelContext
{
    SDL_GPUTexture *texture;        // Texture array with one layer per nation.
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
    ModelVertexTable vertex;        // Staging: vertices of the model being loaded.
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
//           render_update; buffers released when rebuilt and by render_quit
// ----------------------------------------------------------------------------
typedef struct DesignGpuTable
{
    // Vertex buffer of the nation's design, or NULL when it has no voxels.
    SDL_GPUBuffer *buffer[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    // Number of vertices in the buffer.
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
// Lifetime: emptied and refilled every frame; keeps its storage between
//           frames; released by render_quit
// ----------------------------------------------------------------------------
typedef struct UiVertexTable
{
    s32 row_count;                  // Number of vertices this frame.
    s32 row_capacity;               // Number of vertices the column can hold.
    UiVertex *vertex;               // Panel corners, in GPU layout.
} UiVertexTable;

// ----------------------------------------------------------------------------
// State:   UiContext
// Purpose: GPU resources of the screen panels.
// ----------------------------------------------------------------------------
typedef struct UiContext
{
    DynamicGpuBuffer vertex_buffer; // This frame's panel vertices.
    UiVertexTable vertex;           // Staging: this frame's panel vertices.
} UiContext;

// ----------------------------------------------------------------------------
// State:   TextContext
// Purpose: GPU and SDL_ttf resources of the screen text.
// ----------------------------------------------------------------------------
typedef struct TextContext
{
    DynamicGpuBuffer vertex_buffer; // This frame's text vertices.
    DynamicGpuBuffer index_buffer;  // This frame's text indices.
    TTF_Font *font;                 // Font of the heads-up display.
    TTF_TextEngine *engine;         // SDL_ttf engine that lays text out for the GPU.
    TextCacheTable cache;           // Text objects kept between frames.
    DrawBatchTable batch;           // Staging: this frame's draw calls.
    TextVertexTable vertex;         // Staging: this frame's vertices.
    TextIndexTable index;           // Staging: this frame's indices.
} TextContext;

#endif
