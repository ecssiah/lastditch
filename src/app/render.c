// ============================================================================
// File:    src/app/render.c
// Layer:   app
// Purpose: Implementation of the renderer declared in app/render.h, on top
//          of the SDL GPU API.
// ============================================================================

#include "app/render.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "app/actor.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/held_block.h"
#include "app/mesh.h"
#include "core/geometry.h"
#include "core/log.h"
#include "core/table.h"

// ----------------------------------------------------------------------------
// Constants: render tuning
// Purpose:   Fixed sizes and settings used by the renderer.
// ----------------------------------------------------------------------------
// Longest asset path, with terminator.
#define RENDER_PATH_CAPACITY 1024
// Longest shader name, with terminator.
#define RENDER_NAME_CAPACITY 64
// Smallest size of a dynamic GPU buffer, in bytes.
#define RENDER_DYNAMIC_CAPACITY_MIN 256
// Point size of the heads-up display font.
#define RENDER_FONT_SIZE 22.0f
// Point size of the large heads-up display font, for the main line of a screen.
#define RENDER_LARGE_FONT_SIZE 48.0f
// Most sector meshes rebuilt in one frame.
#define RENDER_SECTOR_REBUILDS_PER_FRAME 4
// Bytes per texel of an RGBA8 texture.
#define RENDER_BYTES_PER_PIXEL 4
// Size of the renderer's block: the staging tables of meshing, of the models, of the
// screen's text and panels, and of the debug overlay, which take about 61 MB.
#define RENDER_MEMORY_BYTES ((size_t)72 << 20)
// Most glyphs on screen at once: every label full.
#define RENDER_TEXT_GLYPH_CAPACITY (SCREEN_LABEL_CAPACITY * SCREEN_LABEL_TEXT_CAPACITY)
// Most text vertices a frame holds: four a glyph, and the four of a pattern's canvas.
#define RENDER_TEXT_VERTEX_CAPACITY (4 * RENDER_TEXT_GLYPH_CAPACITY + 4)
// Most text indices a frame holds: six a glyph, and the six of a pattern's canvas.
#define RENDER_TEXT_INDEX_CAPACITY (6 * RENDER_TEXT_GLYPH_CAPACITY + 6)
// Most text draw batches a frame holds: one a glyph at worst, and the canvas's.
#define RENDER_TEXT_BATCH_CAPACITY (RENDER_TEXT_GLYPH_CAPACITY + 1)
// Most panel vertices a frame holds: six a panel.
#define RENDER_UI_VERTEX_CAPACITY (SCREEN_PANEL_CAPACITY * 6)
// Granularity of a reusable vertex buffer's size, in bytes.
#define RENDER_BUFFER_STEP 65536u
// Height of a body's middle above the floor it lies on: half the actor model's width,
// 18 pixels of the block grid.
#define RENDER_BODY_HEIGHT 0.28125f
// Length of a projectile as it is drawn, along its flight.
#define RENDER_PROJECTILE_LENGTH 0.40f
// Thickness of a projectile as it is drawn.
#define RENDER_PROJECTILE_WIDTH 0.07f
// Block whose look a projectile is drawn with.
#define RENDER_PROJECTILE_BLOCK BLOCK_TYPE_CAUTION1

// ----------------------------------------------------------------------------
// Constants: debug device
// Purpose:   Whether the GPU device is created with validation enabled.
//            NDEBUG is the standard macro that disables assert.
// ----------------------------------------------------------------------------
#ifdef NDEBUG
// Release builds: no GPU validation.
#define RENDER_DEBUG_MODE false
#else
// Debug builds: GPU validation enabled.
#define RENDER_DEBUG_MODE true
#endif

// ----------------------------------------------------------------------------
// Reference: RENDER_EDITOR_BACKDROP
// Purpose:   Color the frame is cleared to while the design editor is open.
// Key:       the constant's name
// Order:     not applicable; a single row
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const Color RENDER_EDITOR_BACKDROP = { 0.08f, 0.09f, 0.11f, 1.0f };

// ----------------------------------------------------------------------------
// Reference: RENDER_HAZE_COLOR
// Purpose:   Color of the haze, all but black, which the far city, the ships
//            coming in, the depths of the streets and the sky at the horizon
//            fade into, and which the frame is cleared to.
// Key:       the constant's name
// Order:     not applicable; a single row
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const Color RENDER_HAZE_COLOR = { 0.025f, 0.027f, 0.034f, 1.0f };

// ----------------------------------------------------------------------------
// Reference: RENDER_CLOUD_DRIFT_SPEED
// Purpose:   How fast each layer of the clouds drifts across the sky, in texture
//            repeats per second along X and Y: slowly, and the layers a little
//            apart, so that the cover shifts as it goes.
// Key:       layer, then axis
// Order:     the near layer, then the far layer
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const f64 RENDER_CLOUD_DRIFT_SPEED[2][2] =
{
    { 0.0032, 0.0011 },
    { 0.0019, -0.0007 }
};

// ----------------------------------------------------------------------------
// Reference: RENDER_SKY_TRIANGLE
// Purpose:   The corners of one triangle that covers the whole screen, in
//            normalized device coordinates.
// Key:       corner number
// Order:     drawing order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const SkyVertex RENDER_SKY_TRIANGLE[3] =
{
    { { -1.0f, -1.0f } },
    { {  3.0f, -1.0f } },
    { { -1.0f,  3.0f } }
};

// ----------------------------------------------------------------------------
// Record:  CameraUniform
// Purpose: Contents of vertex uniform slot 0 of the 3D pipelines. The
//          layout must match the Camera buffer of the shaders.
// ----------------------------------------------------------------------------
typedef struct CameraUniform
{
    // View-to-clip transform.
    Mat4 projection;

    // World-to-view transform.
    Mat4 view;

    // Color of the haze: red, green, blue, unused.
    f32 haze_color[4];

    // Distance from the eye at which the haze starts, then one over the distance over
    // which it thickens until it hides everything, then two unused. All zero for no
    // haze.
    f32 haze_range[4];

    // Daylight that every surface's color is multiplied by: red, green, blue, unused.
    f32 light[4];
} CameraUniform;

// ----------------------------------------------------------------------------
// Record:  SkyUniform
// Purpose: Contents of fragment uniform slot 0 of the sky pipeline. The layout
//          must match the Sky buffer of the sky shader.
// ----------------------------------------------------------------------------
typedef struct SkyUniform
{
    // Color of the brightest clouds: red, green, blue, unused.
    f32 cloud_bright[4];
    // Color of the darkest clouds: red, green, blue, unused.
    f32 cloud_dark[4];
    // Color the sky fades into at the horizon: red, green, blue, unused.
    f32 horizon[4];
    // How far each cloud layer has drifted, in texture repeats.
    f32 drift[4];
} SkyUniform;

// ----------------------------------------------------------------------------
// Record:  ObjectUniform
// Purpose: Contents of vertex uniform slot 1 of the 3D pipelines. The
//          layout must match the Object buffer of the shaders.
// ----------------------------------------------------------------------------
typedef struct ObjectUniform
{
    // Model-to-world transform of the object being drawn.
    Mat4 model;
} ObjectUniform;

// ----------------------------------------------------------------------------
// Record:  LayerUniform
// Purpose: Contents of fragment uniform slot 0 of the model pipeline. The
//          layout must match the Layer buffer of the model shader.
// ----------------------------------------------------------------------------
typedef struct LayerUniform
{
    // Layer of the actor texture array to sample.
    s32 layer;
    // Pads the buffer to 16 bytes.
    s32 padding[3];
} LayerUniform;

const RenderPipelineRecord RENDER_PIPELINE_TABLE[RENDER_PIPELINE_COUNT] =
{
    // shader, primitive type, vertex pitch, depth, cull, blend,
    // samplers, uniforms (vertex, fragment), sampler addressing
    {
        "sky", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(SkyVertex),
        false, false, false, 1, 1, 1, SDL_GPU_SAMPLERADDRESSMODE_REPEAT
    },
    {
        "debug", SDL_GPU_PRIMITIVETYPE_LINELIST, (u32)sizeof(DebugVertex),
        true, false, false, 0, 2, 0, SDL_GPU_SAMPLERADDRESSMODE_REPEAT
    },
    {
        "sector", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(VoxelVertex),
        true, true, false, 1, 2, 0, SDL_GPU_SAMPLERADDRESSMODE_REPEAT
    },
    {
        "skyline", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(SkylineVertex),
        true, true, false, 0, 2, 0, SDL_GPU_SAMPLERADDRESSMODE_REPEAT
    },
    {
        "model", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(ModelVertex),
        true, true, false, 1, 2, 1, SDL_GPU_SAMPLERADDRESSMODE_REPEAT
    },
    {
        "ui", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(UiVertex),
        false, false, true, 0, 1, 0, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE
    },
    {
        "text", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, (u32)sizeof(TextVertex),
        false, false, true, 1, 1, 0, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE
    }
};

const RenderVertexAttributeRecord RENDER_VERTEX_ATTRIBUTE_TABLE[RENDER_VERTEX_ATTRIBUTE_COUNT] =
{
    // pipeline               location  format                                 offset
    {
        RENDER_PIPELINE_SKY, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
        (u32)offsetof(SkyVertex, position)
    },

    {
        RENDER_PIPELINE_DEBUG, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(DebugVertex, position)
    },
    {
        RENDER_PIPELINE_DEBUG, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(DebugVertex, color)
    },

    {
        RENDER_PIPELINE_SECTOR, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT,
        (u32)offsetof(VoxelVertex, vertex)
    },
    {
        RENDER_PIPELINE_SECTOR, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT,
        (u32)offsetof(VoxelVertex, face_type)
    },

    {
        RENDER_PIPELINE_SKYLINE, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(SkylineVertex, position)
    },
    {
        RENDER_PIPELINE_SKYLINE, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(SkylineVertex, normal)
    },
    {
        RENDER_PIPELINE_SKYLINE, 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(SkylineVertex, color)
    },

    {
        RENDER_PIPELINE_MODEL, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(ModelVertex, position)
    },
    {
        RENDER_PIPELINE_MODEL, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        (u32)offsetof(ModelVertex, normal)
    },
    {
        RENDER_PIPELINE_MODEL, 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
        (u32)offsetof(ModelVertex, uv)
    },

    {
        RENDER_PIPELINE_UI, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
        (u32)offsetof(UiVertex, position)
    },
    {
        RENDER_PIPELINE_UI, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
        (u32)offsetof(UiVertex, color)
    },

    {
        RENDER_PIPELINE_TEXT, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
        (u32)offsetof(TextVertex, position)
    },
    { RENDER_PIPELINE_TEXT,   1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, (u32)offsetof(TextVertex, uv) }
};

// ----------------------------------------------------------------------------
// Function: render_load_shader
// Purpose:  Loads one compiled shader in the format the GPU device accepts
//           (Metal, SPIR-V or DXIL, in that order of preference).
// Params:   render        - render state
//           platform      - locates the shader file
//           name          - shader name including its stage, e.g. "sector.vert"
//           stage         - stage the shader runs in
//           sampler_count - number of samplers the shader uses
//           uniform_count - number of uniform buffers the shader uses
// Returns:  The shader; the caller releases it.
// Reads:    render.device, render.shader_format; the shader file
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUShader *
render_load_shader(const Render *render,
                   const Platform *platform,
                   const char *name,
                   const SDL_GPUShaderStage stage,
                   const u32 sampler_count,
                   const u32 uniform_count)
{
    size_t code_size = 0;

    const char *extension;
    const char *entrypoint;
    SDL_GPUShaderFormat selected_format;
    if (render->shader_format & SDL_GPU_SHADERFORMAT_MSL)
    {
        extension = "msl";
        // SPIRV-Cross renames main for Metal.
        entrypoint = "main0";
        selected_format = SDL_GPU_SHADERFORMAT_MSL;
    }
    else if (render->shader_format & SDL_GPU_SHADERFORMAT_SPIRV)
    {
        extension = "spv";
        entrypoint = "main";
        selected_format = SDL_GPU_SHADERFORMAT_SPIRV;
    }
    else
    {
        extension = "dxil";
        entrypoint = NULL;
        selected_format = SDL_GPU_SHADERFORMAT_DXIL;
    }

    char relative_path[RENDER_PATH_CAPACITY];
    SDL_snprintf(
        relative_path,
        sizeof(relative_path),
        "assets/shaders/compiled/%s.%s",
        name,
        extension
    );
    char path[RENDER_PATH_CAPACITY];
    platform_resolve_path(platform, relative_path, path, sizeof(path));

    void *code = SDL_LoadFile(path, &code_size);

    if (code == NULL)
    {
        LOG_ERROR("Failed to read shader %s: %s", relative_path, SDL_GetError());
    }

    assert(code != NULL);

    SDL_GPUShaderCreateInfo info;
    SDL_zero(info);
    info.code_size = code_size;
    info.code = (const Uint8 *)code;
    info.entrypoint = entrypoint;
    info.format = selected_format;
    info.stage = stage;
    info.num_samplers = sampler_count;
    info.num_uniform_buffers = uniform_count;

    SDL_GPUShader *shader = SDL_CreateGPUShader(render->device, &info);

    SDL_free(code);

    if (shader == NULL)
    {
        LOG_ERROR("Failed to create shader %s: %s", relative_path, SDL_GetError());
    }

    assert(shader != NULL);

    return shader;
}

// ----------------------------------------------------------------------------
// Function: render_create_pipeline
// Purpose:  Creates the graphics pipeline described by one row of
//           RENDER_PIPELINE_TABLE, joined with its rows of
//           RENDER_VERTEX_ATTRIBUTE_TABLE.
// Params:   render        - render state
//           platform      - locates the shader files
//           pipeline_type - row of RENDER_PIPELINE_TABLE to create
// Returns:  The pipeline; render_quit releases it.
// Reads:    RENDER_PIPELINE_TABLE, RENDER_VERTEX_ATTRIBUTE_TABLE;
//           render.device, render.window, render.depth_format
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUGraphicsPipeline *
render_create_pipeline(const Render *render,
                       const Platform *platform,
                       const RenderPipelineType pipeline_type)
{
    const RenderPipelineRecord *record = &RENDER_PIPELINE_TABLE[pipeline_type];
    u32 attribute_count = 0;

    char shader_name[RENDER_NAME_CAPACITY];
    SDL_snprintf(shader_name, sizeof(shader_name), "%s.vert", record->shader_name);

    SDL_GPUShader *vertex_shader = render_load_shader(
        render, platform, shader_name,
        SDL_GPU_SHADERSTAGE_VERTEX,
        0,
        record->vertex_uniform_count
    );

    SDL_snprintf(shader_name, sizeof(shader_name), "%s.frag", record->shader_name);

    SDL_GPUShader *fragment_shader = render_load_shader(
        render, platform, shader_name,
        SDL_GPU_SHADERSTAGE_FRAGMENT,
        record->fragment_sampler_count,
        record->fragment_uniform_count
    );

    SDL_GPUVertexBufferDescription buffer_description;
    SDL_zero(buffer_description);
    buffer_description.slot = 0;
    buffer_description.pitch = record->vertex_pitch;
    buffer_description.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attribute_array[RENDER_VERTEX_ATTRIBUTE_COUNT];
    for (s32 row = 0; row < RENDER_VERTEX_ATTRIBUTE_COUNT; ++row)
    {
        const RenderVertexAttributeRecord *attribute = &RENDER_VERTEX_ATTRIBUTE_TABLE[row];

        if (attribute->pipeline_type != pipeline_type)
        {
            continue;
        }

        SDL_zero(attribute_array[attribute_count]);
        attribute_array[attribute_count].location = attribute->location;
        attribute_array[attribute_count].buffer_slot = 0;
        attribute_array[attribute_count].format = attribute->format;
        attribute_array[attribute_count].offset = attribute->offset;

        attribute_count++;
    }

    SDL_GPUColorTargetDescription color_target;
    SDL_zero(color_target);
    color_target.format = SDL_GetGPUSwapchainTextureFormat(render->device, render->window);

    if (record->blend_enabled)
    {
        color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color_target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color_target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        color_target.blend_state.enable_blend = true;
    }

    SDL_GPUGraphicsPipelineCreateInfo info;
    SDL_zero(info);
    info.vertex_shader = vertex_shader;
    info.fragment_shader = fragment_shader;
    info.vertex_input_state.vertex_buffer_descriptions = &buffer_description;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attribute_array;
    info.vertex_input_state.num_vertex_attributes = attribute_count;
    info.primitive_type = record->primitive_type;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = (
        record->cull_enabled ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE
    );
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    info.depth_stencil_state.enable_depth_test = record->depth_enabled ? true : false;
    info.depth_stencil_state.enable_depth_write = record->depth_enabled ? true : false;
    info.target_info.color_target_descriptions = &color_target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = render->depth_format;
    info.target_info.has_depth_stencil_target = true;

    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);

    SDL_ReleaseGPUShader(render->device, vertex_shader);
    SDL_ReleaseGPUShader(render->device, fragment_shader);

    if (pipeline == NULL)
    {
        LOG_ERROR("Failed to create %s pipeline: %s", record->shader_name, SDL_GetError());
    }

    assert(pipeline != NULL);

    return pipeline;
}

