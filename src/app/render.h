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

typedef struct DynamicGpuBuffer
{
    SDL_GPUBuffer *buffer;
    SDL_GPUTransferBuffer *transfer;
    size_t capacity;
} DynamicGpuBuffer;

typedef struct GpuMesh
{
    SDL_GPUBuffer *buffer;
    u32 capacity;
    u32 vertex_count;
} GpuMesh;

typedef struct ActorModel
{
    s32 texture_layer;
    GpuMesh mesh;
} ActorModel;

typedef struct TextCache
{
    TTF_Text *ttf_text;
    char text[SCREEN_LABEL_TEXT_CAPACITY];
    u8 is_large;
} TextCache;

typedef struct DrawBatch
{
    u32 index_count;
    u32 first_index;
    s32 vertex_offset;
    SDL_GPUTexture *texture;
} DrawBatch;

typedef struct DrawBatchList
{
    DrawBatch *batch;
    s32 count;
    s32 capacity;
} DrawBatchList;

typedef struct TextVertexList
{
    TextVertex *vertex;
    s32 count;
    s32 capacity;
} TextVertexList;

typedef struct TextIndexList
{
    u32 *index;
    s32 count;
    s32 capacity;
} TextIndexList;

typedef struct DebugContext
{
    DynamicGpuBuffer vertex_buffer;
    u32 vertex_count;
} DebugContext;

typedef struct VoxelContext
{
    SDL_GPUTexture *texture;
    GpuMesh sector[WORLD_AREA_IN_SECTORS];
    GpuMesh block[BLOCK_TYPE_COUNT];
    SectorQuadList quad;
    VoxelVertexList vertex;
} VoxelContext;

typedef struct SkylineContext
{
    SDL_GPUBuffer *buffer;
    u32 vertex_count;
} SkylineContext;

typedef struct SkyContext
{
    SDL_GPUBuffer *buffer;
    SDL_GPUTexture *cloud_texture;
} SkyContext;

typedef struct ModelContext
{
    SDL_GPUTexture *texture;
    ActorModel model[ACTOR_MODEL_COUNT];
    SDL_GPUTexture *item_texture;
    GpuMesh item_model[ITEM_TYPE_COUNT];
    SDL_GPUTexture *ladder_texture;
    SDL_GPUBuffer *ladder_buffer;
    u32 ladder_vertex_count;
    SDL_GPUTexture *ship_texture;
    SDL_GPUBuffer *ship_buffer;
    u32 ship_vertex_count;
    SDL_GPUTexture *immigrant_ship_texture;
    SDL_GPUBuffer *immigrant_ship_buffer;
    u32 immigrant_ship_vertex_count;
    SDL_GPUTexture *hoverbike_texture;
    SDL_GPUBuffer *hoverbike_buffer;
    u32 hoverbike_vertex_count;
    ModelVertexList vertex;
} ModelContext;

#define DESIGN_LINE_VERTEX_CAPACITY 32
#define DESIGN_FACE_VERTEX_COUNT 6
#define DESIGN_EDITOR_TEXTURE_LAYER (DESIGN_VOXEL_SLOT_COUNT * NATION_TYPE_COUNT)

typedef struct DesignContext
{
    SDL_GPUTexture *texture;
    GpuMesh voxel[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    s32 revision[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];
    SDL_GPUBuffer *editor_buffer;
    u32 editor_capacity;
    u32 editor_vertex_count;
    s32 editor_revision;
    SDL_GPUTexture *canvas_texture;
    s32 canvas_revision;
    DynamicGpuBuffer line_buffer;
    u32 line_vertex_count;
    DebugVertex line_vertex[DESIGN_LINE_VERTEX_CAPACITY];
    DynamicGpuBuffer face_buffer;
    u32 face_vertex_count;
    ModelVertex face_vertex[DESIGN_FACE_VERTEX_COUNT];
} DesignContext;

typedef struct UiVertexList
{
    UiVertex *vertex;
    s32 count;
    s32 capacity;
} UiVertexList;

typedef struct UiContext
{
    DynamicGpuBuffer vertex_buffer;
    UiVertexList vertex;
} UiContext;

typedef struct TextContext
{
    DynamicGpuBuffer vertex_buffer;
    DynamicGpuBuffer index_buffer;
    TTF_Font *font;
    TTF_Font *large_font;
    TTF_TextEngine *engine;
    TextCache cache[SCREEN_LABEL_CAPACITY];
    s32 cache_count;
    DrawBatchList batch;
    TextVertexList vertex;
    TextIndexList index;
    SDL_GPUTexture *symbol_texture[NATION_TYPE_COUNT];
} TextContext;

#define RENDER_VERTEX_ATTRIBUTE_COUNT 15

typedef enum RenderPipelineType
{
    RENDER_PIPELINE_SKY,
    RENDER_PIPELINE_DEBUG,
    RENDER_PIPELINE_SECTOR,
    RENDER_PIPELINE_SKYLINE,
    RENDER_PIPELINE_MODEL,
    RENDER_PIPELINE_UI,
    RENDER_PIPELINE_TEXT,
    RENDER_PIPELINE_COUNT
} RenderPipelineType;

typedef struct RenderPipelineRecord
{
    const char *shader_name;
    SDL_GPUPrimitiveType primitive_type;
    u32 vertex_pitch;
    int depth_enabled;
    int cull_enabled;
    int blend_enabled;
    u32 fragment_sampler_count;
    u32 vertex_uniform_count;
    u32 fragment_uniform_count;
    SDL_GPUSamplerAddressMode address_mode;
} RenderPipelineRecord;

typedef struct RenderVertexAttributeRecord
{
    RenderPipelineType pipeline_type;
    u32 location;
    SDL_GPUVertexElementFormat format;
    u32 offset;
} RenderVertexAttributeRecord;

extern const RenderPipelineRecord RENDER_PIPELINE_RECORD[RENDER_PIPELINE_COUNT];

extern const RenderVertexAttributeRecord
    RENDER_VERTEX_ATTRIBUTE_RECORD[RENDER_VERTEX_ATTRIBUTE_COUNT];

typedef struct Render
{
    MemoryArena memory;
    SDL_GPUTransferBuffer *upload_transfer;
    u32 upload_capacity;
    Debug debug;
    Screen screen;
    Color clear_color;
    Daylight daylight;
    f32 blend;
    f32 cloud_drift[4];
    SDL_Window *window;
    SDL_GPUDevice *device;
    SDL_GPUTexture *depth_texture;
    SDL_GPUTextureFormat depth_format;
    SDL_GPUShaderFormat shader_format;
    u32 drawable_width;
    u32 drawable_height;
    SDL_GPUGraphicsPipeline *pipeline[RENDER_PIPELINE_COUNT];
    SDL_GPUSampler *sampler[RENDER_PIPELINE_COUNT];
    DebugContext debug_context;
    VoxelContext voxel_context;
    SkylineContext skyline_context;
    SkyContext sky_context;
    ModelContext model_context;
    UiContext ui_context;
    TextContext text_context;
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
