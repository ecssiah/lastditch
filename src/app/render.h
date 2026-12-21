// ============================================================================
// File:    src/app/render.h
// Layer:   app
// Purpose: The renderer: owns the GPU device and every GPU resource, held in tables
//          grouped by what they draw, and draws the debug overlay, the voxel world, the
//          actors and the heads-up display each frame.
// ============================================================================

#ifndef APP_RENDER_H
#define APP_RENDER_H

#include <SDL3/SDL_gpu.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "app/block.h"
#include "app/constants.h"
#include "app/control.h"
#include "app/culture.h"
#include "app/debug.h"
#include "app/design.h"
#include "app/editor.h"
#include "app/item.h"
#include "app/menu.h"
#include "app/mesh.h"
#include "app/nation.h"
#include "app/population.h"
#include "app/screen.h"
#include "app/world.h"

#include "core/color.h"
#include "core/memory.h"
#include "core/types.h"

#include "platform/platform.h"

// A GPU buffer whose contents are replaced every frame, together with the transfer buffer used to
// upload them. Both are created once, at render_init, with room for the most a frame can hold.
typedef struct DynamicGpuBuffer
{
    // Buffer bound for drawing.
    SDL_GPUBuffer *buffer;
    // Staging buffer the data is copied through.
    SDL_GPUTransferBuffer *transfer;
    // Size of both buffers, in bytes.
    size_t capacity;
} DynamicGpuBuffer;

// The uploaded mesh of every sector of the world. The key is the sector index, which is the row
// number, and the table always has WORLD_AREA_IN_SECTORS rows. Filled by render_init, read every
// frame, and released by render_quit.
typedef struct SectorGpuTable
{
    // Vertex buffer of the sector; NULL while the sector has never had a visible face.
    SDL_GPUBuffer *buffer[WORLD_AREA_IN_SECTORS];
    // Size of the buffer, in bytes: room to spare, so that it is rebuilt in place.
    u32 capacity[WORLD_AREA_IN_SECTORS];
    // Number of vertices in the buffer.
    u32 vertex_count[WORLD_AREA_IN_SECTORS];
} SectorGpuTable;