// ----------------------------------------------------------------------------
// Function: render_create_sampler
// Purpose:  Creates the nearest-neighbour sampler of one pipeline.
// Params:   render       - render state
//           address_mode - how texture coordinates outside [0, 1] are handled
// Returns:  The sampler; render_quit releases it.
// Reads:    render.device
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUSampler *
render_create_sampler(const Render *render,
                      const SDL_GPUSamplerAddressMode address_mode)
{
    SDL_GPUSamplerCreateInfo info;
    SDL_zero(info);
    info.min_filter = SDL_GPU_FILTER_NEAREST;
    info.mag_filter = SDL_GPU_FILTER_NEAREST;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = address_mode;
    info.address_mode_v = address_mode;
    info.address_mode_w = address_mode;

    SDL_GPUSampler *sampler = SDL_CreateGPUSampler(render->device, &info);

    assert(sampler != NULL);

    return sampler;
}

// ----------------------------------------------------------------------------
// Function: render_create_static_buffer
// Purpose:  Creates a vertex buffer and fills it once.
// Params:   render - render state
//           data   - vertex data to upload
//           size   - size of the data in bytes; must be positive
// Returns:  The buffer; render_quit releases it.
// Reads:    data; render.device
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUBuffer *
render_create_static_buffer(const Render *render,
                            const void *data,
                            const size_t size)
{
    assert(size > 0 && size <= 0xFFFFFFFFu);

    SDL_GPUBufferCreateInfo buffer_info;
    SDL_zero(buffer_info);
    buffer_info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    buffer_info.size = (u32)size;

    SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);

    assert(buffer != NULL);

    SDL_GPUTransferBufferCreateInfo transfer_info;
    SDL_zero(transfer_info);
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = (u32)size;

    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);

    assert(transfer != NULL);

    void *mapped = SDL_MapGPUTransferBuffer(render->device, transfer, false);

    assert(mapped != NULL);

    memcpy(mapped, data, size);

    SDL_UnmapGPUTransferBuffer(render->device, transfer);

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);

    SDL_GPUTransferBufferLocation source;
    SDL_zero(source);
    source.transfer_buffer = transfer;

    SDL_GPUBufferRegion destination;
    SDL_zero(destination);
    destination.buffer = buffer;
    destination.size = (u32)size;

    SDL_UploadToGPUBuffer(copy, &source, &destination, false);
    SDL_EndGPUCopyPass(copy);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU buffer upload submission failed: %s", SDL_GetError());
        assert(0 && "GPU buffer upload submission failed");
    }

    SDL_ReleaseGPUTransferBuffer(render->device, transfer);

    return buffer;
}

// ----------------------------------------------------------------------------
// Function: render_create_texture_array
// Purpose:  Creates an RGBA texture with one layer per image file and
//           uploads the images. Layer L is loaded from
//           assets/textures/<directory>/<name_array[L]>.png.
// Params:   render        - render state
//           platform      - locates the image files
//           width         - width every image must have, in pixels
//           height        - height every image must have, in pixels
//           layer_count   - number of layers, and of names in name_array
//           directory     - texture directory under assets/textures
//           name_array    - base name of the image of each layer
//           flip_vertical - true to flip the images upside down
// Returns:  The texture; render_quit releases it.
// Reads:    the image files; render.device
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUTexture *
render_create_texture_array(const Render *render,
                            const Platform *platform,
                            const u32 width,
                            const u32 height,
                            const u32 layer_count,
                            const char *directory,
                            const char *const *name_array,
                            const int flip_vertical)
{
    const size_t row_size = (size_t)width * RENDER_BYTES_PER_PIXEL;
    const size_t layer_size = row_size * height;
    const size_t total_size = layer_size * layer_count;

    SDL_GPUTextureCreateInfo texture_info;
    SDL_zero(texture_info);
    // Always an array, even of one layer: that is what the shaders sample.
    texture_info.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
    texture_info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    texture_info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    texture_info.width = width;
    texture_info.height = height;
    texture_info.layer_count_or_depth = layer_count;
    texture_info.num_levels = 1;
    texture_info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUTexture *texture = SDL_CreateGPUTexture(render->device, &texture_info);

    assert(texture != NULL);

    SDL_GPUTransferBufferCreateInfo transfer_info;
    SDL_zero(transfer_info);
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = (u32)total_size;

    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);

    assert(transfer != NULL);

    u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(render->device, transfer, false);

    assert(mapped != NULL);

    for (u32 layer = 0; layer < layer_count; ++layer)
    {
        char relative_path[RENDER_PATH_CAPACITY];
        SDL_snprintf(
            relative_path,
            sizeof(relative_path),
            "assets/textures/%s/%s.png",
            directory,
            name_array[layer]
        );
        char path[RENDER_PATH_CAPACITY];
        platform_resolve_path(platform, relative_path, path, sizeof(path));

        SDL_Surface *loaded = IMG_Load(path);

        if (loaded == NULL)
        {
            LOG_ERROR("Failed to load texture %s: %s", relative_path, SDL_GetError());
        }

        assert(loaded != NULL);

        SDL_Surface *surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);

        SDL_DestroySurface(loaded);

        if (surface == NULL)
        {
            LOG_ERROR("Failed to convert texture %s to RGBA32: %s", relative_path, SDL_GetError());
        }

        assert(surface != NULL);

        if (surface->w != (int)width || surface->h != (int)height)
        {
            LOG_ERROR(
                "Texture %s has dimensions %dx%d; expected %ux%u",
                relative_path,
                surface->w,
                surface->h,
                (unsigned int)width,
                (unsigned int)height
            );
        }

        assert(surface->w == (int)width && surface->h == (int)height);

        if (flip_vertical && !SDL_FlipSurface(surface, SDL_FLIP_VERTICAL))
        {
            LOG_ERROR("Failed to flip texture %s: %s", relative_path, SDL_GetError());
            assert(0 && "Failed to flip texture");
        }

        assert(surface->pitch >= (int)row_size);

        int must_unlock = SDL_MUSTLOCK(surface) ? true : false;

        if (must_unlock && !SDL_LockSurface(surface))
        {
            LOG_ERROR("Failed to lock texture %s: %s", relative_path, SDL_GetError());
            assert(0 && "Failed to lock texture");
        }

        size_t source_pitch = (size_t)surface->pitch;
        const u8 *pixels;
        pixels = (const u8 *)surface->pixels;

        for (u32 row = 0; row < height; ++row)
        {
            memcpy(
                mapped + layer * layer_size + row * row_size,
                pixels + row * source_pitch,
                row_size
            );
        }

        if (must_unlock)
        {
            SDL_UnlockSurface(surface);
        }

        SDL_DestroySurface(surface);

        LOG_INFO("Loaded texture: %s", relative_path);
    }

    SDL_UnmapGPUTransferBuffer(render->device, transfer);

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);

    for (u32 layer = 0; layer < layer_count; ++layer)
    {
        SDL_GPUTextureTransferInfo source;
        SDL_zero(source);
        source.transfer_buffer = transfer;
        source.offset = (u32)(layer * layer_size);
        source.pixels_per_row = width;
        source.rows_per_layer = height;

        SDL_GPUTextureRegion destination;
        SDL_zero(destination);
        destination.texture = texture;
        destination.layer = layer;
        destination.w = width;
        destination.h = height;
        destination.d = 1;

        SDL_UploadToGPUTexture(copy, &source, &destination, false);
    }

    SDL_EndGPUCopyPass(copy);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU texture upload submission failed: %s", SDL_GetError());
        assert(0 && "GPU texture upload submission failed");
    }

    SDL_ReleaseGPUTransferBuffer(render->device, transfer);

    return texture;
}

// ----------------------------------------------------------------------------
// Function: render_create_blank_texture
// Purpose:  Creates an RGBA texture to be filled later by
//           render_upload_texture_layer.
// Params:   render      - render state
//           type        - SDL_GPU_TEXTURETYPE_2D or SDL_GPU_TEXTURETYPE_2D_ARRAY
//           width       - width, in texels
//           height      - height, in texels
//           layer_count - number of layers; 1 for a 2D texture
// Returns:  The texture; render_quit releases it.
// Reads:    render.device
// Writes:   nothing
// ----------------------------------------------------------------------------
static SDL_GPUTexture *
render_create_blank_texture(const Render *render,
                            const SDL_GPUTextureType type,
                            const u32 width,
                            const u32 height,
                            const u32 layer_count)
{
    SDL_GPUTextureCreateInfo texture_info;
    SDL_zero(texture_info);
    texture_info.type = type;
    texture_info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    texture_info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    texture_info.width = width;
    texture_info.height = height;
    texture_info.layer_count_or_depth = layer_count;
    texture_info.num_levels = 1;
    texture_info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUTexture *texture = SDL_CreateGPUTexture(render->device, &texture_info);

    assert(texture != NULL);

    return texture;
}

// ----------------------------------------------------------------------------
// Function: render_upload_texture_layer
// Purpose:  Replaces the texels of one layer of a texture, in a command buffer of
//           its own.
// Params:   render        - render state
//           texture       - texture to fill
//           layer         - layer to replace
//           width         - width of the texture, in texels
//           height        - height of the texture, in texels
//           pixels        - width by height texels of red, green, blue and
//                           opacity, the top row first
//           flip_vertical - true to store the rows bottom first, as the image
//                           files of render_create_texture_array are stored
// Returns:  nothing
// Reads:    pixels; render.device
// Writes:   the layer of texture
// ----------------------------------------------------------------------------
static void
render_upload_texture_layer(const Render *render,
                            SDL_GPUTexture *texture,
                            const u32 layer,
                            const u32 width,
                            const u32 height,
                            const u8 *pixels,
                            const int flip_vertical)
{
    const size_t row_size = (size_t)width * RENDER_BYTES_PER_PIXEL;

    SDL_GPUTransferBufferCreateInfo transfer_info;
    SDL_zero(transfer_info);
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = (u32)(row_size * height);

    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);

    assert(transfer != NULL);

    u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(render->device, transfer, false);

    assert(mapped != NULL);

    for (u32 row = 0; row < height; ++row)
    {
        const u32 source_row = flip_vertical ? height - 1 - row : row;

        memcpy(mapped + row * row_size, pixels + source_row * row_size, row_size);
    }

    SDL_UnmapGPUTransferBuffer(render->device, transfer);

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);

    SDL_GPUTextureTransferInfo source;
    SDL_zero(source);
    source.transfer_buffer = transfer;
    source.pixels_per_row = width;
    source.rows_per_layer = height;

    SDL_GPUTextureRegion destination;
    SDL_zero(destination);
    destination.texture = texture;
    destination.layer = layer;
    destination.w = width;
    destination.h = height;
    destination.d = 1;

    SDL_UploadToGPUTexture(copy, &source, &destination, false);
    SDL_EndGPUCopyPass(copy);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU texture upload submission failed: %s", SDL_GetError());
        assert(0 && "GPU texture upload submission failed");
    }

    SDL_ReleaseGPUTransferBuffer(render->device, transfer);
}

// ----------------------------------------------------------------------------
// Function: render_create_dynamic_buffer
// Purpose:  Makes a dynamic GPU buffer and its transfer buffer, once, with room
//           for the most a frame will ever put in it.
// Params:   render   - render state
//           target   - dynamic buffer to make
//           capacity - size of both buffers, in bytes
//           usage    - how the buffer is bound: as vertices or as indices
// Returns:  nothing
// Reads:    render.device
// Writes:   target
// ----------------------------------------------------------------------------
static void
render_create_dynamic_buffer(const Render *render,
                             DynamicGpuBuffer *target,
                             const size_t capacity,
                             const SDL_GPUBufferUsageFlags usage)
{
    assert(capacity > 0 && capacity <= 0xFFFFFFFFu);

    SDL_GPUBufferCreateInfo buffer_info;
    SDL_zero(buffer_info);
    buffer_info.usage = usage;
    buffer_info.size = (u32)capacity;

    SDL_GPUTransferBufferCreateInfo transfer_info;
    SDL_zero(transfer_info);
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = (u32)capacity;

    target->buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
    target->transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
    target->capacity = capacity;

    assert(target->buffer != NULL && target->transfer != NULL);
}

// ----------------------------------------------------------------------------
// Function: render_upload_mesh
// Purpose:  Puts a mesh in a vertex buffer that is kept and refilled in place
//           whenever the mesh is rebuilt. The buffer is made, or made again, only
//           when the mesh outgrows it, with a quarter more room than it needs, so
//           that a mesh rebuilt as blocks are set rarely needs a new one. The data
//           goes through the renderer's one upload buffer.
// Params:   render   - render state
//           buffer   - the vertex buffer, or NULL for none yet
//           capacity - size of the buffer, in bytes
//           data     - vertex data to upload
//           size     - size of the data in bytes; nothing is uploaded for 0
// Returns:  nothing
// Reads:    data; render.device, render.upload_transfer
// Writes:   buffer, capacity
// ----------------------------------------------------------------------------
static void
render_upload_mesh(const Render *render,
                   SDL_GPUBuffer **buffer,
                   u32 *capacity,
                   const void *data,
                   const size_t size)
{
    if (size == 0)
    {
        return;
    }

    if (size > render->upload_capacity)
    {
        LOG_FATAL(
            "A mesh of %u bytes does not fit the upload buffer of %u",
            (unsigned)size,
            (unsigned)render->upload_capacity
        );
    }

    if (*buffer == NULL || size > *capacity)
    {
        // The device keeps a released buffer alive until frames using it end.
        if (*buffer != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, *buffer);
        }

        const size_t wanted = size + size / 4;
        const size_t rounded = (
            (wanted + RENDER_BUFFER_STEP - 1) / RENDER_BUFFER_STEP * RENDER_BUFFER_STEP
        );

        SDL_GPUBufferCreateInfo buffer_info;
        SDL_zero(buffer_info);
        buffer_info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        buffer_info.size = (u32)rounded;

        *buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
        *capacity = (u32)rounded;

        assert(*buffer != NULL);
    }

    void *mapped = SDL_MapGPUTransferBuffer(render->device, render->upload_transfer, true);

    assert(mapped != NULL);

    memcpy(mapped, data, size);

    SDL_UnmapGPUTransferBuffer(render->device, render->upload_transfer);

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);

    SDL_GPUTransferBufferLocation source;
    SDL_zero(source);
    source.transfer_buffer = render->upload_transfer;

    SDL_GPUBufferRegion destination;
    SDL_zero(destination);
    destination.buffer = *buffer;
    destination.size = (u32)size;

    // The buffer may still be drawn from by a frame in flight: it is cycled.
    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    SDL_EndGPUCopyPass(copy);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU mesh upload submission failed: %s", SDL_GetError());
        assert(0 && "GPU mesh upload submission failed");
    }
}

