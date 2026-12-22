#include "app/render.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "app/agent.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/held_block.h"
#include "app/mesh.h"
#include "core/geometry.h"
#include "core/log.h"

#define RENDER_PATH_CAPACITY 1024
#define RENDER_NAME_CAPACITY 64
#define RENDER_DYNAMIC_CAPACITY_MIN 256
#define RENDER_FONT_SIZE 22.0f
#define RENDER_LARGE_FONT_SIZE 48.0f
#define RENDER_SECTOR_REBUILDS_PER_FRAME 4
#define RENDER_BYTES_PER_PIXEL 4
#define RENDER_MEMORY_BYTES ((size_t)72 << 20)
#define RENDER_TEXT_GLYPH_CAPACITY (SCREEN_LABEL_CAPACITY * SCREEN_LABEL_TEXT_CAPACITY)
#define RENDER_TEXT_VERTEX_CAPACITY (4 * RENDER_TEXT_GLYPH_CAPACITY + 4)
#define RENDER_TEXT_INDEX_CAPACITY (6 * RENDER_TEXT_GLYPH_CAPACITY + 6)
#define RENDER_TEXT_BATCH_CAPACITY (RENDER_TEXT_GLYPH_CAPACITY + 1)
#define RENDER_UI_VERTEX_CAPACITY (SCREEN_PANEL_CAPACITY * 6)
#define RENDER_BUFFER_STEP 65536u
#define RENDER_BODY_HEIGHT 0.28125f
#define RENDER_PROJECTILE_LENGTH 0.40f
#define RENDER_PROJECTILE_WIDTH 0.07f
#define RENDER_PROJECTILE_BLOCK BLOCK_TYPE_CAUTION1

#ifdef NDEBUG
#define RENDER_DEBUG_MODE false
#else
#define RENDER_DEBUG_MODE true
#endif

static const Color RENDER_EDITOR_BACKDROP = { 0.08f, 0.09f, 0.11f, 1.0f };

static const Color RENDER_HAZE_COLOR = { 0.025f, 0.027f, 0.034f, 1.0f };

static const f64 RENDER_CLOUD_DRIFT_SPEED[2][2] =
{
    { 0.0032, 0.0011 },
    { 0.0019, -0.0007 }
};

static const SkyVertex RENDER_SKY_TRIANGLE[3] =
{
    { { -1.0f, -1.0f } },
    { {  3.0f, -1.0f } },
    { { -1.0f,  3.0f } }
};

typedef struct CameraUniform
{
    Mat4 projection;
    Mat4 view;
    f32 haze_color[4];
    f32 haze_range[4];
    f32 light[4];
} CameraUniform;

typedef struct SkyUniform
{
    f32 cloud_bright[4];
    f32 cloud_dark[4];
    f32 horizon[4];
    f32 drift[4];
} SkyUniform;

typedef struct ObjectUniform
{
    Mat4 model;
} ObjectUniform;

typedef struct LayerUniform
{
    s32 layer;
    s32 padding[3];
} LayerUniform;