// The uploaded actor model of every look and body: each nation's men, women, boys and girls, then
// the raiders'. The row is look * ACTOR_BODY_COUNT + body, where the look is a NationType or
// NATION_TYPE_NONE and the bodies of a look are in ActorBody order. The table always has
// ACTOR_MODEL_COUNT rows. Filled by render_init, read every frame, and released by render_quit.
typedef struct ModelGpuTable
{
    // Layer of the look's texture in the actor texture array.
    s32 texture_layer[ACTOR_MODEL_COUNT];
    // Vertex buffer of the look's model.
    SDL_GPUBuffer *buffer[ACTOR_MODEL_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[ACTOR_MODEL_COUNT];
} ModelGpuTable;

// The uploaded model of every type of item. The row is the item type and the table always has
// ITEM_TYPE_COUNT rows. Filled by render_init, read every frame, and released by render_quit.
typedef struct ItemModelGpuTable
{
    // Vertex buffer of the item's model.
    SDL_GPUBuffer *buffer[ITEM_TYPE_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[ITEM_TYPE_COUNT];
} ItemModelGpuTable;

// One SDL_ttf text object per screen label, kept between frames so that a label is only laid out
// again when its text changed. The row matches the row of ScreenLabelTable. Rows are created and
// destroyed by the renderer each frame to match the number of labels, and emptied by render_quit.
typedef struct TextCacheTable
{
    // Number of text objects alive.
    s32 row_count;
    // SDL_ttf text object of the label.
    TTF_Text *ttf_text[SCREEN_LABEL_CAPACITY];
    // Text the object was last laid out with.
    char text[SCREEN_LABEL_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];
    // Non-zero when the object was last laid out in the large font.
    u8 is_large[SCREEN_LABEL_CAPACITY];
} TextCacheTable;

// The indexed draw calls needed to draw this frame's text: one row per run of glyphs that share an
// atlas texture, in drawing order. Staging, emptied and refilled every frame.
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

// The vertices of this frame's text, in the layout uploaded to the GPU, ordered by label and then
// glyph. Staging, emptied and refilled every frame.
typedef struct TextVertexTable
{
    // Number of vertices stored.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Vertices, in GPU layout.
    TextVertex *vertex;
} TextVertexTable;

// The triangle indices of this frame's text, in the layout uploaded to the GPU, ordered by label
// and then glyph. Staging, emptied and refilled every frame.
typedef struct TextIndexTable
{
    // Number of indices stored.
    s32 row_count;
    // Number of indices the column can hold.
    s32 row_capacity;
    // Vertex indices, relative to their batch's vertex_offset.
    u32 *index;
} TextIndexTable;

// GPU resources of the debug overlay.
typedef struct DebugContext
{
    // The overlay's line vertices, uploaded every frame.
    DynamicGpuBuffer vertex_buffer;
    // Number of vertices uploaded this frame.
    u32 vertex_count;
} DebugContext;

// One uploaded cube per block type, for drawing a block that is not part of the world, such as one
// an actor holds. The row is the block type; BLOCK_TYPE_NONE has no buffer. Filled by render_init,
// read every frame, and released by render_quit.
typedef struct BlockGpuTable
{
    // The cube, or NULL.
    SDL_GPUBuffer *buffer[BLOCK_TYPE_COUNT];
    // Number of vertices in the buffer.
    u32 vertex_count[BLOCK_TYPE_COUNT];
} BlockGpuTable;

// GPU resources of the voxel world.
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

// GPU resources of the skyline: one static mesh of all its boxes, in world space, drawn with one
// call.
typedef struct SkylineContext
{
    // Vertex buffer of the skyline.
    SDL_GPUBuffer *buffer;
    // Number of vertices in the buffer.
    u32 vertex_count;
} SkylineContext;

// GPU resources of the sky: the triangle that covers the screen and the texture of the clouds.
typedef struct SkyContext
{
    // Vertex buffer of the triangle.
    SDL_GPUBuffer *buffer;
    // Texture array with the one layer of the clouds.
    SDL_GPUTexture *cloud_texture;
} SkyContext;

// GPU resources of the actor and item models.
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

// Fixed sizes of the design context's staging.
// Most guide line vertices the editor's view draws: the edges of the volume.
#define DESIGN_LINE_VERTEX_CAPACITY 32
// Vertices of the highlighted side of the voxel pointed at: one square.
#define DESIGN_FACE_VERTEX_COUNT 6
// Layer of the design texture array that the editor's copy is drawn with: the one
// after every nation's voxel designs, which have layer slot * NATION_TYPE_COUNT +
// nation.
#define DESIGN_EDITOR_TEXTURE_LAYER (DESIGN_VOXEL_SLOT_COUNT * NATION_TYPE_COUNT)

// The uploaded voxel designs of each nation: its crown and class hats. There is a row for every
// pair of voxel slot of the target and nation type, ordered by slot and then nation type. A row is
// filled by render_update when a culture's revision differs from the shown one; its buffer is
// refilled in place while the design fits it, and released by render_quit.
typedef struct DesignGpuTable
{
    // Vertex buffer of the nation's design, or NULL while it has never had voxels.
    SDL_GPUBuffer *buffer[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    // Size of the buffer, in bytes.
    u32 capacity[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    // Number of vertices in the buffer; 0 when the design has no voxels.
    u32 vertex_count[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
} DesignGpuTable;

// GPU resources of the tribes' designs and of the design editor: the crowns' models and colors, the
// canvas of a pattern being painted, and the editor's view of a voxel design. Each resource
// remembers the revision it shows, so it is rebuilt only when that changes.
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

// The vertices of this frame's screen panels, six per panel, in the order of the panels, which is
// their drawing order. Storage is taken from the renderer's arena by render_init, and the table is
// emptied and refilled every frame.
typedef struct UiVertexTable
{
    // Number of vertices this frame.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // Panel corners, in GPU layout.
    UiVertex *vertex;
} UiVertexTable;

// GPU resources of the screen panels.
typedef struct UiContext
{
    // This frame's panel vertices.
    DynamicGpuBuffer vertex_buffer;
    // Staging: this frame's panel vertices.
    UiVertexTable vertex;
} UiContext;

// GPU and SDL_ttf resources of the screen text.
typedef struct TextContext
{
    // This frame's text vertices.
    DynamicGpuBuffer vertex_buffer;

    // This frame's text indices.
    DynamicGpuBuffer index_buffer;

    // Font of the heads-up display.
    TTF_Font *font;

    // Large font of the heads-up display, for the main line of a screen.
    TTF_Font *large_font;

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

    // Each tribe's symbol, a 2D texture drawn by the same pipeline as the text;
    // keyed by NationType.
    SDL_GPUTexture *symbol_texture[NATION_TYPE_COUNT];
} TextContext;

// Fixed sizes of the renderer's reference tables.
// Rows of RENDER_VERTEX_ATTRIBUTE_TABLE.
#define RENDER_VERTEX_ATTRIBUTE_COUNT 15

// Key of RENDER_PIPELINE_TABLE and of the pipeline and sampler columns in Render. One pipeline
// exists per kind of geometry.
typedef enum RenderPipelineType
{
    // The clouded sky behind everything.
    RENDER_PIPELINE_SKY,
    // Debug overlay lines.
    RENDER_PIPELINE_DEBUG,
    // Voxel world.
    RENDER_PIPELINE_SECTOR,
    // The skyline around the tower.
    RENDER_PIPELINE_SKYLINE,
    // Actor models.
    RENDER_PIPELINE_MODEL,
    // Screen panels.
    RENDER_PIPELINE_UI,
    // Screen text.
    RENDER_PIPELINE_TEXT,
    // Number of pipelines.
    RENDER_PIPELINE_COUNT
} RenderPipelineType;

// Row type of RENDER_PIPELINE_TABLE: everything that distinguishes one graphics pipeline from
// another.
typedef struct RenderPipelineRecord
{
    // Base name of the shader pair: <name>.vert and <name>.frag.
    const char *shader_name;

    // How vertices are assembled into primitives.
    SDL_GPUPrimitiveType primitive_type;

    // Size of one vertex, in bytes.
    u32 vertex_pitch;

    // Whether the pipeline tests and writes depth.
    int depth_enabled;

    // Whether back faces are culled.
    int cull_enabled;

    // Whether output is alpha-blended onto the target.
    int blend_enabled;

    // Samplers used by the fragment shader: 0 or 1.
    u32 fragment_sampler_count;

    // Uniform buffers used by the vertex shader.
    u32 vertex_uniform_count;

    // Uniform buffers used by the fragment shader.
    u32 fragment_uniform_count;

    // Texture addressing of the pipeline's sampler, when it has one.
    SDL_GPUSamplerAddressMode address_mode;
} RenderPipelineRecord;

// Row type of RENDER_VERTEX_ATTRIBUTE_TABLE: one input of a pipeline's vertex shader and where it
// lies within a vertex.
typedef struct RenderVertexAttributeRecord
{
    // Pipeline the attribute belongs to.
    RenderPipelineType pipeline_type;
    // Shader input location.
    u32 location;
    // Data type of the attribute.
    SDL_GPUVertexElementFormat format;
    // Offset of the attribute within the vertex, in bytes.
    u32 offset;
} RenderVertexAttributeRecord;

extern const RenderPipelineRecord RENDER_PIPELINE_TABLE[RENDER_PIPELINE_COUNT];

extern const RenderVertexAttributeRecord
    RENDER_VERTEX_ATTRIBUTE_TABLE[RENDER_VERTEX_ATTRIBUTE_COUNT];

// Everything the renderer owns. The pipeline and sampler arrays form a table keyed by
// RenderPipelineType.
typedef struct Render
{
    // The one block the renderer's staging tables take their storage from.
    MemoryArena memory;

    // Staging buffer every mesh is uploaded through after render_init, made with
    // room for the largest a sector's mesh can be.
    SDL_GPUTransferBuffer *upload_transfer;

    // Size of upload_transfer, in bytes.
    u32 upload_capacity;

    // The debug overlay's geometry.
    Debug debug;

    // The heads-up display's labels.
    Screen screen;

    // Color the frame is cleared to: that of the haze far away.
    Color clear_color;

    // Daylight of the frame, from the world's clock.
    Daylight daylight;

    // Share of a simulation step, 0 to 1, that has passed since the last step began:
    // what moves is drawn that far from where the step found it to where it left it.
    f32 blend;

    // How far each cloud layer has drifted this frame, in texture repeats: the first
    // layer in 0 and 1, the second in 2 and 3.
    f32 cloud_drift[4];

    // Window drawn into; owned by Platform.
    SDL_Window *window;

    // The GPU device; NULL before render_init.
    SDL_GPUDevice *device;

    // Depth buffer matching the drawable size.
    SDL_GPUTexture *depth_texture;

    // Format of the depth buffer.
    SDL_GPUTextureFormat depth_format;

    // Shader formats the device accepts.
    SDL_GPUShaderFormat shader_format;

    // Width the depth buffer was created for, in pixels.
    u32 drawable_width;

    // Height the depth buffer was created for, in pixels.
    u32 drawable_height;

    // Graphics pipeline; keyed by RenderPipelineType.
    SDL_GPUGraphicsPipeline *pipeline[RENDER_PIPELINE_COUNT];

    // Sampler of the pipeline, or NULL; keyed by RenderPipelineType.
    SDL_GPUSampler *sampler[RENDER_PIPELINE_COUNT];

    // GPU resources of the debug overlay.
    DebugContext debug_context;

    // GPU resources of the voxel world.
    VoxelContext voxel_context;

    // GPU resources of the skyline.
    SkylineContext skyline_context;

    // GPU resources of the sky.
    SkyContext sky_context;

    // GPU resources of the actor models.
    ModelContext model_context;

    // GPU resources of the screen panels.
    UiContext ui_context;

    // GPU resources of the screen text.
    TextContext text_context;

    // GPU resources of the tribes' designs and of the design editor.
    DesignContext design_context;
} Render;

void render_init(Render *render,
                 const Platform *platform,
                 const Control *control,
                 const World *world);

void render_reload_designs(Render *render,
                           const Culture *culture);

void render_update(Render *render,
                   const Control *control,
                   const Menu *menu,
                   const Title *title,
                   const SaveList *saves,
                   World *world,
                   const Population *population,
                   const Culture *culture,
                   const Editor *editor,
                   const FastForward *fast_forward,
                   f32 blend);

void render_update_fast_forward(Render *render,
                                const FastForward *fast_forward,
                                const World *world);

void render_quit(Render *render);

#endif