// ----------------------------------------------------------------------------
// Function: render_upload_dynamic_buffer
// Purpose:  Replaces the contents of a dynamic GPU buffer, growing the
//           buffer first when the data does not fit.
// Params:   render   - render state
//           target   - dynamic buffer to fill
//           data     - data to upload
//           size     - size of the data in bytes; nothing happens for 0
//           usage    - how the buffer is bound: as vertices or as indices
//           commands - command buffer of the frame the upload belongs to
// Returns:  nothing
// Reads:    data; render.device
// Writes:   target
// ----------------------------------------------------------------------------
static void
render_upload_dynamic_buffer(const Render *render,
                             DynamicGpuBuffer *target,
                             const void *data,
                             const size_t size,
                             const SDL_GPUBufferUsageFlags usage,
                             SDL_GPUCommandBuffer *commands)
{
    if (size == 0)
    {
        return;
    }

    (void)usage;

    // The buffer was made with room for the most a frame holds.
    if (size > target->capacity)
    {
        LOG_FATAL(
            "A frame's %u bytes do not fit a dynamic buffer of %u",
            (unsigned)size,
            (unsigned)target->capacity
        );
    }

    void *mapped = SDL_MapGPUTransferBuffer(render->device, target->transfer, true);

    assert(mapped != NULL);

    memcpy(mapped, data, size);

    SDL_UnmapGPUTransferBuffer(render->device, target->transfer);

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);

    SDL_GPUTransferBufferLocation source;
    SDL_zero(source);
    source.transfer_buffer = target->transfer;

    SDL_GPUBufferRegion destination;
    SDL_zero(destination);
    destination.buffer = target->buffer;
    destination.size = (u32)size;

    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    SDL_EndGPUCopyPass(copy);
}

// ----------------------------------------------------------------------------
// Function: render_release_dynamic_buffer
// Purpose:  Releases both halves of a dynamic GPU buffer.
// Params:   render - render state
//           target - dynamic buffer to release
// Returns:  nothing
// Reads:    render.device
// Writes:   target
// ----------------------------------------------------------------------------
static void
render_release_dynamic_buffer(const Render *render,
                              DynamicGpuBuffer *target)
{
    if (target->buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, target->buffer);
    }

    if (target->transfer != NULL)
    {
        SDL_ReleaseGPUTransferBuffer(render->device, target->transfer);
    }

    target->buffer = NULL;
    target->transfer = NULL;
    target->capacity = 0;
}

// ----------------------------------------------------------------------------
// Function: render_recreate_depth_texture
// Purpose:  Creates the depth buffer for a drawable size, releasing the
//           previous one.
// Params:   render - render state
//           width  - drawable width in pixels
//           height - drawable height in pixels
// Returns:  nothing
// Reads:    render.device, render.depth_format
// Writes:   render.depth_texture, render.drawable_width,
//           render.drawable_height
// ----------------------------------------------------------------------------
static void
render_recreate_depth_texture(Render *render,
                              const u32 width,
                              const u32 height)
{
    if (render->depth_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->depth_texture);
    }

    SDL_GPUTextureCreateInfo info;
    SDL_zero(info);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = render->depth_format;
    info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    render->depth_texture = SDL_CreateGPUTexture(render->device, &info);

    assert(render->depth_texture != NULL);

    render->drawable_width = width;
    render->drawable_height = height;
}

// ----------------------------------------------------------------------------
// Function: render_load_face_textures
// Purpose:  Loads the block texture array: one layer per face type, in
//           FaceTypeId order, skipping FACE_TYPE_NONE, which has no image.
// Params:   render   - render state
//           platform - locates the image files
// Returns:  nothing
// Reads:    FACE_TYPE_NAME; the image files
// Writes:   render.voxel_context.texture
// ----------------------------------------------------------------------------
static void
render_load_face_textures(Render *render,
                          const Platform *platform)
{
    u32 layer_count = 0;

    const char *name_array[FACE_TYPE_COUNT];
    for (s32 face_type_index = 0; face_type_index < FACE_TYPE_COUNT; ++face_type_index)
    {
        if (face_type_index == FACE_TYPE_NONE)
        {
            continue;
        }

        name_array[layer_count++] = FACE_TYPE_NAME[face_type_index];
    }

    assert(layer_count == FACE_TYPE_COUNT - 1);
    assert(layer_count > 0);

    render->voxel_context.texture = render_create_texture_array(
        render, platform,
        FACE_TEXTURE_SIZE, FACE_TEXTURE_SIZE, layer_count,
        "block", name_array,
        true
    );
}

// ----------------------------------------------------------------------------
// Function: render_load_symbols
// Purpose:  Loads each tribe's symbol, the block face that shows its animal, into
//           a 2D texture of its own, for the screen to show.
// Params:   render   - render state
//           platform - locates the image files
// Returns:  nothing
// Reads:    NATION_TYPE_NAME; assets/textures/block/symbol_<nation>.png
// Writes:   render.text_context.symbol_texture
// ----------------------------------------------------------------------------
static void
render_load_symbols(Render *render,
                    const Platform *platform)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        char relative_path[RENDER_PATH_CAPACITY];
        char path[RENDER_PATH_CAPACITY];

        SDL_snprintf(
            relative_path,
            sizeof(relative_path),
            "assets/textures/block/symbol_%s.png",
            NATION_TYPE_NAME[nation]
        );
        platform_resolve_path(platform, relative_path, path, sizeof(path));

        SDL_Surface *loaded = IMG_Load(path);

        if (loaded == NULL)
        {
            LOG_ERROR("Failed to load texture %s: %s", relative_path, SDL_GetError());
        }

        assert(loaded != NULL);

        SDL_Surface *surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);

        SDL_DestroySurface(loaded);
        assert(surface != NULL && surface->pitch == surface->w * RENDER_BYTES_PER_PIXEL);

        render->text_context.symbol_texture[nation] = render_create_blank_texture(
            render, SDL_GPU_TEXTURETYPE_2D, (u32)surface->w, (u32)surface->h, 1
        );

        render_upload_texture_layer(
            render, render->text_context.symbol_texture[nation], 0,
            (u32)surface->w, (u32)surface->h, (const u8 *)surface->pixels, false
        );

        SDL_DestroySurface(surface);
    }
}

// ----------------------------------------------------------------------------
// Function: render_load_actor_textures
// Purpose:  Loads the actor texture array: one layer per actor model, each look's
//           men's, women's, boys' and girls', the nations' in NationTypeId order and then the
//           raiders'.
// Params:   render   - render state
//           platform - locates the image files
// Returns:  nothing
// Reads:    ACTOR_TEXTURE_NAME; the image files
// Writes:   render.model_context.texture
// ----------------------------------------------------------------------------
static void
render_load_actor_textures(Render *render,
                           const Platform *platform)
{
    render->model_context.texture = render_create_texture_array(
        render, platform,
        ACTOR_TEXTURE_SIZE, ACTOR_TEXTURE_SIZE, ACTOR_MODEL_COUNT,
        "actor", ACTOR_TEXTURE_NAME,
        true
    );
}

// ----------------------------------------------------------------------------
// Function: render_load_model_file
// Purpose:  Loads a model file and uploads it.
// Params:   render        - render state
//           platform      - locates the model file
//           relative_path - path of the file, relative to the assets' root
//           buffer        - receives the uploaded vertex buffer
//           vertex_count  - receives the number of vertices in the buffer
// Returns:  nothing
// Reads:    the model file
// Writes:   buffer, vertex_count, render.model_context.vertex
// ----------------------------------------------------------------------------
static void
render_load_model_file(Render *render,
                       const Platform *platform,
                       const char *relative_path,
                       SDL_GPUBuffer **buffer,
                       u32 *vertex_count)
{
    ModelVertexTable *vertex = &render->model_context.vertex;
    char path[RENDER_PATH_CAPACITY];

    platform_resolve_path(platform, relative_path, path, sizeof(path));

    if (!mesh_load_model(path, vertex))
    {
        LOG_ERROR("Failed to load model %s: %s", relative_path, SDL_GetError());
        assert(0 && "Failed to load model");
    }

    *vertex_count = (u32)vertex->row_count;
    *buffer = render_create_static_buffer(
        render,
        vertex->vertex,
        (size_t)vertex->row_count * sizeof(ModelVertex)
    );
}

// ----------------------------------------------------------------------------
// Function: render_load_model_data
// Purpose:  Loads one actor model, the body of its row in the look of its layer,
//           and uploads it.
// Params:   render      - render state
//           platform    - locates the model file
//           model_index - row of ModelGpuTable to fill: look * ACTOR_BODY_COUNT + body
// Returns:  nothing
// Reads:    the model file
// Writes:   render.model_context.model, render.model_context.vertex
// ----------------------------------------------------------------------------
static void
render_load_model_data(Render *render,
                       const Platform *platform,
                       const s32 model_index)
{
    ModelGpuTable *model = &render->model_context.model;
    char relative_path[RENDER_PATH_CAPACITY];

    SDL_snprintf(
        relative_path,
        sizeof(relative_path),
        "assets/model/actor_%s.obj",
        ACTOR_BODY_FILE_NAME[model_index % ACTOR_BODY_COUNT]
    );

    model->texture_layer[model_index] = model_index;

    render_load_model_file(
        render,
        platform,
        relative_path,
        &model->buffer[model_index],
        &model->vertex_count[model_index]
    );
}