const RenderPipelineRecord RENDER_PIPELINE_RECORD[RENDER_PIPELINE_COUNT] =
{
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

const RenderVertexAttributeRecord RENDER_VERTEX_ATTRIBUTE_RECORD[RENDER_VERTEX_ATTRIBUTE_COUNT] =
{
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

static SDL_GPUGraphicsPipeline *
render_create_pipeline(const Render *render,
                       const Platform *platform,
                       const RenderPipelineType pipeline_type)
{
    const RenderPipelineRecord *record = &RENDER_PIPELINE_RECORD[pipeline_type];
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
    for (s32 index = 0; index < RENDER_VERTEX_ATTRIBUTE_COUNT; ++index)
    {
        const RenderVertexAttributeRecord *attribute = &RENDER_VERTEX_ATTRIBUTE_RECORD[index];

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

    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    SDL_EndGPUCopyPass(copy);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU mesh upload submission failed: %s", SDL_GetError());
        assert(0 && "GPU mesh upload submission failed");
    }
}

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

static void
render_load_model_file(Render *render,
                       const Platform *platform,
                       const char *relative_path,
                       SDL_GPUBuffer **buffer,
                       u32 *vertex_count)
{
    ModelVertexList *vertex = &render->model_context.vertex;
    char path[RENDER_PATH_CAPACITY];

    platform_resolve_path(platform, relative_path, path, sizeof(path));

    if (!mesh_load_model(path, vertex))
    {
        LOG_ERROR("Failed to load model %s: %s", relative_path, SDL_GetError());
        assert(0 && "Failed to load model");
    }

    *vertex_count = (u32)vertex->count;
    *buffer = render_create_static_buffer(
        render,
        vertex->vertex,
        (size_t)vertex->count * sizeof(ModelVertex)
    );
}

static void
render_load_model_data(Render *render,
                       const Platform *platform,
                       const s32 model_index)
{
    ActorModel *model = &render->model_context.model[model_index];
    char relative_path[RENDER_PATH_CAPACITY];

    SDL_snprintf(
        relative_path,
        sizeof(relative_path),
        "assets/model/actor_%s.obj",
        ACTOR_BODY_FILE_NAME[model_index % ACTOR_BODY_COUNT]
    );

    model->texture_layer = model_index;

    render_load_model_file(
        render,
        platform,
        relative_path,
        &model->mesh.buffer,
        &model->mesh.vertex_count
    );
}

static void
render_load_items(Render *render,
                  const Platform *platform)
{
    GpuMesh *item_model = render->model_context.item_model;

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
            &item_model[item_type].buffer,
            &item_model[item_type].vertex_count
        );
    }
}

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

    static const char *const immigrant_name_array[1] = { "immigrant_ship" };

    render->model_context.immigrant_ship_texture = render_create_texture_array(
        render, platform,
        SHIP_TEXTURE_SIZE, SHIP_TEXTURE_SIZE, 1,
        "immigrant_ship", immigrant_name_array,
        true
    );

    render_load_model_file(
        render, platform, "assets/model/immigrant_ship.obj",
        &render->model_context.immigrant_ship_buffer,
        &render->model_context.immigrant_ship_vertex_count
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

static void
render_init_staging(Render *render)
{
    MemoryArena *memory = &render->memory;
    TextContext *text = &render->text_context;

    memory_arena_init(memory, "render", RENDER_MEMORY_BYTES);

    sector_quad_list_init(&render->voxel_context.quad, memory, MESH_SECTOR_QUAD_CAPACITY);
    voxel_vertex_list_init(
        &render->voxel_context.vertex,
        memory,
        MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD
    );
    model_vertex_list_init(
        &render->model_context.vertex,
        memory,
        MESH_MODEL_VERTEX_CAPACITY,
        MESH_MODEL_SOURCE_CAPACITY
    );

    text->vertex.vertex = (TextVertex *)memory_arena_push(
        memory,
        sizeof(TextVertex),
        RENDER_TEXT_VERTEX_CAPACITY
    );
    text->vertex.capacity = RENDER_TEXT_VERTEX_CAPACITY;
    text->index.index = (u32 *)memory_arena_push(memory, sizeof(u32), RENDER_TEXT_INDEX_CAPACITY);
    text->index.capacity = RENDER_TEXT_INDEX_CAPACITY;
    text->batch.batch = (DrawBatch *)memory_arena_push(
        memory,
        sizeof(DrawBatch),
        RENDER_TEXT_BATCH_CAPACITY
    );
    text->batch.capacity = RENDER_TEXT_BATCH_CAPACITY;

    render->ui_context.vertex.vertex = (UiVertex *)memory_arena_push(
        memory,
        sizeof(UiVertex),
        RENDER_UI_VERTEX_CAPACITY
    );
    render->ui_context.vertex.capacity = RENDER_UI_VERTEX_CAPACITY;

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

        context->sector[sector_index].vertex_count = (u32)context->vertex.count;

        render_upload_mesh(
            render, &context->sector[sector_index].buffer, &context->sector[sector_index].capacity,
            context->vertex.vertex, (size_t)context->vertex.count * sizeof(VoxelVertex)
        );
    }

    for (s32 block_type = 0; block_type < BLOCK_TYPE_COUNT; ++block_type)
    {
        context->block[block_type].buffer = NULL;
        context->block[block_type].vertex_count = 0;

        if (block_type == BLOCK_TYPE_NONE)
        {
            continue;
        }

        mesh_build_block_quads((BlockType)block_type, &context->quad);
        mesh_build_sector_vertices(&context->quad, &context->vertex);

        context->block[block_type].vertex_count = (u32)context->vertex.count;
        context->block[block_type].buffer = render_create_static_buffer(
            render,
            context->vertex.vertex,
            (size_t)context->vertex.count * sizeof(VoxelVertex)
        );
    }
}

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

        context->sector[sector_index].vertex_count = (u32)context->vertex.count;

        render_upload_mesh(
            render, &context->sector[sector_index].buffer, &context->sector[sector_index].capacity,
            context->vertex.vertex, (size_t)context->vertex.count * sizeof(VoxelVertex)
        );
    }
}

static void
render_init_skyline_render(Render *render)
{
    static SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT];

    mesh_build_skyline(vertex);

    render->skyline_context.vertex_count = MESH_SKYLINE_VERTEX_COUNT;
    render->skyline_context.buffer = render_create_static_buffer(render, vertex, sizeof(vertex));
}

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
            const f64 drift = seconds * RENDER_CLOUD_DRIFT_SPEED[layer][axis];

            render->cloud_drift[layer * 2 + axis] = (f32)(drift - SDL_floor(drift));
        }
    }
}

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

    for (s32 index = 0; index < SCREEN_LABEL_CAPACITY; ++index)
    {
        TextCache *cache = &context->cache[index];

        cache->ttf_text = TTF_CreateText(context->engine, context->font, "", 0);
        cache->text[0] = '\0';
        cache->is_large = false;

        if (cache->ttf_text == NULL)
        {
            LOG_ERROR("Failed to create SDL_ttf text: %s", SDL_GetError());
        }

        assert(cache->ttf_text != NULL);
    }

    context->cache_count = SCREEN_LABEL_CAPACITY;
}

