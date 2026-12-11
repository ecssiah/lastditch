// ============================================================================
// File:    src/app/render.h
// Layer:   app
// Purpose: The renderer: owns the GPU device and every GPU resource, and
//          draws the debug overlay, the voxel world, the actors and the
//          heads-up display each frame.
// ============================================================================

#ifndef APP_RENDER_H
#define APP_RENDER_H

#include <SDL3/SDL_gpu.h>

#include "app/control.h"
#include "app/culture.h"
#include "app/data/render/context.h"
#include "app/debug.h"
#include "app/editor.h"
#include "app/menu.h"
#include "app/population.h"
#include "app/screen.h"
#include "app/world.h"
#include "core/color.h"
#include "core/memory.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Constants: render limits
// Purpose:   Fixed sizes of the renderer's reference tables.
// ----------------------------------------------------------------------------
// Rows of RENDER_VERTEX_ATTRIBUTE_TABLE.
#define RENDER_VERTEX_ATTRIBUTE_COUNT 15

// ----------------------------------------------------------------------------
// Enum:    RenderPipelineType
// Purpose: Key of RENDER_PIPELINE_TABLE and of the pipeline and sampler
//          columns in Render. One pipeline exists per kind of geometry.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  RenderPipelineRecord
// Purpose: Row type of RENDER_PIPELINE_TABLE: everything that distinguishes
//          one graphics pipeline from another.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  RenderVertexAttributeRecord
// Purpose: Row type of RENDER_VERTEX_ATTRIBUTE_TABLE: one input of a
//          pipeline's vertex shader and where it lies within a vertex.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: RENDER_PIPELINE_TABLE
// Purpose:   Description of every graphics pipeline. render_init creates
//            the pipelines and their samplers by iterating this table.
// Key:       RenderPipelineType
// Order:     rows in RenderPipelineType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const RenderPipelineRecord RENDER_PIPELINE_TABLE[RENDER_PIPELINE_COUNT];

// ----------------------------------------------------------------------------
// Reference: RENDER_VERTEX_ATTRIBUTE_TABLE
// Purpose:   The vertex shader inputs of every pipeline; a child table of
//            RENDER_PIPELINE_TABLE. The offsets tie the vertex structs of
//            app/data/render/vertex.h to the shaders.
// Key:       (pipeline_type, location)
// Order:     grouped by pipeline_type; within a group, by location
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const RenderVertexAttributeRecord RENDER_VERTEX_ATTRIBUTE_TABLE[RENDER_VERTEX_ATTRIBUTE_COUNT];

// ----------------------------------------------------------------------------
// State:   Render
// Purpose: Everything the renderer owns. The pipeline and sampler arrays
//          form a table keyed by RenderPipelineType.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: render_init
// Purpose:  Creates the GPU device and every GPU resource: pipelines,
//           samplers, textures, the mesh of every sector, the actor models
//           and the text engine. Also builds the debug overlay. Takes one block of
//           RENDER_MEMORY_BYTES for every staging table, and makes every buffer
//           refilled during play, with room for the most it will ever hold, so
//           that drawing a frame creates nothing.
// Params:   render   - render state to initialise; must be zero-initialised
//           platform - owner of the window; also locates the asset files
//           control  - player control; not used yet
//           world    - world to mesh
// Returns:  nothing
// Reads:    world.cell, world.area, world.link and their indexes; the asset
//           files; RENDER_PIPELINE_TABLE, RENDER_VERTEX_ATTRIBUTE_TABLE,
//           FACE_TYPE_NAME, ACTOR_TEXTURE_NAME, BLOCK_FACE_TYPE
// Writes:   render
// ----------------------------------------------------------------------------
void render_init(Render *render,
                 const Platform *platform,
                 const Control *control,
                 const World *world);

// ----------------------------------------------------------------------------
// Function: render_update
// Purpose:  Draws one frame: rebuilds the heads-up display, uploads the
//           frame's dynamic geometry and draws the overlay, the world, the
//           actors and the text into the window. The designs a tribe has newly
//           adopted are uploaded first: the models and colors of its crown and
//           class hats, which only its own agents wear, and its
//           insignia into the layer of the block texture array that its totems
//           show. While the design editor is open it stands in for the world: a
//           voxel design is drawn on the head of a figure of the player's nation,
//           seen through the editor's camera, and a pattern on the canvas.
// Params:   render     - render state
//           control    - source of the camera matrices and position
//           menu       - state of the primary menu
//           world      - world whose changed sectors are re-meshed
//           population - actors and routes to draw
//           culture    - the designs each nation wears and shows
//           editor     - the design editor
//           fast_forward - the fast forward target, which the Time page shows
// Returns:  nothing
// Reads:    control.view_matrix, control.projection_matrix,
//           control.position; actor.nation_type, actor.position,
//           world.item; actor.movement_yaw; culture; editor
// Writes:   render: screen, staging tables, dynamic buffers, design_context, the
//           insignia layers of voxel_context.texture
// ----------------------------------------------------------------------------
void render_update(Render *render,
                   const Control *control,
                   const Menu *menu,
                   World *world,
                   const Population *population,
                   const Culture *culture,
                   const Editor *editor,
                   const FastForward *fast_forward);

// ----------------------------------------------------------------------------
// Function: render_update_fast_forward
// Purpose:  Draws one frame of a fast forward run: its status in text on a black
//           screen and nothing else. The world is not drawn, and the sectors it
//           changes are re-meshed once it is drawn again.
// Params:   render       - render state
//           fast_forward - the run
//           world        - source of the clock
// Returns:  nothing
// Reads:    fast_forward, world.clock
// Writes:   render: screen, staging tables, dynamic buffers
// ----------------------------------------------------------------------------
void render_update_fast_forward(Render *render,
                                const FastForward *fast_forward,
                                const World *world);

// ----------------------------------------------------------------------------
// Function: render_quit
// Purpose:  Releases every GPU resource and destroys the GPU device.
// Params:   render - render state
// Returns:  nothing
// Reads:    render
// Writes:   render
// ----------------------------------------------------------------------------
void render_quit(Render *render);

#endif