// ----------------------------------------------------------------------------
// Function: render_load_items
// Purpose:  Loads the item texture array and the model of every type of item.
// Params:   render   - render state
//           platform - locates the asset files
// Returns:  nothing
// Reads:    ITEM_TEXTURE_NAME, ITEM_TYPE_NAME; the asset files
// Writes:   render.model_context.item_texture, render.model_context.item_model,
//           render.model_context.vertex
// ----------------------------------------------------------------------------
static void
render_load_items(Render *render,
                  const Platform *platform)
{
    ItemModelGpuTable *item_model = &render->model_context.item_model;

    render->model_context.item_texture = render_create_texture_array(
        render, platform,
        ITEM_TEXTURE_SIZE, ITEM_TEXTURE_SIZE, ITEM_TEXTURE_LAYER_COUNT,
        "item", ITEM_TEXTURE_NAME,
        true
    );

    for (s32 item_type = 0; item_type < ITEM_TYPE_COUNT; ++item_type)
    {
        char relative_path[RENDER_PATH_CAPACITY];

        SDL_snprintf(
            relative_path,
            sizeof(relative_path),
            "assets/model/%s.obj",
            ITEM_TYPE_NAME[item_type]
        );

        render_load_model_file(
            render,
            platform,
            relative_path,
            &item_model->buffer[item_type],
            &item_model->vertex_count[item_type]
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_load_ship
// Purpose:  Loads the trading ship's texture and model, and the raiders'
//           hoverbike's texture and model.
// Params:   render   - render state
//           platform - locates the asset files
// Returns:  nothing
// Reads:    the asset files
// Writes:   render.model_context.hoverbike_texture, hoverbike_buffer and
//           hoverbike_vertex_count, render.model_context.ship_texture,
//           render.model_context.ship_buffer,
//           render.model_context.ship_vertex_count,
//           render.model_context.vertex
// ----------------------------------------------------------------------------
static void
render_load_ship(Render *render,
                 const Platform *platform)
{
    static const char *const ship_name_array[1] = { "ship" };

    render->model_context.ship_texture = render_create_texture_array(
        render, platform,
        SHIP_TEXTURE_SIZE, SHIP_TEXTURE_SIZE, 1,
        "ship", ship_name_array,
        true
    );

    render_load_model_file(
        render, platform, "assets/model/ship.obj",
        &render->model_context.ship_buffer, &render->model_context.ship_vertex_count
    );

    static const char *const hoverbike_name_array[1] = { "hoverbike" };

    render->model_context.hoverbike_texture = render_create_texture_array(
        render, platform,
        HOVERBIKE_TEXTURE_SIZE, HOVERBIKE_TEXTURE_SIZE, 1,
        "hoverbike", hoverbike_name_array,
        true
    );

    render_load_model_file(
        render, platform, "assets/model/hoverbike.obj",
        &render->model_context.hoverbike_buffer, &render->model_context.hoverbike_vertex_count
    );
}

// ----------------------------------------------------------------------------
// Function: render_load_ladder
// Purpose:  Loads the ladder texture and model.
// Params:   render   - render state
//           platform - locates the asset files
// Returns:  nothing
// Reads:    the asset files
// Writes:   render.model_context.ladder_texture,
//           render.model_context.ladder_buffer,
//           render.model_context.ladder_vertex_count,
//           render.model_context.vertex
// ----------------------------------------------------------------------------
static void
render_load_ladder(Render *render,
                   const Platform *platform)
{
    static const char *const name_array[1] = { "ladder" };

    render->model_context.ladder_texture = render_create_texture_array(
        render, platform,
        LADDER_TEXTURE_SIZE, LADDER_TEXTURE_SIZE, 1,
        "ladder", name_array,
        true
    );

    render_load_model_file(
        render, platform, "assets/model/ladder.obj",
        &render->model_context.ladder_buffer, &render->model_context.ladder_vertex_count
    );
}

// ----------------------------------------------------------------------------
// Function: render_init_staging
// Purpose:  Takes the renderer's one block and sets up from it every staging
//           table, each with room for the most it will ever hold; makes the upload
//           buffer every mesh goes through, with room for the largest a sector's
//           mesh can be; and makes every dynamic buffer a frame fills, with room
//           for the most a frame puts in it. Nothing of this grows after.
// Params:   render - render state
// Returns:  nothing
// Reads:    render.device
// Writes:   render.memory, render.upload_transfer, render.upload_capacity, the
//           staging tables and dynamic buffers of every context
// ----------------------------------------------------------------------------
static void
render_init_staging(Render *render)
{
    MemoryArena *memory = &render->memory;
    TextContext *text = &render->text_context;

    memory_arena_init(memory, "render", RENDER_MEMORY_BYTES);

    sector_quad_table_init(&render->voxel_context.quad, memory, MESH_SECTOR_QUAD_CAPACITY);
    voxel_vertex_table_init(
        &render->voxel_context.vertex,
        memory,
        MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD
    );
    model_vertex_table_init(
        &render->model_context.vertex,
        memory,
        MESH_MODEL_VERTEX_CAPACITY,
        MESH_MODEL_SOURCE_CAPACITY
    );

    text->vertex.vertex = (TextVertex *)column_reserve(
        memory,
        sizeof(TextVertex),
        RENDER_TEXT_VERTEX_CAPACITY
    );
    text->vertex.row_capacity = RENDER_TEXT_VERTEX_CAPACITY;
    text->index.index = (u32 *)column_reserve(memory, sizeof(u32), RENDER_TEXT_INDEX_CAPACITY);
    text->index.row_capacity = RENDER_TEXT_INDEX_CAPACITY;
    text->batch.index_count = (u32 *)column_reserve(
        memory,
        sizeof(u32),
        RENDER_TEXT_BATCH_CAPACITY
    );
    text->batch.first_index = (u32 *)column_reserve(
        memory,
        sizeof(u32),
        RENDER_TEXT_BATCH_CAPACITY
    );
    text->batch.vertex_offset = (s32 *)column_reserve(
        memory,
        sizeof(s32),
        RENDER_TEXT_BATCH_CAPACITY
    );
    text->batch.texture = (SDL_GPUTexture **)column_reserve(
        memory,
        sizeof(SDL_GPUTexture *),
        RENDER_TEXT_BATCH_CAPACITY
    );
    text->batch.row_capacity = RENDER_TEXT_BATCH_CAPACITY;

    render->ui_context.vertex.vertex = (UiVertex *)column_reserve(
        memory,
        sizeof(UiVertex),
        RENDER_UI_VERTEX_CAPACITY
    );
    render->ui_context.vertex.row_capacity = RENDER_UI_VERTEX_CAPACITY;

    // Every mesh fits it: a sector's, which is the largest there can be, or a model's.
    const size_t sector_bytes = (
        (size_t)MESH_SECTOR_QUAD_CAPACITY *
        SECTOR_VERTEX_COUNT_PER_QUAD *
        sizeof(VoxelVertex)
    );
    const size_t model_bytes = (size_t)MESH_MODEL_VERTEX_CAPACITY * sizeof(ModelVertex);

    SDL_GPUTransferBufferCreateInfo transfer_info;
    SDL_zero(transfer_info);
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = (u32)(sector_bytes > model_bytes ? sector_bytes : model_bytes);

    render->upload_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
    render->upload_capacity = transfer_info.size;

    assert(render->upload_transfer != NULL);

    render_create_dynamic_buffer(
        render,
        &render->ui_context.vertex_buffer,
        RENDER_UI_VERTEX_CAPACITY * sizeof(UiVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX
    );
    render_create_dynamic_buffer(
        render,
        &text->vertex_buffer,
        RENDER_TEXT_VERTEX_CAPACITY * sizeof(TextVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX
    );
    render_create_dynamic_buffer(
        render,
        &text->index_buffer,
        RENDER_TEXT_INDEX_CAPACITY * sizeof(u32),
        SDL_GPU_BUFFERUSAGE_INDEX
    );
    render_create_dynamic_buffer(
        render,
        &render->design_context.line_buffer,
        DESIGN_LINE_VERTEX_CAPACITY * sizeof(DebugVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX
    );
    render_create_dynamic_buffer(
        render,
        &render->design_context.face_buffer,
        DESIGN_FACE_VERTEX_COUNT * sizeof(ModelVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX
    );
}

// ----------------------------------------------------------------------------
// Function: render_init_voxel_render
// Purpose:  Loads the block textures, then meshes and uploads every sector
//           of the world.
// Params:   render   - render state
//           platform - locates the image files
//           world    - world to mesh
// Returns:  nothing
// Reads:    world.cell; BLOCK_FACE_TYPE; the image files
// Writes:   render.voxel_context
// ----------------------------------------------------------------------------
static void
render_init_voxel_render(Render *render,
                         const Platform *platform,
                         const World *world)
{
    VoxelContext *context = &render->voxel_context;

    render_load_face_textures(render, platform);

    for (s32 sector_index = 0; sector_index < WORLD_AREA_IN_SECTORS; ++sector_index)
    {
        mesh_build_sector_quads(world, sector_index, &context->quad);
        mesh_build_sector_vertices(&context->quad, &context->vertex);

        context->sector.vertex_count[sector_index] = (u32)context->vertex.row_count;

        render_upload_mesh(
            render, &context->sector.buffer[sector_index], &context->sector.capacity[sector_index],
            context->vertex.vertex, (size_t)context->vertex.row_count * sizeof(VoxelVertex)
        );
    }

    for (s32 block_type = 0; block_type < BLOCK_TYPE_COUNT; ++block_type)
    {
        context->block.buffer[block_type] = NULL;
        context->block.vertex_count[block_type] = 0;

        if (block_type == BLOCK_TYPE_NONE)
        {
            continue;
        }

        mesh_build_block_quads((BlockType)block_type, &context->quad);
        mesh_build_sector_vertices(&context->quad, &context->vertex);

        context->block.vertex_count[block_type] = (u32)context->vertex.row_count;
        context->block.buffer[block_type] = render_create_static_buffer(
            render,
            context->vertex.vertex,
            (size_t)context->vertex.row_count * sizeof(VoxelVertex)
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_update_sector_meshes
// Purpose:  Rebuilds and re-uploads the meshes of sectors whose blocks changed,
//           a few per frame so that a burst of edits cannot stall one frame.
// Params:   render - render state
//           world  - world to mesh; its flags are cleared as sectors are rebuilt
// Returns:  nothing
// Reads:    world.cell, world.sector_dirty
// Writes:   world.sector_dirty; render.voxel_context
// ----------------------------------------------------------------------------
static void
render_update_sector_meshes(Render *render,
                            World *world)
{
    VoxelContext *context = &render->voxel_context;
    s32 rebuilt_count = 0;

    for (
        s32 sector_index = 0;
        sector_index < WORLD_AREA_IN_SECTORS && rebuilt_count < RENDER_SECTOR_REBUILDS_PER_FRAME;
        ++sector_index
    )
    {
        if (!world->sector_dirty[sector_index])
        {
            continue;
        }

        world->sector_dirty[sector_index] = 0;
        ++rebuilt_count;

        mesh_build_sector_quads(world, sector_index, &context->quad);
        mesh_build_sector_vertices(&context->quad, &context->vertex);

        // The sector's buffer is refilled in place.
        context->sector.vertex_count[sector_index] = (u32)context->vertex.row_count;

        render_upload_mesh(
            render, &context->sector.buffer[sector_index], &context->sector.capacity[sector_index],
            context->vertex.vertex, (size_t)context->vertex.row_count * sizeof(VoxelVertex)
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_init_skyline_render
// Purpose:  Builds the mesh of the skyline and uploads it, once: it never changes.
// Params:   render - render state
// Returns:  nothing
// Reads:    mesh_build_skyline
// Writes:   render.skyline_context
// ----------------------------------------------------------------------------
static void
render_init_skyline_render(Render *render)
{
    static SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT];

    mesh_build_skyline(vertex);

    render->skyline_context.vertex_count = MESH_SKYLINE_VERTEX_COUNT;
    render->skyline_context.buffer = render_create_static_buffer(render, vertex, sizeof(vertex));
}

// ----------------------------------------------------------------------------
// Function: render_init_sky_render
// Purpose:  Builds the texture of the clouds and uploads it with the triangle
//           the sky is drawn on, once: neither changes.
// Params:   render - render state
// Returns:  nothing
// Reads:    mesh_build_cloud_texels, RENDER_SKY_TRIANGLE
// Writes:   render.sky_context
// ----------------------------------------------------------------------------
static void
render_init_sky_render(Render *render)
{
    static u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * RENDER_BYTES_PER_PIXEL];

    mesh_build_cloud_texels(texels);

    render->sky_context.cloud_texture = render_create_blank_texture(
        render, SDL_GPU_TEXTURETYPE_2D_ARRAY,
        MESH_CLOUD_TEXTURE_SIZE, MESH_CLOUD_TEXTURE_SIZE, 1
    );

    render_upload_texture_layer(
        render, render->sky_context.cloud_texture, 0,
        MESH_CLOUD_TEXTURE_SIZE, MESH_CLOUD_TEXTURE_SIZE, texels, false
    );

    render->sky_context.buffer = render_create_static_buffer(
        render,
        RENDER_SKY_TRIANGLE,
        sizeof(RENDER_SKY_TRIANGLE)
    );
}

// ----------------------------------------------------------------------------
// Function: render_update_sky
// Purpose:  Reads the time of day for this frame: the daylight, and how far the
//           clouds have drifted.
// Params:   render - render state
//           world  - source of the clock
// Returns:  nothing
// Reads:    world.clock, RENDER_CLOUD_DRIFT_SPEED
// Writes:   render.daylight, render.cloud_drift
// ----------------------------------------------------------------------------
static void
render_update_sky(Render *render,
                  const World *world)
{
    const f64 seconds = clock_get_seconds(&world->clock);

    render->daylight = clock_get_daylight(clock_get_day_share(&world->clock));

    for (s32 layer = 0; layer < 2; ++layer)
    {
        for (s32 axis = 0; axis < 2; ++axis)
        {
            // The texture repeats, so only the part of a repeat matters, and keeping
            // just that keeps the drift precise however long the game runs.
            const f64 drift = seconds * RENDER_CLOUD_DRIFT_SPEED[layer][axis];

            render->cloud_drift[layer * 2 + axis] = (f32)(drift - SDL_floor(drift));
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_init_model_render
// Purpose:  Loads the actor textures, the model of every look and the items.
// Params:   render   - render state
//           platform - locates the asset files
// Returns:  nothing
// Reads:    ACTOR_TEXTURE_NAME, ITEM_TEXTURE_NAME, ITEM_TYPE_NAME; the asset files
// Writes:   render.model_context
// ----------------------------------------------------------------------------
static void
render_init_model_render(Render *render,
                         const Platform *platform)
{
    render_load_actor_textures(render, platform);

    for (s32 model_index = 0; model_index < ACTOR_MODEL_COUNT; ++model_index)
    {
        render_load_model_data(render, platform, model_index);
    }

    render_load_items(render, platform);
    render_load_ladder(render, platform);
    render_load_ship(render, platform);
}

// ----------------------------------------------------------------------------
// Function: render_measure_text
// Purpose:  Finds how big a label is drawn in the heads-up display font: the
//           screen's ScreenMeasureTextFunction.
// Params:   context - the font
//           text    - the label text
//           width   - receives the width, in pixels
//           height  - receives the height of a line, in pixels
// Returns:  nothing
// Reads:    the font
// Writes:   width, height
// ----------------------------------------------------------------------------
static void
render_measure_text(const void *context,
                    const char *text,
                    f32 *width,
                    f32 *height)
{
    TTF_Font *font = (TTF_Font *)context;
    int text_width = 0;
    int text_height = 0;

    if (text[0] != '\0' && !TTF_GetStringSize(font, text, 0, &text_width, &text_height))
    {
        LOG_ERROR("Failed to measure SDL_ttf text: %s", SDL_GetError());
    }

    *width = (f32)text_width;
    *height = (f32)TTF_GetFontHeight(font);
}

// ----------------------------------------------------------------------------
// Function: render_init_text_render
// Purpose:  Starts SDL_ttf, opens the heads-up display fonts and creates
//           the GPU text engine.
// Params:   render   - render state
//           platform - locates the font file
// Returns:  nothing
// Reads:    the font file; render.device
// Writes:   render.text_context.font, render.text_context.large_font,
//           render.text_context.engine
// ----------------------------------------------------------------------------
static void
render_init_text_render(Render *render,
                        const Platform *platform)
{
    static const char relative_path[] = "assets/fonts/Prompt-Regular.ttf";

    TextContext *context = &render->text_context;

    if (!TTF_Init())
    {
        LOG_ERROR("Failed to initialize SDL_ttf: %s", SDL_GetError());
        assert(0 && "Failed to initialize SDL_ttf");
    }

    char path[RENDER_PATH_CAPACITY];
    platform_resolve_path(platform, relative_path, path, sizeof(path));

    context->font = TTF_OpenFont(path, RENDER_FONT_SIZE);

    if (context->font == NULL)
    {
        LOG_ERROR("Failed to open HUD font: %s", SDL_GetError());
    }

    assert(context->font != NULL);

    context->large_font = TTF_OpenFont(path, RENDER_LARGE_FONT_SIZE);

    if (context->large_font == NULL)
    {
        LOG_ERROR("Failed to open large HUD font: %s", SDL_GetError());
    }

    assert(context->large_font != NULL);

    context->engine = TTF_CreateGPUTextEngine(render->device);

    if (context->engine == NULL)
    {
        LOG_ERROR("Failed to create SDL_ttf GPU text engine: %s", SDL_GetError());
    }

    assert(context->engine != NULL);

    // A text object for every label there can be, made now and kept, so that no
    // frame makes or destroys one.
    for (s32 row = 0; row < SCREEN_LABEL_CAPACITY; ++row)
    {
        context->cache.ttf_text[row] = TTF_CreateText(context->engine, context->font, "", 0);
        context->cache.text[row][0] = '\0';
        context->cache.is_large[row] = false;

        if (context->cache.ttf_text[row] == NULL)
        {
            LOG_ERROR("Failed to create SDL_ttf text: %s", SDL_GetError());
        }

        assert(context->cache.ttf_text[row] != NULL);
    }

    context->cache.row_count = SCREEN_LABEL_CAPACITY;
}

// ----------------------------------------------------------------------------
// Function: render_prepare_text_geometry
// Purpose:  Turns this frame's screen labels into GPU geometry: keeps one
//           SDL_ttf text object per label, re-lays out the labels whose
//           text changed and collects their glyph quads and draw batches. The
//           canvas of a pattern being painted, when there is one, is drawn by the
//           same pipeline: it is the first batch, a quad of the canvas texture.
//           The tribes' symbols on the screen come next, a quad of its texture
//           each, so that the text is drawn over them.
// Params:   render - render state
//           canvas - where the canvas lies on the screen, or NULL for none
// Returns:  nothing
// Reads:    render.screen.label, render.screen.symbol,
//           render.design_context.canvas_texture, render.text_context.symbol_texture
// Writes:   render.text_context: cache, vertex, index, batch
// ----------------------------------------------------------------------------
static void
render_prepare_text_geometry(Render *render,
                             const MenuRect *canvas)
{
    const ScreenLabelTable *label = &render->screen.label;
    TextContext *context = &render->text_context;
    TextCacheTable *cache = &context->cache;
    TextVertexTable *vertex = &context->vertex;
    TextIndexTable *index = &context->index;
    DrawBatchTable *batch = &context->batch;

    vertex->row_count = 0;
    index->row_count = 0;
    batch->row_count = 0;

    if (canvas != NULL)
    {
        static const f32 corner_u[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
        static const f32 corner_v[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        static const u32 corner_index[6] = { 0, 1, 2, 0, 2, 3 };

        for (s32 corner = 0; corner < 4; ++corner)
        {
            TextVertex *text_vertex = &vertex->vertex[vertex->row_count++];

            text_vertex->position[0] = canvas->x + corner_u[corner] * canvas->width;
            text_vertex->position[1] = canvas->y + corner_v[corner] * canvas->height;
            text_vertex->uv[0] = corner_u[corner];
            text_vertex->uv[1] = corner_v[corner];
        }

        for (s32 element = 0; element < 6; ++element)
        {
            index->index[index->row_count++] = corner_index[element];
        }

        batch->index_count[0] = 6;
        batch->first_index[0] = 0;
        batch->vertex_offset[0] = 0;
        batch->texture[0] = render->design_context.canvas_texture;
        batch->row_count = 1;
    }

    for (s32 row = 0; row < render->screen.symbol.row_count; ++row)
    {
        static const f32 corner_u[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
        static const f32 corner_v[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        static const u32 corner_index[6] = { 0, 1, 2, 0, 2, 3 };
        const ScreenSymbolTable *symbol = &render->screen.symbol;
        const s32 vertex_offset = vertex->row_count;
        const u32 first_index = (u32)index->row_count;

        table_require_room("text vertex", vertex->row_count + 4, vertex->row_capacity);
        table_require_room("text index", index->row_count + 6, index->row_capacity);
        table_require_room("text batch", batch->row_count + 1, batch->row_capacity);

        for (s32 corner = 0; corner < 4; ++corner)
        {
            TextVertex *text_vertex = &vertex->vertex[vertex->row_count++];

            text_vertex->position[0] = symbol->x[row] + corner_u[corner] * symbol->size[row];
            text_vertex->position[1] = symbol->y[row] + corner_v[corner] * symbol->size[row];
            text_vertex->uv[0] = corner_u[corner];
            text_vertex->uv[1] = corner_v[corner];
        }

        for (s32 element = 0; element < 6; ++element)
        {
            index->index[index->row_count++] = corner_index[element];
        }

        const s32 batch_row = batch->row_count++;

        batch->index_count[batch_row] = 6;
        batch->first_index[batch_row] = first_index;
        batch->vertex_offset[batch_row] = vertex_offset;
        batch->texture[batch_row] = context->symbol_texture[symbol->nation[row]];
    }

    for (s32 label_row = 0; label_row < label->row_count; ++label_row)
    {
        TTF_Text *text = cache->ttf_text[label_row];

        if (strcmp(cache->text[label_row], label->text[label_row]) != 0)
        {
            if (!TTF_SetTextString(text, label->text[label_row], 0))
            {
                LOG_ERROR("Failed to update SDL_ttf text: %s", SDL_GetError());
                assert(0 && "Failed to update SDL_ttf text");
            }

            strcpy(cache->text[label_row], label->text[label_row]);
        }

        if (cache->is_large[label_row] != label->is_large[label_row])
        {
            if (!TTF_SetTextFont(
                text,
                label->is_large[label_row] ? context->large_font : context->font
            ))
            {
                LOG_ERROR("Failed to change SDL_ttf font: %s", SDL_GetError());
                assert(0 && "Failed to change SDL_ttf font");
            }

            cache->is_large[label_row] = label->is_large[label_row];
        }

        // A right-aligned label is placed by its width, which only the layout knows.
        f32 label_x = label->x[label_row];

        if (label->is_right_aligned[label_row])
        {
            int text_width = 0;

            TTF_GetTextSize(text, &text_width, NULL);

            label_x -= (f32)text_width;
        }

        TTF_GPUAtlasDrawSequence *sequence = TTF_GetGPUTextDrawData(text);

        if (sequence == NULL && label->text[label_row][0] != '\0')
        {
            LOG_ERROR("Failed to generate SDL_ttf geometry: %s", SDL_GetError());
            assert(0 && "Failed to generate SDL_ttf geometry");
        }

        for (; sequence != NULL; sequence = sequence->next)
        {
            const s32 vertex_offset = vertex->row_count;
            const u32 first_index = (u32)index->row_count;

            assert(sequence->atlas_texture != NULL);
            assert(sequence->image_type != TTF_IMAGE_SDF);
            assert(sequence->num_vertices >= 0 && sequence->num_indices >= 0);

            table_require_room(
                "text vertex",
                vertex->row_count + sequence->num_vertices,
                vertex->row_capacity
            );

            for (s32 element = 0; element < sequence->num_vertices; ++element)
            {
                TextVertex *text_vertex = &vertex->vertex[vertex->row_count++];

                // SDL_ttf lays text out with Y pointing up; the screen has
                // Y pointing down.
                text_vertex->position[0] = label_x + sequence->xy[element].x;
                text_vertex->position[1] = label->y[label_row] - sequence->xy[element].y;
                text_vertex->uv[0] = sequence->uv[element].x;
                text_vertex->uv[1] = sequence->uv[element].y;
            }

            table_require_room(
                "text index",
                index->row_count + sequence->num_indices,
                index->row_capacity
            );

            for (s32 element = 0; element < sequence->num_indices; ++element)
            {
                assert(sequence->indices[element] >= 0);

                index->index[index->row_count++] = (u32)sequence->indices[element];
            }

            table_require_room("text batch", batch->row_count + 1, batch->row_capacity);

            s32 batch_row = batch->row_count++;

            batch->index_count[batch_row] = (u32)sequence->num_indices;
            batch->first_index[batch_row] = first_index;
            batch->vertex_offset[batch_row] = vertex_offset;
            batch->texture[batch_row] = sequence->atlas_texture;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_prepare_panel_geometry
// Purpose:  Turns this frame's screen panels into GPU geometry: two triangles
//           per panel, each corner in its own color.
// Params:   render - render state
// Returns:  nothing
// Reads:    render.screen.panel: x, y, width, height, corner
// Writes:   render.ui_context.vertex
// ----------------------------------------------------------------------------
static void
render_prepare_panel_geometry(Render *render)
{
    const ScreenPanelTable *panel = &render->screen.panel;
    UiVertexTable *vertex = &render->ui_context.vertex;
    table_require_room("panel vertex", panel->row_count * 6, vertex->row_capacity);

    vertex->row_count = 0;

    for (s32 row = 0; row < panel->row_count; ++row)
    {
        const f32 left = panel->x[row];
        const f32 top = panel->y[row];
        const f32 right = left + panel->width[row];
        const f32 bottom = top + panel->height[row];
        const f32 corner_x[6] = { left, right, right, left, right, left };
        const f32 corner_y[6] = { top, top, bottom, top, bottom, bottom };
        // The panel's corner each vertex is: top left, top right, bottom right,
        // bottom left.
        const s32 corner_of[6] = { 0, 1, 2, 0, 2, 3 };

        for (s32 corner = 0; corner < 6; ++corner)
        {
            UiVertex *ui_vertex = &vertex->vertex[vertex->row_count++];

            ui_vertex->position[0] = corner_x[corner];
            ui_vertex->position[1] = corner_y[corner];
            const Color color = panel->corner[row][corner_of[corner]];

            ui_vertex->color[0] = color.r;
            ui_vertex->color[1] = color.g;
            ui_vertex->color[2] = color.b;
            ui_vertex->color[3] = color.a;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_push_camera
// Purpose:  Sends the camera matrices, the haze and the daylight to vertex
//           uniform slot 0.
// Params:   render   - render state
//           commands - command buffer of the frame
//           control  - source of the camera matrices
// Returns:  nothing
// Reads:    control.projection_matrix, control.view_matrix, render.daylight,
//           RENDER_HAZE_COLOR
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_push_camera(const Render *render,
                   SDL_GPUCommandBuffer *commands,
                   const Control *control)
{
    CameraUniform camera;
    SDL_zero(camera);

    camera.projection = control->projection_matrix;
    camera.view = control->view_matrix;
    camera.haze_color[0] = RENDER_HAZE_COLOR.r;
    camera.haze_color[1] = RENDER_HAZE_COLOR.g;
    camera.haze_color[2] = RENDER_HAZE_COLOR.b;
    camera.light[0] = render->daylight.light.r;
    camera.light[1] = render->daylight.light.g;
    camera.light[2] = render->daylight.light.b;
    camera.haze_range[0] = SKYLINE_HAZE_START;
    camera.haze_range[1] = 1.0f / (SKYLINE_HAZE_END - SKYLINE_HAZE_START);

    SDL_PushGPUVertexUniformData(commands, 0, &camera, sizeof(camera));
}

// ----------------------------------------------------------------------------
// Function: render_draw_sky
// Purpose:  Draws the clouded sky over the whole screen, before anything else,
//           without depth, so that everything drawn after it stands in front.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
// Returns:  nothing
// Reads:    render.sky_context, render.daylight, render.cloud_drift,
//           render.pipeline, render.sampler, RENDER_HAZE_COLOR
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_sky(const Render *render,
                SDL_GPURenderPass *pass,
                SDL_GPUCommandBuffer *commands,
                const Control *control)
{
    SkyUniform sky;
    SDL_zero(sky);

    sky.cloud_bright[0] = render->daylight.cloud_bright.r;
    sky.cloud_bright[1] = render->daylight.cloud_bright.g;
    sky.cloud_bright[2] = render->daylight.cloud_bright.b;
    sky.cloud_dark[0] = render->daylight.cloud_dark.r;
    sky.cloud_dark[1] = render->daylight.cloud_dark.g;
    sky.cloud_dark[2] = render->daylight.cloud_dark.b;
    sky.horizon[0] = RENDER_HAZE_COLOR.r;
    sky.horizon[1] = RENDER_HAZE_COLOR.g;
    sky.horizon[2] = RENDER_HAZE_COLOR.b;

    for (s32 index = 0; index < 4; ++index)
    {
        sky.drift[index] = render->cloud_drift[index];
    }

    render_push_camera(render, commands, control);

    SDL_PushGPUFragmentUniformData(commands, 0, &sky, sizeof(sky));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SKY]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->sky_context.cloud_texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SKY];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = render->sky_context.buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

// ----------------------------------------------------------------------------
// Function: render_draw_debug
// Purpose:  Draws the debug overlay's lines.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
// Returns:  nothing
// Reads:    render.debug_context, render.pipeline
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_debug(const Render *render,
                  SDL_GPURenderPass *pass,
                  SDL_GPUCommandBuffer *commands,
                  const Control *control)
{
    if (render->debug_context.vertex_count == 0)
    {
        return;
    }

    ObjectUniform object;
    object.model = mat4_diagonal(1.0f);

    render_push_camera(render, commands, control);

    SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_DEBUG]);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = render->debug_context.vertex_buffer.buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, render->debug_context.vertex_count, 1, 0, 0);
}

// ----------------------------------------------------------------------------
// Function: render_draw_voxels
// Purpose:  Draws the mesh of every sector that has one.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
// Returns:  nothing
// Reads:    render.voxel_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_voxels(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const Control *control)
{
    const SectorGpuTable *sector = &render->voxel_context.sector;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SECTOR]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->voxel_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SECTOR];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 sector_index = 0; sector_index < WORLD_AREA_IN_SECTORS; ++sector_index)
    {
        const IVec2 coordinate = world_sector_index_to_coordinate(sector_index);

        if (sector->buffer[sector_index] == NULL || sector->vertex_count[sector_index] == 0)
        {
            continue;
        }

        ObjectUniform object;
        // Sector vertices are relative to the sector's origin.
        object.model = mat4_translate(
            mat4_diagonal(1.0f),
            vec3_make(
                (f32)(coordinate.x * SECTOR_SIZE_IN_CELLS),
                (f32)(coordinate.y * SECTOR_SIZE_IN_CELLS),
                0.0f
            )
        );

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = sector->buffer[sector_index];

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, sector->vertex_count[sector_index], 1, 0, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_skyline
// Purpose:  Draws the skyline around the tower. It is drawn after the tower, so
//           that the depth test throws away whatever of it the tower hides.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
// Returns:  nothing
// Reads:    render.skyline_context, render.pipeline
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_skyline(const Render *render,
                    SDL_GPURenderPass *pass,
                    SDL_GPUCommandBuffer *commands,
                    const Control *control)
{
    ObjectUniform object;
    object.model = mat4_diagonal(1.0f);

    render_push_camera(render, commands, control);

    SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SKYLINE]);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = render->skyline_context.buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, render->skyline_context.vertex_count, 1, 0, 0);
}

// ----------------------------------------------------------------------------
// Function: render_blend_point
// Purpose:  Finds a point the frame's blend of the way from where a simulation step
//           found it to where it left it.
// Params:   render   - render state, for its blend
//           previous - where the step found it
//           current  - where the step left it
// Returns:  The point to draw at.
// Reads:    render.blend
// Writes:   nothing
// ----------------------------------------------------------------------------
static Vec3
render_blend_point(const Render *render,
                   const Vec3 previous,
                   const Vec3 current)
{
    return vec3_lerp(previous, current, render->blend);
}

// ----------------------------------------------------------------------------
// Function: render_blend_yaw
// Purpose:  Finds a heading the frame's blend of the way, the short way round, from
//           the one a simulation step found to the one it left.
// Params:   render   - render state, for its blend
//           previous - heading the step found, in degrees
//           current  - heading the step left, in degrees
// Returns:  The heading to draw with, in degrees.
// Reads:    render.blend
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
render_blend_yaw(const Render *render,
                 const f32 previous,
                 const f32 current)
{
    return previous + angle_get_shortest_delta(previous, current) * render->blend;
}

// ----------------------------------------------------------------------------
// Function: render_get_actor_position
// Purpose:  Finds where an actor is drawn this frame, between steps.
// Params:   render - render state, for its blend
//           actor  - actor table
//           row    - row of the actor
// Returns:  The center of its collider to draw at.
// Reads:    actor.previous_position, actor.position, render.blend
// Writes:   nothing
// ----------------------------------------------------------------------------
static Vec3
render_get_actor_position(const Render *render,
                          const ActorTable *actor,
                          const s32 row)
{
    return render_blend_point(
        render,
        vec3_make(
            actor->previous_position[AXIS_X][row],
            actor->previous_position[AXIS_Y][row],
            actor->previous_position[AXIS_Z][row]
        ),
        actor_table_get_position(actor, row)
    );
}

// ----------------------------------------------------------------------------
// Function: render_get_actor_yaw
// Purpose:  Finds the heading an actor is drawn with this frame, between steps.
// Params:   render - render state, for its blend
//           actor  - actor table
//           row    - row of the actor
// Returns:  The heading, in degrees.
// Reads:    actor.previous_yaw, actor.movement_yaw, render.blend
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
render_get_actor_yaw(const Render *render,
                     const ActorTable *actor,
                     const s32 row)
{
    return render_blend_yaw(render, actor->previous_yaw[row], actor->movement_yaw[row]);
}

// ----------------------------------------------------------------------------
// Function: render_draw_models
// Purpose:  Draws every actor with the model of its body, by its gender and whether it
//           is a child, and the texture layer of
//           its nation, or the raiders', at its position and heading; the dead lie
//           on the floor.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices
//           population - actors to draw
// Returns:  nothing
// Reads:    actor.nation_type, actor.gender, actor.is_child, actor.position,
//           actor.movement_yaw,
//           actor.previous_position, actor.previous_yaw, render.blend,
//           actor.condition, actor.collider_radius; render.model_context,
//           render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_models(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const Control *control,
                   const Population *population)
{
    const ModelGpuTable *model = &render->model_context.model;
    const ActorTable *actor = &population->actor;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->model_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        // A nation's look, or the raiders', which is kept at NATION_TYPE_NONE.
        const s32 model_row = actor->nation_type[row] * ACTOR_BODY_COUNT + ACTOR_BODY_OF(
            actor->gender[row],
            actor->is_child[row]
        );
        const int is_dead = actor->condition[row] != ACTOR_CONDITION_ALIVE;
        Vec3 position = render_get_actor_position(render, actor, row);

        // A body lies on its back on the floor, its feet where it stood.
        if (is_dead)
        {
            position.z += RENDER_BODY_HEIGHT - actor->collider_radius[AXIS_Z][row];
        }

        ObjectUniform object;
        object.model = mat4_translate(mat4_diagonal(1.0f), position);
        object.model = mat4_rotate(
            object.model,
            f32_to_radians(render_get_actor_yaw(render, actor, row)),
            vec3_make(0.0f, 0.0f, 1.0f)
        );

        if (is_dead)
        {
            object.model = mat4_rotate(
                object.model,
                f32_to_radians(-90.0f),
                vec3_make(0.0f, 1.0f, 0.0f)
            );
        }

        LayerUniform layer;
        SDL_zero(layer);
        layer.layer = model->texture_layer[model_row];

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = model->buffer[model_row];

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, model->vertex_count[model_row], 1, 0, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_held_blocks
// Purpose:  Draws the block each actor holds, at full size in front of it, turned
//           to match the heading of its model.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices
//           population - actors to read
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.movement_yaw,
//           actor.previous_position, actor.previous_yaw, render.blend,
//           actor.collider_radius; render.voxel_context, render.pipeline,
//           render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_held_blocks(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Control *control,
                        const Population *population)
{
    const BlockGpuTable *block = &render->voxel_context.block;
    const ActorTable *actor = &population->actor;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SECTOR]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->voxel_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SECTOR];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const BlockType block_type = actor->held_block[row];

        // A body still has what it held, but no longer holds it up.
        if (block_type == BLOCK_TYPE_NONE || actor->condition[row] != ACTOR_CONDITION_ALIVE)
        {
            continue;
        }

        ObjectUniform object;
        // The cube's vertices run from 0 to 1, so it is centered before it is
        // turned and moved into place. It keeps the size of a block in the world.
        // The block keeps its place before the actor, which is drawn between steps.
        const Vec3 drawn = render_get_actor_position(render, actor, row);
        const Vec3 center = vec3_add(
            held_block_get_center(actor, row),
            vec3_subtract(drawn, actor_table_get_position(actor, row))
        );

        object.model = mat4_translate(mat4_diagonal(1.0f), center);
        object.model = mat4_rotate(
            object.model,
            f32_to_radians(render_get_actor_yaw(render, actor, row)),
            vec3_make(0.0f, 0.0f, 1.0f)
        );
        object.model = mat4_translate(object.model, vec3_make(-0.5f, -0.5f, -0.5f));

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = block->buffer[block_type];

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, block->vertex_count[block_type], 1, 0, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_items
// Purpose:  Draws every item lying in the world, standing on the floor at its
//           position.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
//           world    - items to draw
// Returns:  nothing
// Reads:    world.item; render.model_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_items(const Render *render,
                  SDL_GPURenderPass *pass,
                  SDL_GPUCommandBuffer *commands,
                  const Control *control,
                  const World *world)
{
    const ItemModelGpuTable *item_model = &render->model_context.item_model;
    const ItemTable *items = &world->item;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->model_context.item_texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 row = 0; row < items->row_count; ++row)
    {
        const ItemType item_type = items->item[row].type;

        ObjectUniform object;
        object.model = mat4_translate(mat4_diagonal(1.0f), item_table_get_position(items, row));

        LayerUniform layer;
        SDL_zero(layer);
        layer.layer = item_get_texture_layer(&items->item[row]);

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = item_model->buffer[item_type];

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, item_model->vertex_count[item_type], 1, 0, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_equipment
// Purpose:  Draws what each actor wears, on its body and turned to match the
//           heading of its model. A crown or class hat is the one the wearer's own
//           nation has designed (app/culture.h), so one tribe's designs are never
//           worn by another's; everything else has the model of its type.
//           The actor the camera looks out of is skipped,
//           since what it wears would hang in front of its own eyes.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices and the possessed actor
//           population - actors and equipment to read
// Returns:  nothing
// Reads:    population.equipment, EQUIPMENT_SLOT_HEIGHT, actor.position,
//           actor.movement_yaw, actor.previous_position, actor.previous_yaw,
//           render.blend, actor.nation_type, control.actor_id;
//           DESIGN_TARGET_TABLE; render.model_context, render.design_context,
//           render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_equipment(const Render *render,
                      SDL_GPURenderPass *pass,
                      SDL_GPUCommandBuffer *commands,
                      const Control *control,
                      const Population *population)
{
    const ItemModelGpuTable *item_model = &render->model_context.item_model;
    const EquipmentTable *equipment = &population->equipment;
    const ActorTable *actor = &population->actor;

    const DesignContext *design = &render->design_context;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    for (s32 row = 0; row < equipment->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, equipment->actor_id[row]);

        // What a body has is not drawn on it, since it lies down.
        if (
            equipment->actor_id[row] == control->actor_id ||
            actor->condition[actor_row] != ACTOR_CONDITION_ALIVE
        )
        {
            continue;
        }

        for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
        {
            const Item *item = equipment_table_get_worn(equipment, row, (EquipmentSlot)slot);

            if (item == NULL)
            {
                continue;
            }

            ObjectUniform object;
            object.model = mat4_translate(
                mat4_diagonal(1.0f),
                vec3_add(
                    render_get_actor_position(render, actor, actor_row),
                    vec3_make(0.0f, 0.0f, EQUIPMENT_SLOT_HEIGHT[slot])
                )
            );
            object.model = mat4_rotate(
                object.model,
                f32_to_radians(render_get_actor_yaw(render, actor, actor_row)),
                vec3_make(0.0f, 0.0f, 1.0f)
            );

            // What a tribe designed is worn only by its own: the wearer's nation picks
            // the design.
            const DesignTarget target = design_get_item_target(item->type);
            const int is_designed = target != DESIGN_TARGET_COUNT;
            const s32 design_slot = is_designed ? DESIGN_TARGET_TABLE[target].slot : 0;
            const NationType nation = actor->nation_type[actor_row];

            // Only a tribe wears its designs; one of no nation has none to wear.
            if (is_designed && nation >= NATION_TYPE_COUNT)
            {
                continue;
            }

            SDL_GPUBuffer *buffer = (
                is_designed
                    ? design->voxel.buffer[design_slot][nation]
                    : item_model->buffer[item->type]
            );
            const u32 vertex_count = (
                is_designed
                    ? design->voxel.vertex_count[design_slot][nation]
                    : item_model->vertex_count[item->type]
            );

            // A design with no voxels leaves its wearer bare.
            if (buffer == NULL || vertex_count == 0)
            {
                continue;
            }

            texture.texture = is_designed ? design->texture : render->model_context.item_texture;

            SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

            LayerUniform layer;
            SDL_zero(layer);
            layer.layer = (
                is_designed
                    ? design_slot * NATION_TYPE_COUNT + (s32)nation
                    : item_get_texture_layer(item)
            );

            SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
            SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

            SDL_GPUBufferBinding binding;
            SDL_zero(binding);
            binding.buffer = buffer;

            SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
            SDL_DrawGPUPrimitives(pass, vertex_count, 1, 0, 0);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_ship_model
// Purpose:  Draws one model of a craft or of the one riding it, with a layer of its
//           texture.
// Params:   render       - render state
//           pass         - render pass of the frame
//           commands     - command buffer of the frame
//           texture      - texture of the model
//           layer_index  - layer of the texture to draw with
//           buffer       - vertex buffer of the model
//           vertex_count - number of vertices in the buffer
//           position     - where the model goes
//           yaw          - heading of the model, in degrees
// Returns:  nothing
// Reads:    render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_ship_model(const Render *render,
                       SDL_GPURenderPass *pass,
                       SDL_GPUCommandBuffer *commands,
                       SDL_GPUTexture *texture,
                       const s32 layer_index,
                       SDL_GPUBuffer *buffer,
                       const u32 vertex_count,
                       const Vec3 position,
                       const f32 yaw)
{
    SDL_GPUTextureSamplerBinding sampler_binding;
    SDL_zero(sampler_binding);
    sampler_binding.texture = texture;
    sampler_binding.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &sampler_binding, 1);

    ObjectUniform object;
    object.model = mat4_translate(mat4_diagonal(1.0f), position);
    object.model = mat4_rotate(object.model, f32_to_radians(yaw), vec3_make(0.0f, 0.0f, 1.0f));

    LayerUniform layer;
    SDL_zero(layer);
    layer.layer = layer_index;

    SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
    SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, vertex_count, 1, 0, 0);
}

// ----------------------------------------------------------------------------
// Function: render_draw_ships
// Purpose:  Draws every ship that is in sight. Its trader is an actor, drawn with
//           the others.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices
//           population - ships to read
// Returns:  nothing
// Reads:    population.ship, its previous positions and render.blend;
//           render.model_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_ships(const Render *render,
                  SDL_GPURenderPass *pass,
                  SDL_GPUCommandBuffer *commands,
                  const Control *control,
                  const Population *population)
{
    const ModelContext *context = &render->model_context;
    const ShipTable *ship = &population->ship;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    for (s32 row = 0; row < ship->row_count; ++row)
    {
        const ShipPhase phase = (ShipPhase)ship->phase[row];

        if (phase == SHIP_PHASE_AWAY)
        {
            continue;
        }

        render_draw_ship_model(
            render,
            pass,
            commands,
            context->ship_texture,
            0,
            context->ship_buffer,
            context->ship_vertex_count,
            render_blend_point(
                render,
                vec3_make(
                    ship->previous_position[AXIS_X][row],
                    ship->previous_position[AXIS_Y][row],
                    ship->previous_position[AXIS_Z][row]
                ),
                vec3_make(
                    ship->position[AXIS_X][row],
                    ship->position[AXIS_Y][row],
                    ship->position[AXIS_Z][row]
                )
            ),
            ship->yaw[row]
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_projectiles
// Purpose:  Draws every projectile in flight as a thin bolt along its flight, with
//           the look of RENDER_PROJECTILE_BLOCK.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices
//           population - projectiles to draw
// Returns:  nothing
// Reads:    population.projectile, render.blend; render.voxel_context,
//           render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_projectiles(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Control *control,
                        const Population *population)
{
    const BlockGpuTable *block = &render->voxel_context.block;
    const ProjectileTable *projectile = &population->projectile;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SECTOR]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->voxel_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SECTOR];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = block->buffer[RENDER_PROJECTILE_BLOCK];

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);

    for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
    {
        if (!projectile->is_active[slot])
        {
            continue;
        }

        const f32 vx = projectile->velocity[AXIS_X][slot];
        const f32 vy = projectile->velocity[AXIS_Y][slot];
        const f32 vz = projectile->velocity[AXIS_Z][slot];
        const f32 across = f32_square_root(vx * vx + vy * vy);

        // The cube's vertices run from 0 to 1: it is centered, stretched along X and
        // turned to the flight.
        ObjectUniform object;
        // It flies straight at one speed, so the step found it a step's flight back.
        const f32 behind = (1.0f - render->blend) * FIXED_FRAME_TIME_32;

        object.model = mat4_translate(
            mat4_diagonal(1.0f),
            vec3_make(
                projectile->position[AXIS_X][slot] - vx * behind,
                projectile->position[AXIS_Y][slot] - vy * behind,
                projectile->position[AXIS_Z][slot] - vz * behind
            )
        );
        object.model = mat4_rotate(object.model, f32_atan2(vy, vx), vec3_make(0.0f, 0.0f, 1.0f));
        object.model = mat4_rotate(
            object.model,
            -f32_atan2(vz, across),
            vec3_make(0.0f, 1.0f, 0.0f)
        );
        object.model = mat4_scale(
            object.model,
            vec3_make(RENDER_PROJECTILE_LENGTH, RENDER_PROJECTILE_WIDTH, RENDER_PROJECTILE_WIDTH)
        );
        object.model = mat4_translate(object.model, vec3_make(-0.5f, -0.5f, -0.5f));

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_DrawGPUPrimitives(pass, block->vertex_count[RENDER_PROJECTILE_BLOCK], 1, 0, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_hoverbikes
// Purpose:  Draws every hoverbike on its trip, facing down the street, and the
//           raider riding it, with the raiders' model and look: standing in its
//           cabin facing the nose, or walking sideways between the cabin and the
//           breach, through the hatch in the left side, facing the way it walks.
// Params:   render     - render state
//           pass       - render pass of the frame
//           commands   - command buffer of the frame
//           control    - source of the camera matrices
//           population - hoverbikes to draw
// Returns:  nothing
// Reads:    population.hoverbike, its previous positions and headings and
//           render.blend; the passenger's actor.gender; render.model_context,
//           render.pipeline,
//           render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_hoverbikes(const Render *render,
                       SDL_GPURenderPass *pass,
                       SDL_GPUCommandBuffer *commands,
                       const Control *control,
                       const Population *population)
{
    const ModelContext *context = &render->model_context;
    const HoverbikeTable *hoverbike = &population->hoverbike;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        if (!hoverbike->is_active[slot])
        {
            continue;
        }

        const Vec3 position = render_blend_point(
            render,
            vec3_make(
                hoverbike->previous_position[AXIS_X][slot],
                hoverbike->previous_position[AXIS_Y][slot],
                hoverbike->previous_position[AXIS_Z][slot]
            ),
            vec3_make(
                hoverbike->position[AXIS_X][slot],
                hoverbike->position[AXIS_Y][slot],
                hoverbike->position[AXIS_Z][slot]
            )
        );
        const f32 yaw = render_blend_yaw(
            render,
            hoverbike->previous_yaw[slot],
            hoverbike->yaw[slot]
        );

        render_draw_ship_model(
            render,
            pass,
            commands,
            context->hoverbike_texture,
            0,
            context->hoverbike_buffer,
            context->hoverbike_vertex_count,
            position,
            yaw
        );

        if (!hoverbike->has_rider[slot])
        {
            continue;
        }

        // The hatch is in the left side: a rider walking out faces the tower, and one
        // walking in faces away from it.
        const int is_unloading = hoverbike->phase[slot] == HOVERBIKE_PHASE_UNLOADING;
        const int is_boarding = is_unloading && hoverbike->passenger_id[slot] != TABLE_KEY_NONE;
        const Vec3 rider = render_blend_point(
            render,
            vec3_make(
                hoverbike->previous_rider_position[AXIS_X][slot],
                hoverbike->previous_rider_position[AXIS_Y][slot],
                hoverbike->previous_rider_position[AXIS_Z][slot]
            ),
            vec3_make(
                hoverbike->rider_position[AXIS_X][slot],
                hoverbike->rider_position[AXIS_Y][slot],
                hoverbike->rider_position[AXIS_Z][slot]
            )
        );

        // A raider leaving rides in its own body; one yet to step out is drawn a man.
        const s32 passenger_row = actor_table_find_row(
            &population->actor,
            hoverbike->passenger_id[slot]
        );
        const s32 rider_model = (
            NATION_TYPE_NONE * ACTOR_BODY_COUNT +
            (
                passenger_row != TABLE_ROW_NONE
                    ? population->actor.gender[passenger_row]
                    : GENDER_MALE
            )
        );

        render_draw_ship_model(
            render, pass, commands, context->texture, context->model.texture_layer[rider_model],
            context->model.buffer[rider_model], context->model.vertex_count[rider_model],
            rider, is_boarding ? yaw - 90.0f : is_unloading ? yaw + 90.0f : yaw
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_ladders
// Purpose:  Draws the ladder model in every cell of every ladder, turned to the
//           side of its cells the ladder is mounted on. The model is built for the
//           south side, and a quarter turn about the center of the cell keeps it
//           on the pixel grid.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           control  - source of the camera matrices
//           world    - ladders to draw
// Returns:  nothing
// Reads:    world.ladder; render.model_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_ladders(const Render *render,
                    SDL_GPURenderPass *pass,
                    SDL_GPUCommandBuffer *commands,
                    const Control *control,
                    const World *world)
{
    // Degrees that turn the model to a side, by Direction: east, west, north, south.
    static const f32 ladder_yaw[DIRECTION_UP] = { 90.0f, 270.0f, 180.0f, 0.0f };
    const LadderTable *ladder = &world->ladder;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->model_context.ladder_texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = render->model_context.ladder_buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);

    LayerUniform layer;
    SDL_zero(layer);

    SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

    for (s32 row = 0; row < ladder->row_count; ++row)
    {
        for (s32 z = ladder->z_min[row]; z < ladder->z_max[row]; ++z)
        {
            ObjectUniform object;

            object.model = mat4_translate(
                mat4_diagonal(1.0f),
                vec3_make((f32)ladder->x[row] + 0.5f, (f32)ladder->y[row] + 0.5f, (f32)z)
            );
            object.model = mat4_rotate(
                object.model,
                f32_to_radians(ladder_yaw[ladder->direction[row]]),
                vec3_make(0.0f, 0.0f, 1.0f)
            );

            SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
            SDL_DrawGPUPrimitives(pass, render->model_context.ladder_vertex_count, 1, 0, 0);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_draw_panels
// Purpose:  Draws this frame's screen panels, on top of the world.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           width    - drawable width in pixels
//           height   - drawable height in pixels
// Returns:  nothing
// Reads:    render.ui_context, render.pipeline
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_panels(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const u32 width,
                   const u32 height)
{
    const UiContext *context = &render->ui_context;

    if (context->vertex.row_count == 0)
    {
        return;
    }

    Mat4 projection = mat4_orthographic(
        vec2_make(0.0f, 0.0f),
        vec2_make((f32)width, (f32)height),
        0.0f,
        1.0f
    );

    SDL_PushGPUVertexUniformData(commands, 0, &projection, sizeof(projection));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_UI]);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = context->vertex_buffer.buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, (u32)context->vertex.row_count, 1, 0, 0);
}

// ----------------------------------------------------------------------------
// Function: render_draw_text
// Purpose:  Draws this frame's text batches in screen space.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           width    - drawable width in pixels
//           height   - drawable height in pixels
// Returns:  nothing
// Reads:    render.text_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_text(const Render *render,
                 SDL_GPURenderPass *pass,
                 SDL_GPUCommandBuffer *commands,
                 const u32 width,
                 const u32 height)
{
    const TextContext *context = &render->text_context;
    const DrawBatchTable *batch = &context->batch;

    if (batch->row_count == 0)
    {
        return;
    }

    Mat4 projection = mat4_orthographic(
        vec2_make(0.0f, 0.0f),
        vec2_make((f32)width, (f32)height),
        0.0f,
        1.0f
    );

    SDL_PushGPUVertexUniformData(commands, 0, &projection, sizeof(projection));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_TEXT]);

    SDL_GPUBufferBinding vertex_binding;
    SDL_zero(vertex_binding);
    vertex_binding.buffer = context->vertex_buffer.buffer;

    SDL_GPUBufferBinding index_binding;
    SDL_zero(index_binding);
    index_binding.buffer = context->index_buffer.buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
    SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);

    for (s32 row = 0; row < batch->row_count; ++row)
    {
        SDL_GPUTextureSamplerBinding texture;

        SDL_zero(texture);
        texture.texture = batch->texture[row];
        texture.sampler = render->sampler[RENDER_PIPELINE_TEXT];

        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);
        SDL_DrawGPUIndexedPrimitives(
            pass,
            batch->index_count[row],
            1,
            batch->first_index[row],
            batch->vertex_offset[row],
            0
        );
    }
}

// ----------------------------------------------------------------------------
// Function: render_upload_voxel_design
// Purpose:  Meshes a voxel design and uploads it, with its colors, in place of a
//           buffer and a layer of the design texture array.
// Params:   render       - render state
//           design       - design to upload
//           layer        - layer of the design texture array for its colors
//           buffer       - the design's vertex buffer; released and replaced, NULL
//                          for a design with no voxels
//           vertex_count - receives the number of vertices in the buffer
// Returns:  nothing
// Reads:    design; render.device
// Writes:   buffer, vertex_count, render.model_context.vertex, the layer of
//           render.design_context.texture
// ----------------------------------------------------------------------------
static void
render_upload_voxel_design(Render *render,
                           const VoxelDesign *design,
                           const u32 layer,
                           SDL_GPUBuffer **buffer,
                           u32 *capacity,
                           u32 *vertex_count)
{
    static u8 texels[
        MESH_DESIGN_TEXTURE_WIDTH * MESH_DESIGN_TEXTURE_HEIGHT * RENDER_BYTES_PER_PIXEL
    ];
    ModelVertexTable *vertex = &render->model_context.vertex;

    mesh_build_voxel_design(design, vertex);
    mesh_build_voxel_design_texels(design, texels);

    // The design's buffer is refilled in place.
    *vertex_count = (u32)vertex->row_count;

    render_upload_mesh(
        render,
        buffer,
        capacity,
        vertex->vertex,
        (size_t)vertex->row_count * sizeof(ModelVertex)
    );

    render_upload_texture_layer(
        render, render->design_context.texture, layer,
        MESH_DESIGN_TEXTURE_WIDTH, MESH_DESIGN_TEXTURE_HEIGHT, texels, false
    );
}

// ----------------------------------------------------------------------------
// Function: render_update_designs
// Purpose:  Uploads every design that changed since it was last shown: each
//           nation's own crown, class hats and insignia, and the editor's copy of a voxel design or
//           its canvas, on which a pattern shows the pixel pointed at in the color
//           in hand.
// Params:   render  - render state
//           culture - the designs each nation wears and shows
//           editor  - the design editor
// Returns:  nothing
// Reads:    culture, editor
// Writes:   render.design_context, the insignia layers of
//           render.voxel_context.texture
// ----------------------------------------------------------------------------
static void
render_update_designs(Render *render,
                      const Culture *culture,
                      const Editor *editor)
{
    DesignContext *context = &render->design_context;

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            const s32 slot = DESIGN_TARGET_TABLE[target].slot;

            if (DESIGN_TARGET_TABLE[target].kind != DESIGN_KIND_VOXEL ||
                context->revision[target][nation] == culture->revision[target][nation])
            {
                continue;
            }

            context->revision[target][nation] = culture->revision[target][nation];

            render_upload_voxel_design(
                render,
                &culture->voxel[slot][nation],
                (u32)(slot * NATION_TYPE_COUNT + nation),
                &context->voxel.buffer[slot][nation],
                &context->voxel.capacity[slot][nation],
                &context->voxel.vertex_count[slot][nation]
            );
        }

        // The patterns, the insignia and the corner post, are blocks' faces.
        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            if (DESIGN_TARGET_TABLE[target].kind != DESIGN_KIND_PATTERN ||
                context->revision[target][nation] == culture->revision[target][nation])
            {
                continue;
            }

            const u8 *pixel = culture->pattern[DESIGN_TARGET_TABLE[target].slot][nation].pixel;
            const FaceType face_type = design_get_pattern_face(
                (DesignTarget)target,
                (NationType)nation
            );

            context->revision[target][nation] = culture->revision[target][nation];

            // The block textures are stored bottom row first, like the files.
            render_upload_texture_layer(
                render,
                render->voxel_context.texture,
                mesh_encode_face_texture_index(face_type) - 1u,
                PATTERN_DESIGN_SIZE,
                PATTERN_DESIGN_SIZE,
                pixel,
                true
            );

            // Only the generation in use can have changed. Blocks of the older ones
            // keep the layers they were built with.
            const FaceType generation_face = design_get_generation_face(
                (DesignTarget)target,
                (NationType)nation,
                culture->generation[target][nation]
            );

            render_upload_texture_layer(
                render,
                render->voxel_context.texture,
                mesh_encode_face_texture_index(generation_face) - 1u,
                PATTERN_DESIGN_SIZE,
                PATTERN_DESIGN_SIZE,
                pixel,
                true
            );
        }
    }

    if (!editor->is_open)
    {
        return;
    }

    if (
        editor_get_kind(editor) == DESIGN_KIND_VOXEL &&
        context->editor_revision != editor->revision
    )
    {
        context->editor_revision = editor->revision;

        render_upload_voxel_design(
            render, &editor->voxel, DESIGN_EDITOR_TEXTURE_LAYER,
            &context->editor_buffer, &context->editor_capacity, &context->editor_vertex_count
        );
    }

    if (
        editor_get_kind(editor) == DESIGN_KIND_PATTERN &&
        context->canvas_revision != editor->view_revision
    )
    {
        static PatternDesign canvas;

        context->canvas_revision = editor->view_revision;

        memcpy(&canvas, &editor->pattern, sizeof(canvas));

        if (editor->has_hover && editor->tool == EDITOR_TOOL_PAINT)
        {
            pattern_design_paint(
                &canvas,
                editor->hover[AXIS_X],
                editor->hover[AXIS_Y],
                editor->color
            );
        }

        render_upload_texture_layer(
            render, context->canvas_texture, 0,
            PATTERN_DESIGN_SIZE, PATTERN_DESIGN_SIZE, canvas.pixel, false
        );
    }
}

// Documented in src/app/render.h.
void
render_reload_designs(Render *render,
                      const Culture *culture)
{
    DesignContext *context = &render->design_context;

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            // No revision is ever below zero, so every design is uploaded again.
            context->revision[target][nation] = -1;

            if (DESIGN_TARGET_TABLE[target].kind != DESIGN_KIND_PATTERN)
            {
                continue;
            }

            // The blocks built with an older generation show its layer.
            for (s32 generation = 0; generation < culture->generation[target][nation]; ++generation)
            {
                const FaceType face = design_get_generation_face(
                    (DesignTarget)target,
                    (NationType)nation,
                    generation
                );

                render_upload_texture_layer(
                    render,
                    render->voxel_context.texture,
                    mesh_encode_face_texture_index(face) - 1u,
                    PATTERN_DESIGN_SIZE,
                    PATTERN_DESIGN_SIZE,
                    culture->pattern_generation[
                        DESIGN_TARGET_TABLE[target].slot
                    ][nation][generation].pixel,
                    true
                );
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_push_box_lines
// Purpose:  Adds the twelve edges of a box to the editor view's guide lines.
// Params:   render - render state
//           low    - lowest corner, in cells
//           high   - highest corner, in cells
//           color  - color of the lines
// Returns:  nothing
// Reads:    arguments only
// Writes:   render.design_context.line_vertex, line_vertex_count
// Notes:    A box that does not fit in the staging is dropped.
// ----------------------------------------------------------------------------
static void
render_push_box_lines(Render *render,
                      const Vec3 low,
                      const Vec3 high,
                      const Color color)
{
    DesignContext *context = &render->design_context;
    const f32 corner_x[2] = { low.x, high.x };
    const f32 corner_y[2] = { low.y, high.y };
    const f32 corner_z[2] = { low.z, high.z };

    if (context->line_vertex_count + 24 > DESIGN_LINE_VERTEX_CAPACITY)
    {
        return;
    }

    // Each edge joins two corners whose numbers differ in one bit: x, y or z.
    for (s32 corner = 0; corner < 8; ++corner)
    {
        for (s32 bit = 1; bit < 8; bit <<= 1)
        {
            if ((corner & bit) != 0)
            {
                continue;
            }

            const s32 ends[2] = { corner, corner | bit };

            for (s32 end = 0; end < 2; ++end)
            {
                DebugVertex *vertex = &context->line_vertex[context->line_vertex_count++];

                vertex->position[0] = corner_x[(ends[end] >> 0) & 1];
                vertex->position[1] = corner_y[(ends[end] >> 1) & 1];
                vertex->position[2] = corner_z[(ends[end] >> 2) & 1];
                vertex->color[0] = color.r;
                vertex->color[1] = color.g;
                vertex->color[2] = color.b;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: render_prepare_editor_guides
// Purpose:  Builds the editor view's guides: the edge of the volume a voxel design
//           can fill, and the side of the voxel (or of the head) the pointer is on,
//           lifted a little off it so that it shows over it. The side is pale while
//           a left click would put a new voxel against it, and red while a right
//           click held on it is about to erase its voxel. With Pick or Fill in hand
//           only the side of a filled voxel is shown: the voxel they start from.
// Params:   render - render state
//           editor - the design editor
// Returns:  nothing
// Reads:    editor.has_face, editor.face_cell, editor.face_direction,
//           editor.has_erase_hover, editor.is_erasing, editor.tool
// Writes:   render.design_context: line_vertex, line_vertex_count, face_vertex,
//           face_vertex_count
// ----------------------------------------------------------------------------
static void
render_prepare_editor_guides(Render *render,
                             const Editor *editor)
{
    // Pixels the highlight stands off the side it marks.
    const f32 lift = 0.2f;
    const f32 pixel = 1.0f / (f32)CELL_SIZE_IN_PIXELS;
    DesignContext *context = &render->design_context;

    context->line_vertex_count = 0;
    context->face_vertex_count = 0;

    render_push_box_lines(
        render,
        vec3_scale(
            pixel,
            vec3_make((f32)VOXEL_DESIGN_MIN_X, (f32)VOXEL_DESIGN_MIN_Y, (f32)VOXEL_DESIGN_MIN_Z)
        ),
        vec3_scale(
            pixel,
            vec3_make(
                (f32)(VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X),
                (f32)(VOXEL_DESIGN_MIN_Y + VOXEL_DESIGN_SIZE_Y),
                (f32)(VOXEL_DESIGN_MIN_Z + VOXEL_DESIGN_SIZE_Z)
            )
        ),
        color_make(0.35f, 0.40f, 0.46f, 1.0f)
    );

    if (!editor->has_face || (editor->tool != EDITOR_TOOL_PAINT && !editor->has_erase_hover))
    {
        return;
    }

    mesh_build_design_face(
        editor->face_cell[AXIS_X],
        editor->face_cell[AXIS_Y],
        editor->face_cell[AXIS_Z],
        editor->face_direction,
        lift,
        MESH_DESIGN_HIGHLIGHT_COLUMN,
        editor->is_erasing ? MESH_DESIGN_HIGHLIGHT_ERASE : MESH_DESIGN_HIGHLIGHT_PLACE,
        context->face_vertex
    );

    context->face_vertex_count = DESIGN_FACE_VERTEX_COUNT;
}

// ----------------------------------------------------------------------------
// Function: render_draw_editor_view
// Purpose:  Draws the editor's view of a voxel design into the work area: a figure
//           of the player's nation, with the design on its head at its slot, the
//           highlighted side the pointer is on and the guide lines, through the
//           editor's camera.
// Params:   render   - render state
//           pass     - render pass of the frame
//           commands - command buffer of the frame
//           editor   - the design editor
//           width    - drawable width in pixels
//           height   - drawable height in pixels
// Returns:  nothing
// Reads:    editor; EQUIPMENT_SLOT_HEIGHT; render.model_context,
//           render.design_context, render.pipeline, render.sampler
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
render_draw_editor_view(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Editor *editor,
                        const u32 width,
                        const u32 height)
{
    const DesignContext *context = &render->design_context;
    const ModelGpuTable *model = &render->model_context.model;
    const EditorLayout layout = editor_get_layout((f32)width, (f32)height);

    SDL_GPUViewport viewport;
    SDL_zero(viewport);
    viewport.x = layout.work.x;
    viewport.y = layout.work.y;
    viewport.w = layout.work.width;
    viewport.h = layout.work.height;
    viewport.max_depth = 1.0f;

    SDL_SetGPUViewport(pass, &viewport);

    // The editor's figure is seen up close, through no haze and in full light.
    CameraUniform camera;
    SDL_zero(camera);
    camera.light[0] = 1.0f;
    camera.light[1] = 1.0f;
    camera.light[2] = 1.0f;
    camera.projection = editor->projection_matrix;
    camera.view = editor->view_matrix;

    SDL_PushGPUVertexUniformData(commands, 0, &camera, sizeof(camera));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    // The figure stands so that its head slot is where the design stands.
    {
        SDL_GPUTextureSamplerBinding texture;
        SDL_zero(texture);
        texture.texture = render->model_context.texture;
        texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

        ObjectUniform object;
        object.model = mat4_translate(
            mat4_diagonal(1.0f),
            vec3_make(0.0f, 0.0f, -EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_HEAD])
        );

        LayerUniform layer;
        SDL_zero(layer);
        // The figure the design is shown on is a man of the tribe.
        const s32 figure = editor->nation_type * ACTOR_BODY_COUNT + ACTOR_BODY_MALE;

        layer.layer = model->texture_layer[figure];

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = model->buffer[figure];

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, model->vertex_count[figure], 1, 0, 0);
    }

    if (context->editor_buffer != NULL && context->editor_vertex_count > 0)
    {
        SDL_GPUTextureSamplerBinding texture;
        SDL_zero(texture);
        texture.texture = context->texture;
        texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

        ObjectUniform object;
        object.model = mat4_diagonal(1.0f);

        LayerUniform layer;
        SDL_zero(layer);
        layer.layer = DESIGN_EDITOR_TEXTURE_LAYER;

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = context->editor_buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, context->editor_vertex_count, 1, 0, 0);
    }

    // The highlight samples the spare column of the editor's layer.
    if (context->face_vertex_count > 0)
    {
        SDL_GPUTextureSamplerBinding texture;
        SDL_zero(texture);
        texture.texture = context->texture;
        texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

        ObjectUniform object;
        object.model = mat4_diagonal(1.0f);

        LayerUniform layer;
        SDL_zero(layer);
        layer.layer = DESIGN_EDITOR_TEXTURE_LAYER;

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = context->face_buffer.buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, context->face_vertex_count, 1, 0, 0);
    }

    if (context->line_vertex_count > 0)
    {
        ObjectUniform object;
        object.model = mat4_diagonal(1.0f);

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_DEBUG]);

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = context->line_buffer.buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, context->line_vertex_count, 1, 0, 0);
    }

    // The screen's panels and text are drawn across the whole drawable.
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.w = (f32)width;
    viewport.h = (f32)height;

    SDL_SetGPUViewport(pass, &viewport);
}

// Documented in src/app/render.h.
void
render_init(Render *render,
            const Platform *platform,
            const Control *control,
            const World *world)
{
    const SDL_GPUShaderFormat formats =
        SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV;

    (void)control;

    render->clear_color = RENDER_HAZE_COLOR;
    render->daylight = clock_get_daylight(clock_get_day_share(&world->clock));
    render->window = platform->window;

    render->device = SDL_CreateGPUDevice(formats, RENDER_DEBUG_MODE, NULL);

    if (render->device == NULL)
    {
        LOG_ERROR("Failed to create GPU device: %s", SDL_GetError());
    }

    assert(render->device != NULL && "SDL_CreateGPUDevice failed");

    if (!SDL_ClaimWindowForGPUDevice(render->device, render->window))
    {
        LOG_ERROR("Failed to claim SDL window for GPU device: %s", SDL_GetError());
        assert(0 && "Failed to claim SDL window for GPU device");
    }

    render->shader_format = SDL_GetGPUShaderFormats(render->device);

    render->depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

    if (!SDL_GPUTextureSupportsFormat(
        render->device,
        render->depth_format,
        SDL_GPU_TEXTURETYPE_2D,
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET
    ))
    {
        render->depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    }

    assert(SDL_GPUTextureSupportsFormat(
        render->device,
        render->depth_format,
        SDL_GPU_TEXTURETYPE_2D,
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET
    ));

    s32 width;
    s32 height;
    platform_get_framebuffer_size(platform, &width, &height);

    render_recreate_depth_texture(render, (u32)width, (u32)height);

    for (s32 pipeline_type = 0; pipeline_type < RENDER_PIPELINE_COUNT; ++pipeline_type)
    {
        const RenderPipelineRecord *record = &RENDER_PIPELINE_TABLE[pipeline_type];

        render->pipeline[pipeline_type] = render_create_pipeline(
            render,
            platform,
            (RenderPipelineType)pipeline_type
        );
        render->sampler[pipeline_type] = NULL;

        if (record->fragment_sampler_count > 0)
        {
            render->sampler[pipeline_type] = render_create_sampler(render, record->address_mode);
        }
    }

    render_init_staging(render);
    render_init_voxel_render(render, platform, world);
    render_init_skyline_render(render);
    render_init_sky_render(render);
    render_init_model_render(render, platform);
    render_init_text_render(render, platform);
    render_load_symbols(render, platform);

    // The designs are uploaded by render_update, as each culture revision is seen.
    render->design_context.texture = render_create_blank_texture(
        render, SDL_GPU_TEXTURETYPE_2D_ARRAY,
        MESH_DESIGN_TEXTURE_WIDTH, MESH_DESIGN_TEXTURE_HEIGHT, DESIGN_EDITOR_TEXTURE_LAYER + 1
    );
    render->design_context.canvas_texture = render_create_blank_texture(
        render, SDL_GPU_TEXTURETYPE_2D,
        PATTERN_DESIGN_SIZE, PATTERN_DESIGN_SIZE, 1
    );

    // Panels around text are sized by the font the text is drawn in.
    render->screen.measure_text = render_measure_text;
    render->screen.measure_context = render->text_context.font;

    debug_init(&render->debug, &render->memory, world);

    // The overlay's buffer holds every line the overlay has room for.
    render_create_dynamic_buffer(
        render, &render->debug_context.vertex_buffer,
        (size_t)render->debug.line.row_capacity * sizeof(DebugVertex), SDL_GPU_BUFFERUSAGE_VERTEX
    );

    LOG_INFO(
        "RENDER INIT: %.1f MB of %.1f MB",
        (double)render->memory.used / (1024.0 * 1024.0),
        (double)render->memory.capacity / (1024.0 * 1024.0)
    );
}

// Documented in src/app/render.h.
void
render_update(Render *render,
              const Control *control,
              const Menu *menu,
              const Title *title,
              const SaveList *saves,
              World *world,
              const Population *population,
              const Culture *culture,
              const Editor *editor,
              const FastForward *fast_forward,
              const f32 blend)
{
    SDL_GPUTexture *swapchain = NULL;
    Uint32 width = 0;
    Uint32 height = 0;
    const int is_editing = editor->is_open;
    const int is_editing_voxels = is_editing && editor_get_kind(editor) == DESIGN_KIND_VOXEL;
    const EditorLayout editor_layout = editor_get_layout(
        (f32)render->drawable_width,
        (f32)render->drawable_height
    );

    render->blend = f32_clamp(blend, 0.0f, 1.0f);
    render->screen.clock = &world->clock;
    render->screen.fast_forward = fast_forward;
    render->screen.title = title;
    render->screen.saves = saves;

    screen_update(
        &render->screen,
        control,
        menu,
        population,
        (f32)render->drawable_width,
        (f32)render->drawable_height,
        &render->debug,
        editor
    );

    if (render->debug.is_visible)
    {
        debug_update(&render->debug, world, population);
    }

    render_update_sector_meshes(render, world);
    render_update_sky(render, world);
    render_update_designs(render, culture, editor);

    render_prepare_panel_geometry(render);
    render_prepare_text_geometry(
        render,
        is_editing && !is_editing_voxels ? &editor_layout.canvas : NULL
    );

    if (is_editing_voxels)
    {
        render_prepare_editor_guides(render, editor);
    }

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);

    assert(commands != NULL);

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
        commands,
        render->window,
        &swapchain,
        &width,
        &height
    ))
    {
        LOG_ERROR("Failed to acquire swapchain texture: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        return;
    }

    if (swapchain == NULL || width == 0 || height == 0)
    {
        // A command buffer that acquired the swapchain must be submitted,
        // even when SDL reports that the drawable is temporarily unavailable.
        SDL_SubmitGPUCommandBuffer(commands);
        return;
    }

    if (width != render->drawable_width || height != render->drawable_height)
    {
        render_recreate_depth_texture(render, width, height);
    }

    // Nothing is drawn while no vertices are counted, so hidden lines cost no upload.
    // Lines before the first row to draw (the areas, with that option off) are
    // left out.
    const s32 debug_first_row = debug_get_first_line_row(&render->debug);
    const s32 debug_row_count = (
        render->debug.is_visible ? render->debug.line.row_count - debug_first_row : 0
    );

    render->debug_context.vertex_count = (u32)debug_row_count;

    if (debug_row_count > 0)
    {
        render_upload_dynamic_buffer(
            render,
            &render->debug_context.vertex_buffer,
            render->debug.line.vertex + debug_first_row,
            (size_t)debug_row_count * sizeof(DebugVertex),
            SDL_GPU_BUFFERUSAGE_VERTEX,
            commands
        );
    }

    if (is_editing_voxels)
    {
        render_upload_dynamic_buffer(
            render,
            &render->design_context.line_buffer,
            render->design_context.line_vertex,
            (size_t)render->design_context.line_vertex_count * sizeof(DebugVertex),
            SDL_GPU_BUFFERUSAGE_VERTEX,
            commands
        );

        render_upload_dynamic_buffer(
            render,
            &render->design_context.face_buffer,
            render->design_context.face_vertex,
            (size_t)render->design_context.face_vertex_count * sizeof(ModelVertex),
            SDL_GPU_BUFFERUSAGE_VERTEX,
            commands
        );
    }

    render_upload_dynamic_buffer(
        render,
        &render->ui_context.vertex_buffer,
        render->ui_context.vertex.vertex,
        (size_t)render->ui_context.vertex.row_count * sizeof(UiVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.vertex_buffer,
        render->text_context.vertex.vertex,
        (size_t)render->text_context.vertex.row_count * sizeof(TextVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.index_buffer,
        render->text_context.index.index,
        (size_t)render->text_context.index.row_count * sizeof(u32),
        SDL_GPU_BUFFERUSAGE_INDEX,
        commands
    );

    SDL_GPUColorTargetInfo color_target;
    SDL_zero(color_target);
    color_target.texture = swapchain;
    // The editor stands in for the world, on a backdrop of its own.
    const Color clear_color = is_editing ? RENDER_EDITOR_BACKDROP : render->clear_color;

    color_target.clear_color.r = clear_color.r;
    color_target.clear_color.g = clear_color.g;
    color_target.clear_color.b = clear_color.b;
    color_target.clear_color.a = clear_color.a;
    color_target.load_op = SDL_GPU_LOADOP_CLEAR;
    color_target.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depth_target;
    SDL_zero(depth_target);
    depth_target.texture = render->depth_texture;
    depth_target.clear_depth = 1.0f;
    depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
    depth_target.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth_target.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth_target.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth_target.cycle = true;

    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &color_target, 1, &depth_target);

    assert(pass != NULL);

    if (is_editing_voxels)
    {
        render_draw_editor_view(render, pass, commands, editor, width, height);
    }
    else if (!is_editing)
    {
        render_draw_sky(render, pass, commands, control);
        render_draw_debug(render, pass, commands, control);
        render_draw_voxels(render, pass, commands, control);
        render_draw_skyline(render, pass, commands, control);
        render_draw_models(render, pass, commands, control, population);
        render_draw_held_blocks(render, pass, commands, control, population);
        render_draw_items(render, pass, commands, control, world);
        render_draw_equipment(render, pass, commands, control, population);
        render_draw_ladders(render, pass, commands, control, world);
        render_draw_ships(render, pass, commands, control, population);
        render_draw_hoverbikes(render, pass, commands, control, population);
        render_draw_projectiles(render, pass, commands, control, population);
    }

    render_draw_panels(render, pass, commands, width, height);
    render_draw_text(render, pass, commands, width, height);

    SDL_EndGPURenderPass(pass);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU frame submission failed: %s", SDL_GetError());
        assert(0 && "GPU frame submission failed");
    }
}

// Documented in src/app/render.h.
void
render_update_fast_forward(Render *render,
                           const FastForward *fast_forward,
                           const World *world)
{
    SDL_GPUTexture *swapchain = NULL;
    Uint32 width = 0;
    Uint32 height = 0;

    screen_update_fast_forward(
        &render->screen,
        fast_forward,
        &world->clock,
        (f32)render->drawable_width,
        (f32)render->drawable_height
    );

    render_prepare_panel_geometry(render);
    render_prepare_text_geometry(render, NULL);

    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render->device);

    assert(commands != NULL);

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
        commands,
        render->window,
        &swapchain,
        &width,
        &height
    ))
    {
        LOG_ERROR("Failed to acquire swapchain texture: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        return;
    }

    if (swapchain == NULL || width == 0 || height == 0)
    {
        SDL_SubmitGPUCommandBuffer(commands);
        return;
    }

    if (width != render->drawable_width || height != render->drawable_height)
    {
        render_recreate_depth_texture(render, width, height);
    }

    render_upload_dynamic_buffer(
        render,
        &render->ui_context.vertex_buffer,
        render->ui_context.vertex.vertex,
        (size_t)render->ui_context.vertex.row_count * sizeof(UiVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.vertex_buffer,
        render->text_context.vertex.vertex,
        (size_t)render->text_context.vertex.row_count * sizeof(TextVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.index_buffer,
        render->text_context.index.index,
        (size_t)render->text_context.index.row_count * sizeof(u32),
        SDL_GPU_BUFFERUSAGE_INDEX,
        commands
    );

    SDL_GPUColorTargetInfo color_target;
    SDL_zero(color_target);
    color_target.texture = swapchain;
    color_target.clear_color.a = 1.0f;
    color_target.load_op = SDL_GPU_LOADOP_CLEAR;
    color_target.store_op = SDL_GPU_STOREOP_STORE;

    // The text pipelines are made for a pass with depth, though they do not use it.
    SDL_GPUDepthStencilTargetInfo depth_target;
    SDL_zero(depth_target);
    depth_target.texture = render->depth_texture;
    depth_target.clear_depth = 1.0f;
    depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
    depth_target.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth_target.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth_target.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth_target.cycle = true;

    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &color_target, 1, &depth_target);

    assert(pass != NULL);

    render_draw_panels(render, pass, commands, width, height);
    render_draw_text(render, pass, commands, width, height);

    SDL_EndGPURenderPass(pass);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU frame submission failed: %s", SDL_GetError());
        assert(0 && "GPU frame submission failed");
    }
}