static void
render_prepare_text_geometry(Render *render,
                             const MenuRect *canvas)
{
    TextContext *context = &render->text_context;
    TextVertexList *vertex = &context->vertex;
    TextIndexList *index = &context->index;
    DrawBatchList *batch = &context->batch;

    vertex->count = 0;
    index->count = 0;
    batch->count = 0;

    if (canvas != NULL)
    {
        static const f32 corner_u[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
        static const f32 corner_v[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        static const u32 corner_index[6] = { 0, 1, 2, 0, 2, 3 };

        for (s32 corner = 0; corner < 4; ++corner)
        {
            TextVertex *text_vertex = &vertex->vertex[vertex->count++];

            text_vertex->position[0] = canvas->x + corner_u[corner] * canvas->width;
            text_vertex->position[1] = canvas->y + corner_v[corner] * canvas->height;
            text_vertex->uv[0] = corner_u[corner];
            text_vertex->uv[1] = corner_v[corner];
        }

        for (s32 element = 0; element < 6; ++element)
        {
            index->index[index->count++] = corner_index[element];
        }

        batch->batch[0] = (DrawBatch) {
            .index_count = 6,
            .texture = render->design_context.canvas_texture
        };
        batch->count = 1;
    }

    for (s32 symbol_index = 0; symbol_index < render->screen.symbol_count; ++symbol_index)
    {
        static const f32 corner_u[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
        static const f32 corner_v[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        static const u32 corner_index[6] = { 0, 1, 2, 0, 2, 3 };
        const ScreenSymbol *symbol = &render->screen.symbol[symbol_index];
        const s32 vertex_offset = vertex->count;
        const u32 first_index = (u32)index->count;

        memory_require_room("text vertex", vertex->count + 4, vertex->capacity);
        memory_require_room("text index", index->count + 6, index->capacity);
        memory_require_room("text batch", batch->count + 1, batch->capacity);

        for (s32 corner = 0; corner < 4; ++corner)
        {
            TextVertex *text_vertex = &vertex->vertex[vertex->count++];

            text_vertex->position[0] = symbol->x + corner_u[corner] * symbol->size;
            text_vertex->position[1] = symbol->y + corner_v[corner] * symbol->size;
            text_vertex->uv[0] = corner_u[corner];
            text_vertex->uv[1] = corner_v[corner];
        }

        for (s32 element = 0; element < 6; ++element)
        {
            index->index[index->count++] = corner_index[element];
        }

        batch->batch[batch->count++] = (DrawBatch) {
            .index_count = 6,
            .first_index = first_index,
            .vertex_offset = vertex_offset,
            .texture = context->symbol_texture[symbol->nation]
        };
    }

    for (s32 label_index = 0; label_index < render->screen.label_count; ++label_index)
    {
        const ScreenLabel *label = &render->screen.label[label_index];
        TextCache *cache = &context->cache[label_index];
        TTF_Text *text = cache->ttf_text;

        if (strcmp(cache->text, label->text) != 0)
        {
            if (!TTF_SetTextString(text, label->text, 0))
            {
                LOG_ERROR("Failed to update SDL_ttf text: %s", SDL_GetError());
                assert(0 && "Failed to update SDL_ttf text");
            }

            strcpy(cache->text, label->text);
        }

        if (cache->is_large != label->is_large)
        {
            if (!TTF_SetTextFont(
                text,
                label->is_large ? context->large_font : context->font
            ))
            {
                LOG_ERROR("Failed to change SDL_ttf font: %s", SDL_GetError());
                assert(0 && "Failed to change SDL_ttf font");
            }

            cache->is_large = label->is_large;
        }

        f32 label_x = label->x;

        if (label->is_right_aligned)
        {
            int text_width = 0;

            TTF_GetTextSize(text, &text_width, NULL);

            label_x -= (f32)text_width;
        }

        TTF_GPUAtlasDrawSequence *sequence = TTF_GetGPUTextDrawData(text);

        if (sequence == NULL && label->text[0] != '\0')
        {
            LOG_ERROR("Failed to generate SDL_ttf geometry: %s", SDL_GetError());
            assert(0 && "Failed to generate SDL_ttf geometry");
        }

        for (; sequence != NULL; sequence = sequence->next)
        {
            const s32 vertex_offset = vertex->count;
            const u32 first_index = (u32)index->count;

            assert(sequence->atlas_texture != NULL);
            assert(sequence->image_type != TTF_IMAGE_SDF);
            assert(sequence->num_vertices >= 0 && sequence->num_indices >= 0);

            memory_require_room(
                "text vertex",
                vertex->count + sequence->num_vertices,
                vertex->capacity
            );

            for (s32 element = 0; element < sequence->num_vertices; ++element)
            {
                TextVertex *text_vertex = &vertex->vertex[vertex->count++];

                text_vertex->position[0] = label_x + sequence->xy[element].x;
                text_vertex->position[1] = label->y - sequence->xy[element].y;
                text_vertex->uv[0] = sequence->uv[element].x;
                text_vertex->uv[1] = sequence->uv[element].y;
            }

            memory_require_room(
                "text index",
                index->count + sequence->num_indices,
                index->capacity
            );

            for (s32 element = 0; element < sequence->num_indices; ++element)
            {
                assert(sequence->indices[element] >= 0);

                index->index[index->count++] = (u32)sequence->indices[element];
            }

            memory_require_room("text batch", batch->count + 1, batch->capacity);

            batch->batch[batch->count++] = (DrawBatch) {
                .index_count = (u32)sequence->num_indices,
                .first_index = first_index,
                .vertex_offset = vertex_offset,
                .texture = sequence->atlas_texture
            };
        }
    }
}

static void
render_prepare_panel_geometry(Render *render)
{
    const s32 panel_count = render->screen.panel_count;
    UiVertexList *vertex = &render->ui_context.vertex;

    memory_require_room("panel vertex", panel_count * 6, vertex->capacity);

    vertex->count = 0;

    for (s32 panel_index = 0; panel_index < panel_count; ++panel_index)
    {
        const ScreenPanel *panel = &render->screen.panel[panel_index];
        const f32 left = panel->x;
        const f32 top = panel->y;
        const f32 right = left + panel->width;
        const f32 bottom = top + panel->height;
        const f32 corner_x[6] = { left, right, right, left, right, left };
        const f32 corner_y[6] = { top, top, bottom, top, bottom, bottom };
        const s32 corner_of[6] = { 0, 1, 2, 0, 2, 3 };

        for (s32 corner = 0; corner < 6; ++corner)
        {
            UiVertex *ui_vertex = &vertex->vertex[vertex->count++];

            ui_vertex->position[0] = corner_x[corner];
            ui_vertex->position[1] = corner_y[corner];
            const Color color = panel->corner[corner_of[corner]];

            ui_vertex->color[0] = color.r;
            ui_vertex->color[1] = color.g;
            ui_vertex->color[2] = color.b;
            ui_vertex->color[3] = color.a;
        }
    }
}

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

static void
render_draw_voxels(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const Control *control)
{
    const GpuMesh *sector = render->voxel_context.sector;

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

        if (sector[sector_index].buffer == NULL || sector[sector_index].vertex_count == 0)
        {
            continue;
        }

        ObjectUniform object;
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
        binding.buffer = sector[sector_index].buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, sector[sector_index].vertex_count, 1, 0, 0);
    }
}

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

static Vec3
render_blend_point(const Render *render,
                   const Vec3 previous,
                   const Vec3 current)
{
    return vec3_lerp(previous, current, render->blend);
}

static f32
render_blend_yaw(const Render *render,
                 const f32 previous,
                 const f32 current)
{
    return previous + angle_get_shortest_delta(previous, current) * render->blend;
}

static Vec3
render_get_actor_position(const Render *render,
                          const Agent *agent)
{
    return render_blend_point(render, agent->previous_position, agent->position);
}

static f32
render_get_actor_yaw(const Render *render,
                     const Agent *agent)
{
    return render_blend_yaw(render, agent->previous_yaw, agent->movement_yaw);
}

static void
render_draw_models(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const Control *control,
                   const Population *population)
{
    const ActorModel *model = render->model_context.model;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->model_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        const s32 model_index = agent->nation_type * ACTOR_BODY_COUNT + ACTOR_BODY_OF(
            agent->gender,
            agent->is_child
        );
        const int is_dead = agent->condition != AGENT_CONDITION_ALIVE;
        Vec3 position = render_get_actor_position(render, agent);

        if (is_dead)
        {
            position.z += RENDER_BODY_HEIGHT - agent->collider_radius.z;
        }

        ObjectUniform object;
        object.model = mat4_translate(mat4_diagonal(1.0f), position);
        object.model = mat4_rotate(
            object.model,
            f32_to_radians(render_get_actor_yaw(render, agent)),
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
        layer.layer = model[model_index].texture_layer;

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = model[model_index].mesh.buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, model[model_index].mesh.vertex_count, 1, 0, 0);
    }
}

static void
render_draw_held_blocks(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Control *control,
                        const Population *population)
{
    const GpuMesh *block = render->voxel_context.block;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SECTOR]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->voxel_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SECTOR];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];
        const BlockType block_type = agent->held_block;

        if (block_type == BLOCK_TYPE_NONE || agent->condition != AGENT_CONDITION_ALIVE)
        {
            continue;
        }

        ObjectUniform object;
        const Vec3 drawn = render_get_actor_position(render, agent);
        const Vec3 center = vec3_add(
            held_block_get_center(agent),
            vec3_subtract(drawn, agent->position)
        );

        object.model = mat4_translate(mat4_diagonal(1.0f), center);
        object.model = mat4_rotate(
            object.model,
            f32_to_radians(render_get_actor_yaw(render, agent)),
            vec3_make(0.0f, 0.0f, 1.0f)
        );
        object.model = mat4_translate(object.model, vec3_make(-0.5f, -0.5f, -0.5f));

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = block[block_type].buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, block[block_type].vertex_count, 1, 0, 0);
    }
}

static void
render_draw_items(const Render *render,
                  SDL_GPURenderPass *pass,
                  SDL_GPUCommandBuffer *commands,
                  const Control *control,
                  const World *world)
{
    const GpuMesh *item_model = render->model_context.item_model;
    const WorldItemList *items = &world->item;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->model_context.item_texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    for (s32 index = 0; index < items->count; ++index)
    {
        const ItemType item_type = items->entry[index].item.type;

        ObjectUniform object;
        object.model = mat4_translate(mat4_diagonal(1.0f), items->entry[index].position);

        LayerUniform layer;
        SDL_zero(layer);
        layer.layer = item_get_texture_layer(&items->entry[index].item);

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = item_model[item_type].buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, item_model[item_type].vertex_count, 1, 0, 0);
    }
}

static void
render_draw_equipment(const Render *render,
                      SDL_GPURenderPass *pass,
                      SDL_GPUCommandBuffer *commands,
                      const Control *control,
                      const Population *population)
{
    const GpuMesh *item_model = render->model_context.item_model;

    const DesignContext *design = &render->design_context;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.sampler = render->sampler[RENDER_PIPELINE_MODEL];

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (
            agent->id == control->actor_id ||
            agent->condition != AGENT_CONDITION_ALIVE
        )
        {
            continue;
        }

        for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
        {
            const Item *item = equipment_get_worn(agent, (EquipmentSlot)slot);

            if (item == NULL)
            {
                continue;
            }

            ObjectUniform object;
            object.model = mat4_translate(
                mat4_diagonal(1.0f),
                vec3_add(
                    render_get_actor_position(render, agent),
                    vec3_make(0.0f, 0.0f, EQUIPMENT_SLOT_HEIGHT[slot])
                )
            );
            object.model = mat4_rotate(
                object.model,
                f32_to_radians(render_get_actor_yaw(render, agent)),
                vec3_make(0.0f, 0.0f, 1.0f)
            );

            const DesignTarget target = design_get_item_target(item->type);
            const int is_designed = target != DESIGN_TARGET_COUNT;
            const s32 design_slot = is_designed ? DESIGN_TARGET_RECORD[target].slot : 0;
            const NationType nation = agent->nation_type;

            if (is_designed && nation >= NATION_TYPE_COUNT)
            {
                continue;
            }

            SDL_GPUBuffer *buffer = (
                is_designed
                    ? design->voxel[design_slot][nation].buffer
                    : item_model[item->type].buffer
            );
            const u32 vertex_count = (
                is_designed
                    ? design->voxel[design_slot][nation].vertex_count
                    : item_model[item->type].vertex_count
            );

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

static void
render_draw_ships(const Render *render,
                  SDL_GPURenderPass *pass,
                  SDL_GPUCommandBuffer *commands,
                  const Control *control,
                  const Population *population)
{
    const ModelContext *context = &render->model_context;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const Ship *ship = &population->ship[nation];
        const ShipPhase phase = (ShipPhase)ship->phase;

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
            render_blend_point(render, ship->previous_position, ship->position),
            ship->yaw
        );
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const ImmigrantShip *ship = &population->immigrant_ship[nation];

        if (ship->phase == SHIP_PHASE_AWAY)
        {
            continue;
        }

        render_draw_ship_model(
            render,
            pass,
            commands,
            context->immigrant_ship_texture,
            0,
            context->immigrant_ship_buffer,
            context->immigrant_ship_vertex_count,
            render_blend_point(render, ship->previous_position, ship->position),
            ship->yaw
        );
    }
}