// Documented in src/app/render.h.
void
render_quit(Render *render)
{
    TextContext *text = &render->text_context;

    if (render->device == NULL)
    {
        return;
    }

    SDL_WaitForGPUIdle(render->device);

    for (s32 row = 0; row < text->cache.row_count; ++row)
    {
        TTF_DestroyText(text->cache.ttf_text[row]);
        text->cache.ttf_text[row] = NULL;
    }

    text->cache.row_count = 0;

    memset(&text->batch, 0, sizeof(text->batch));
    memset(&text->vertex, 0, sizeof(text->vertex));
    memset(&text->index, 0, sizeof(text->index));

    if (text->engine != NULL)
    {
        TTF_DestroyGPUTextEngine(text->engine);
    }

    if (text->font != NULL)
    {
        TTF_CloseFont(text->font);
    }

    if (text->large_font != NULL)
    {
        TTF_CloseFont(text->large_font);
    }

    text->engine = NULL;
    text->font = NULL;
    text->large_font = NULL;

    if (TTF_WasInit())
    {
        TTF_Quit();
    }

    for (s32 row = 0; row < WORLD_AREA_IN_SECTORS; ++row)
    {
        if (render->voxel_context.sector.buffer[row] != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->voxel_context.sector.buffer[row]);
            render->voxel_context.sector.buffer[row] = NULL;
        }
    }

    for (s32 row = 0; row < BLOCK_TYPE_COUNT; ++row)
    {
        if (render->voxel_context.block.buffer[row] != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->voxel_context.block.buffer[row]);
            render->voxel_context.block.buffer[row] = NULL;
        }
    }

    for (s32 row = 0; row < ACTOR_MODEL_COUNT; ++row)
    {
        if (render->model_context.model.buffer[row] != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->model_context.model.buffer[row]);
            render->model_context.model.buffer[row] = NULL;
        }
    }

    for (s32 row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        if (render->model_context.item_model.buffer[row] != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->model_context.item_model.buffer[row]);
            render->model_context.item_model.buffer[row] = NULL;
        }
    }

    for (s32 slot = 0; slot < DESIGN_VOXEL_SLOT_COUNT; ++slot)
    {
        for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
        {
            if (render->design_context.voxel.buffer[slot][row] != NULL)
            {
                SDL_ReleaseGPUBuffer(
                    render->device,
                    render->design_context.voxel.buffer[slot][row]
                );
                render->design_context.voxel.buffer[slot][row] = NULL;
            }
        }
    }

    if (render->design_context.editor_buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->design_context.editor_buffer);
        render->design_context.editor_buffer = NULL;
    }

    if (render->design_context.texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->design_context.texture);
        render->design_context.texture = NULL;
    }

    if (render->design_context.canvas_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->design_context.canvas_texture);
        render->design_context.canvas_texture = NULL;
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        if (render->text_context.symbol_texture[nation] != NULL)
        {
            SDL_ReleaseGPUTexture(render->device, render->text_context.symbol_texture[nation]);
            render->text_context.symbol_texture[nation] = NULL;
        }
    }

    render_release_dynamic_buffer(render, &render->design_context.line_buffer);
    render_release_dynamic_buffer(render, &render->design_context.face_buffer);

    if (render->sky_context.buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->sky_context.buffer);
        render->sky_context.buffer = NULL;
    }

    if (render->sky_context.cloud_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->sky_context.cloud_texture);
        render->sky_context.cloud_texture = NULL;
    }

    if (render->skyline_context.buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->skyline_context.buffer);
        render->skyline_context.buffer = NULL;
    }

    if (render->model_context.ship_buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->model_context.ship_buffer);
        render->model_context.ship_buffer = NULL;
    }

    if (render->model_context.ladder_buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->model_context.ladder_buffer);
        render->model_context.ladder_buffer = NULL;
    }

    render_release_dynamic_buffer(render, &render->debug_context.vertex_buffer);
    render_release_dynamic_buffer(render, &render->ui_context.vertex_buffer);
    render_release_dynamic_buffer(render, &text->vertex_buffer);
    render_release_dynamic_buffer(render, &text->index_buffer);

    if (render->upload_transfer != NULL)
    {
        SDL_ReleaseGPUTransferBuffer(render->device, render->upload_transfer);
        render->upload_transfer = NULL;
    }

    // The staging tables go with the renderer's block.
    memory_arena_quit(&render->memory);

    for (s32 row = 0; row < RENDER_PIPELINE_COUNT; ++row)
    {
        if (render->pipeline[row] != NULL)
        {
            SDL_ReleaseGPUGraphicsPipeline(render->device, render->pipeline[row]);
            render->pipeline[row] = NULL;
        }
    }

    if (render->voxel_context.texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->voxel_context.texture);
        render->voxel_context.texture = NULL;
    }

    if (render->model_context.texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.texture);
        render->model_context.texture = NULL;
    }

    if (render->model_context.item_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.item_texture);
        render->model_context.item_texture = NULL;
    }

    if (render->model_context.hoverbike_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.hoverbike_texture);
        render->model_context.hoverbike_texture = NULL;
    }

    if (render->model_context.hoverbike_buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->model_context.hoverbike_buffer);
        render->model_context.hoverbike_buffer = NULL;
    }

    if (render->model_context.ship_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.ship_texture);
        render->model_context.ship_texture = NULL;
    }

    if (render->model_context.ladder_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.ladder_texture);
        render->model_context.ladder_texture = NULL;
    }

    if (render->depth_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->depth_texture);
        render->depth_texture = NULL;
    }

    for (s32 row = 0; row < RENDER_PIPELINE_COUNT; ++row)
    {
        if (render->sampler[row] != NULL)
        {
            SDL_ReleaseGPUSampler(render->device, render->sampler[row]);
            render->sampler[row] = NULL;
        }
    }

    debug_quit(&render->debug);

    SDL_ReleaseWindowFromGPUDevice(render->device, render->window);
    SDL_DestroyGPUDevice(render->device);

    render->device = NULL;
    render->window = NULL;
}