static void
render_draw_projectiles(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Control *control,
                        const Population *population)
{
    const GpuMesh *block = render->voxel_context.block;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_SECTOR]);

    SDL_GPUTextureSamplerBinding texture;
    SDL_zero(texture);
    texture.texture = render->voxel_context.texture;
    texture.sampler = render->sampler[RENDER_PIPELINE_SECTOR];

    SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);

    SDL_GPUBufferBinding binding;
    SDL_zero(binding);
    binding.buffer = block[RENDER_PROJECTILE_BLOCK].buffer;

    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);

    for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
    {
        const Projectile *projectile = &population->projectile[slot];

        if (!projectile->is_active)
        {
            continue;
        }

        const f32 vx = projectile->velocity.x;
        const f32 vy = projectile->velocity.y;
        const f32 vz = projectile->velocity.z;
        const f32 across = f32_square_root(vx * vx + vy * vy);

        ObjectUniform object;
        const f32 behind = (1.0f - render->blend) * FIXED_FRAME_TIME_32;

        object.model = mat4_translate(
            mat4_diagonal(1.0f),
            vec3_make(
                projectile->position.x - vx * behind,
                projectile->position.y - vy * behind,
                projectile->position.z - vz * behind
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
        SDL_DrawGPUPrimitives(pass, block[RENDER_PROJECTILE_BLOCK].vertex_count, 1, 0, 0);
    }
}

static void
render_draw_hoverbikes(const Render *render,
                       SDL_GPURenderPass *pass,
                       SDL_GPUCommandBuffer *commands,
                       const Control *control,
                       const Population *population)
{
    const ModelContext *context = &render->model_context;

    render_push_camera(render, commands, control);

    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        const Hoverbike *hoverbike = &population->hoverbike[slot];

        if (!hoverbike->is_active)
        {
            continue;
        }

        const Vec3 position = render_blend_point(
            render,
            hoverbike->previous_position,
            hoverbike->position
        );
        const f32 yaw = render_blend_yaw(
            render,
            hoverbike->previous_yaw,
            hoverbike->yaw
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

        if (!hoverbike->has_rider)
        {
            continue;
        }

        const int is_unloading = hoverbike->phase == HOVERBIKE_PHASE_UNLOADING;
        const int is_boarding = is_unloading && hoverbike->passenger_id != AGENT_ID_NONE;
        const Vec3 rider = render_blend_point(
            render,
            hoverbike->previous_rider_position,
            hoverbike->rider_position
        );

        const Agent *passenger = agent_list_find(
            &population->agents,
            hoverbike->passenger_id
        );
        const s32 rider_model = (
            NATION_TYPE_NONE * ACTOR_BODY_COUNT +
            (
                passenger != NULL
                    ? passenger->gender
                    : GENDER_MALE
            )
        );

        render_draw_ship_model(
            render, pass, commands, context->texture, context->model[rider_model].texture_layer,
            context->model[rider_model].mesh.buffer, context->model[rider_model].mesh.vertex_count,
            rider, is_boarding ? yaw - 90.0f : is_unloading ? yaw + 90.0f : yaw
        );
    }
}

static void
render_draw_ladders(const Render *render,
                    SDL_GPURenderPass *pass,
                    SDL_GPUCommandBuffer *commands,
                    const Control *control,
                    const World *world)
{
    static const f32 ladder_yaw[DIRECTION_UP] = { 90.0f, 270.0f, 180.0f, 0.0f };
    const LadderList *ladder = &world->ladder;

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

    for (s32 index = 0; index < ladder->count; ++index)
    {
        const Ladder *entry = &ladder->ladder[index];

        for (s32 z = entry->z_min; z < entry->z_max; ++z)
        {
            ObjectUniform object;

            object.model = mat4_translate(
                mat4_diagonal(1.0f),
                vec3_make((f32)entry->x + 0.5f, (f32)entry->y + 0.5f, (f32)z)
            );
            object.model = mat4_rotate(
                object.model,
                f32_to_radians(ladder_yaw[entry->direction]),
                vec3_make(0.0f, 0.0f, 1.0f)
            );

            SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
            SDL_DrawGPUPrimitives(pass, render->model_context.ladder_vertex_count, 1, 0, 0);
        }
    }
}

static void
render_draw_panels(const Render *render,
                   SDL_GPURenderPass *pass,
                   SDL_GPUCommandBuffer *commands,
                   const u32 width,
                   const u32 height)
{
    const UiContext *context = &render->ui_context;

    if (context->vertex.count == 0)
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
    SDL_DrawGPUPrimitives(pass, (u32)context->vertex.count, 1, 0, 0);
}

static void
render_draw_text(const Render *render,
                 SDL_GPURenderPass *pass,
                 SDL_GPUCommandBuffer *commands,
                 const u32 width,
                 const u32 height)
{
    const TextContext *context = &render->text_context;
    const DrawBatchList *batch = &context->batch;

    if (batch->count == 0)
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

    for (s32 index = 0; index < batch->count; ++index)
    {
        SDL_GPUTextureSamplerBinding texture;

        SDL_zero(texture);
        texture.texture = batch->batch[index].texture;
        texture.sampler = render->sampler[RENDER_PIPELINE_TEXT];

        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);
        SDL_DrawGPUIndexedPrimitives(
            pass,
            batch->batch[index].index_count,
            1,
            batch->batch[index].first_index,
            batch->batch[index].vertex_offset,
            0
        );
    }
}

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
    ModelVertexList *vertex = &render->model_context.vertex;

    mesh_build_voxel_design(design, vertex);
    mesh_build_voxel_design_texels(design, texels);

    *vertex_count = (u32)vertex->count;

    render_upload_mesh(
        render,
        buffer,
        capacity,
        vertex->vertex,
        (size_t)vertex->count * sizeof(ModelVertex)
    );

    render_upload_texture_layer(
        render, render->design_context.texture, layer,
        MESH_DESIGN_TEXTURE_WIDTH, MESH_DESIGN_TEXTURE_HEIGHT, texels, false
    );
}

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
            const s32 slot = DESIGN_TARGET_RECORD[target].slot;

            if (DESIGN_TARGET_RECORD[target].kind != DESIGN_KIND_VOXEL ||
                context->revision[target][nation] == culture->revision[target][nation])
            {
                continue;
            }

            context->revision[target][nation] = culture->revision[target][nation];

            render_upload_voxel_design(
                render,
                &culture->voxel[slot][nation],
                (u32)(slot * NATION_TYPE_COUNT + nation),
                &context->voxel[slot][nation].buffer,
                &context->voxel[slot][nation].capacity,
                &context->voxel[slot][nation].vertex_count
            );
        }

        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            if (DESIGN_TARGET_RECORD[target].kind != DESIGN_KIND_PATTERN ||
                context->revision[target][nation] == culture->revision[target][nation])
            {
                continue;
            }

            const u8 *pixel = culture->pattern[DESIGN_TARGET_RECORD[target].slot][nation].pixel;
            const FaceType face_type = design_get_pattern_face(
                (DesignTarget)target,
                (NationType)nation
            );

            context->revision[target][nation] = culture->revision[target][nation];

            render_upload_texture_layer(
                render,
                render->voxel_context.texture,
                mesh_encode_face_texture_index(face_type) - 1u,
                PATTERN_DESIGN_SIZE,
                PATTERN_DESIGN_SIZE,
                pixel,
                true
            );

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

void
render_reload_designs(Render *render,
                      const Culture *culture)
{
    DesignContext *context = &render->design_context;

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            context->revision[target][nation] = -1;

            if (DESIGN_TARGET_RECORD[target].kind != DESIGN_KIND_PATTERN)
            {
                continue;
            }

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
                        DESIGN_TARGET_RECORD[target].slot
                    ][nation][generation].pixel,
                    true
                );
            }
        }
    }
}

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

static void
render_prepare_editor_guides(Render *render,
                             const Editor *editor)
{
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

static void
render_draw_editor_view(const Render *render,
                        SDL_GPURenderPass *pass,
                        SDL_GPUCommandBuffer *commands,
                        const Editor *editor,
                        const u32 width,
                        const u32 height)
{
    const DesignContext *context = &render->design_context;
    const ActorModel *model = render->model_context.model;
    const EditorLayout layout = editor_get_layout((f32)width, (f32)height);

    SDL_GPUViewport viewport;
    SDL_zero(viewport);
    viewport.x = layout.work.x;
    viewport.y = layout.work.y;
    viewport.w = layout.work.width;
    viewport.h = layout.work.height;
    viewport.max_depth = 1.0f;

    SDL_SetGPUViewport(pass, &viewport);

    CameraUniform camera;
    SDL_zero(camera);
    camera.light[0] = 1.0f;
    camera.light[1] = 1.0f;
    camera.light[2] = 1.0f;
    camera.projection = editor->projection_matrix;
    camera.view = editor->view_matrix;

    SDL_PushGPUVertexUniformData(commands, 0, &camera, sizeof(camera));
    SDL_BindGPUGraphicsPipeline(pass, render->pipeline[RENDER_PIPELINE_MODEL]);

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
        const s32 figure = editor->nation_type * ACTOR_BODY_COUNT + ACTOR_BODY_MALE;

        layer.layer = model[figure].texture_layer;

        SDL_PushGPUVertexUniformData(commands, 1, &object, sizeof(object));
        SDL_PushGPUFragmentUniformData(commands, 0, &layer, sizeof(layer));

        SDL_GPUBufferBinding binding;
        SDL_zero(binding);
        binding.buffer = model[figure].mesh.buffer;

        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, model[figure].mesh.vertex_count, 1, 0, 0);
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

    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.w = (f32)width;
    viewport.h = (f32)height;

    SDL_SetGPUViewport(pass, &viewport);
}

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
        const RenderPipelineRecord *record = &RENDER_PIPELINE_RECORD[pipeline_type];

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

    render->design_context.texture = render_create_blank_texture(
        render, SDL_GPU_TEXTURETYPE_2D_ARRAY,
        MESH_DESIGN_TEXTURE_WIDTH, MESH_DESIGN_TEXTURE_HEIGHT, DESIGN_EDITOR_TEXTURE_LAYER + 1
    );
    render->design_context.canvas_texture = render_create_blank_texture(
        render, SDL_GPU_TEXTURETYPE_2D,
        PATTERN_DESIGN_SIZE, PATTERN_DESIGN_SIZE, 1
    );

    render->screen.measure_text = render_measure_text;
    render->screen.measure_context = render->text_context.font;

    debug_init(&render->debug, &render->memory, world);

    render_create_dynamic_buffer(
        render, &render->debug_context.vertex_buffer,
        (size_t)render->debug.line.capacity * sizeof(DebugVertex), SDL_GPU_BUFFERUSAGE_VERTEX
    );

    LOG_INFO(
        "RENDER INIT: %.1f MB of %.1f MB",
        (double)render->memory.used / (1024.0 * 1024.0),
        (double)render->memory.capacity / (1024.0 * 1024.0)
    );
}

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
        SDL_SubmitGPUCommandBuffer(commands);
        return;
    }

    if (width != render->drawable_width || height != render->drawable_height)
    {
        render_recreate_depth_texture(render, width, height);
    }

    const s32 debug_first_vertex = debug_get_first_line_vertex(&render->debug);
    const s32 debug_vertex_count = (
        render->debug.is_visible ? render->debug.line.count - debug_first_vertex : 0
    );

    render->debug_context.vertex_count = (u32)debug_vertex_count;

    if (debug_vertex_count > 0)
    {
        render_upload_dynamic_buffer(
            render,
            &render->debug_context.vertex_buffer,
            render->debug.line.vertex + debug_first_vertex,
            (size_t)debug_vertex_count * sizeof(DebugVertex),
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
        (size_t)render->ui_context.vertex.count * sizeof(UiVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.vertex_buffer,
        render->text_context.vertex.vertex,
        (size_t)render->text_context.vertex.count * sizeof(TextVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.index_buffer,
        render->text_context.index.index,
        (size_t)render->text_context.index.count * sizeof(u32),
        SDL_GPU_BUFFERUSAGE_INDEX,
        commands
    );

    SDL_GPUColorTargetInfo color_target;
    SDL_zero(color_target);
    color_target.texture = swapchain;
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
        (size_t)render->ui_context.vertex.count * sizeof(UiVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.vertex_buffer,
        render->text_context.vertex.vertex,
        (size_t)render->text_context.vertex.count * sizeof(TextVertex),
        SDL_GPU_BUFFERUSAGE_VERTEX,
        commands
    );

    render_upload_dynamic_buffer(
        render,
        &render->text_context.index_buffer,
        render->text_context.index.index,
        (size_t)render->text_context.index.count * sizeof(u32),
        SDL_GPU_BUFFERUSAGE_INDEX,
        commands
    );

    SDL_GPUColorTargetInfo color_target;
    SDL_zero(color_target);
    color_target.texture = swapchain;
    color_target.clear_color.a = 1.0f;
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

    render_draw_panels(render, pass, commands, width, height);
    render_draw_text(render, pass, commands, width, height);

    SDL_EndGPURenderPass(pass);

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        LOG_ERROR("GPU frame submission failed: %s", SDL_GetError());
        assert(0 && "GPU frame submission failed");
    }
}

void
render_quit(Render *render)
{
    TextContext *text = &render->text_context;

    if (render->device == NULL)
    {
        return;
    }

    SDL_WaitForGPUIdle(render->device);

    for (s32 index = 0; index < text->cache_count; ++index)
    {
        TTF_DestroyText(text->cache[index].ttf_text);
        text->cache[index].ttf_text = NULL;
    }

    text->cache_count = 0;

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

    for (s32 sector_index = 0; sector_index < WORLD_AREA_IN_SECTORS; ++sector_index)
    {
        if (render->voxel_context.sector[sector_index].buffer != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->voxel_context.sector[sector_index].buffer);
            render->voxel_context.sector[sector_index].buffer = NULL;
        }
    }

    for (s32 block_type = 0; block_type < BLOCK_TYPE_COUNT; ++block_type)
    {
        if (render->voxel_context.block[block_type].buffer != NULL)
        {
            SDL_ReleaseGPUBuffer(render->device, render->voxel_context.block[block_type].buffer);
            render->voxel_context.block[block_type].buffer = NULL;
        }
    }

    for (s32 model_index = 0; model_index < ACTOR_MODEL_COUNT; ++model_index)
    {
        if (render->model_context.model[model_index].mesh.buffer != NULL)
        {
            SDL_ReleaseGPUBuffer(
                render->device,
                render->model_context.model[model_index].mesh.buffer
            );
            render->model_context.model[model_index].mesh.buffer = NULL;
        }
    }

    for (s32 item_type = 0; item_type < ITEM_TYPE_COUNT; ++item_type)
    {
        if (render->model_context.item_model[item_type].buffer != NULL)
        {
            SDL_ReleaseGPUBuffer(
                render->device,
                render->model_context.item_model[item_type].buffer
            );
            render->model_context.item_model[item_type].buffer = NULL;
        }
    }

    for (s32 slot = 0; slot < DESIGN_VOXEL_SLOT_COUNT; ++slot)
    {
        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            if (render->design_context.voxel[slot][nation].buffer != NULL)
            {
                SDL_ReleaseGPUBuffer(
                    render->device,
                    render->design_context.voxel[slot][nation].buffer
                );
                render->design_context.voxel[slot][nation].buffer = NULL;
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

    if (render->model_context.immigrant_ship_buffer != NULL)
    {
        SDL_ReleaseGPUBuffer(render->device, render->model_context.immigrant_ship_buffer);
        render->model_context.immigrant_ship_buffer = NULL;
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

    memory_arena_quit(&render->memory);

    for (s32 pipeline_type = 0; pipeline_type < RENDER_PIPELINE_COUNT; ++pipeline_type)
    {
        if (render->pipeline[pipeline_type] != NULL)
        {
            SDL_ReleaseGPUGraphicsPipeline(render->device, render->pipeline[pipeline_type]);
            render->pipeline[pipeline_type] = NULL;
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

    if (render->model_context.immigrant_ship_texture != NULL)
    {
        SDL_ReleaseGPUTexture(render->device, render->model_context.immigrant_ship_texture);
        render->model_context.immigrant_ship_texture = NULL;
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

    for (s32 pipeline_type = 0; pipeline_type < RENDER_PIPELINE_COUNT; ++pipeline_type)
    {
        if (render->sampler[pipeline_type] != NULL)
        {
            SDL_ReleaseGPUSampler(render->device, render->sampler[pipeline_type]);
            render->sampler[pipeline_type] = NULL;
        }
    }

    debug_quit(&render->debug);

    SDL_ReleaseWindowFromGPUDevice(render->device, render->window);
    SDL_DestroyGPUDevice(render->device);

    render->device = NULL;
    render->window = NULL;
}
