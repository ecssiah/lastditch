// ============================================================================
// File:    src/app/culture.c
// Layer:   app
// Purpose: Implementation of the tribes' cultures declared in app/culture.h.
// ============================================================================

#include "app/culture.h"

#include <string.h>

#include <SDL3/SDL.h>

#include "core/log.h"

// Builds the path of the template of a nation's design for a target.
static void
culture_get_template_path(const DesignTarget target,
                          const NationType nation_type,
                          const char *asset_directory,
                          char *path,
                          const size_t path_capacity)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    SDL_snprintf(
        path, path_capacity,
        record->kind == DESIGN_KIND_VOXEL ? "%sdesigns/%s_%s.ldv" : "%stextures/block/%s_%s.png",
        asset_directory, record->template_name, NATION_TYPE_NAME[nation_type]
    );
}

// Finds the voxel design a nation has adopted for a target. Returns the design, or NULL when the
// target's designs are not voxel designs.
VoxelDesign *
culture_get_voxel_design(Culture *culture,
                         const DesignTarget target,
                         const NationType nation_type)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    return record->kind == DESIGN_KIND_VOXEL ? &culture->voxel[record->slot][nation_type] : NULL;
}

// Finds the pattern a nation has adopted for a target. Returns the pattern, or NULL when the
// target's designs are not patterns.
PatternDesign *
culture_get_pattern_design(Culture *culture,
                           const DesignTarget target,
                           const NationType nation_type)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    return (
        record->kind == DESIGN_KIND_PATTERN
            ? &culture->pattern[record->slot][nation_type]
            : NULL
    );
}

// Reads the template of a nation's design for a target into voxel or pattern, whichever the target
// uses; the other may be NULL. Returns true when the template could be read.
int
culture_load_template(const DesignTarget target,
                      const NationType nation_type,
                      const char *asset_directory,
                      VoxelDesign *voxel,
                      PatternDesign *pattern)
{
    char path[CULTURE_PATH_CAPACITY];

    culture_get_template_path(target, nation_type, asset_directory, path, sizeof(path));

    const int is_loaded = DESIGN_TARGET_TABLE[target].kind == DESIGN_KIND_VOXEL
        ? voxel != NULL && voxel_design_load(voxel, path)
        : pattern != NULL && pattern_design_load(pattern, path);

    if (!is_loaded)
    {
        LOG_ERROR("Failed to load design template %s: %s", path, SDL_GetError());
    }

    return is_loaded;
}

// Gives every nation the template of every design. Returns true when every template could be read.
// A design whose template could not be read is left empty.
int
culture_init(Culture *culture,
             const char *asset_directory)
{
    int is_complete = true;

    memset(culture, 0, sizeof(*culture));

    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            is_complete = culture_load_template(
                (DesignTarget)target, (NationType)nation, asset_directory,
                culture_get_voxel_design(culture, (DesignTarget)target, (NationType)nation),
                culture_get_pattern_design(culture, (DesignTarget)target, (NationType)nation)
            ) && is_complete;

            const PatternDesign *pattern = culture_get_pattern_design(
                culture,
                (DesignTarget)target,
                (NationType)nation
            );

            if (pattern != NULL)
            {
                memcpy(
                    &culture->pattern_generation[DESIGN_TARGET_TABLE[target].slot][nation][0],
                    pattern,
                    sizeof(*pattern)
                );
            }

            culture->revision[target][nation] = 1;
        }
    }

    LOG_INFO("CULTURE INIT");

    return is_complete;
}

// Makes a design a nation's own for a target, in place of the one it had, and counts up the
// design's revision.
void
culture_adopt(Culture *culture,
              const DesignTarget target,
              const NationType nation_type,
              const VoxelDesign *voxel,
              const PatternDesign *pattern)
{
    VoxelDesign *own_voxel = culture_get_voxel_design(culture, target, nation_type);
    PatternDesign *own_pattern = culture_get_pattern_design(culture, target, nation_type);

    if (own_voxel != NULL && voxel != NULL)
    {
        memcpy(own_voxel, voxel, sizeof(*own_voxel));
        voxel_design_compact(own_voxel);
    }

    if (own_pattern != NULL && pattern != NULL)
    {
        memcpy(own_pattern, pattern, sizeof(*own_pattern));
        memcpy(
            &culture->pattern_generation[DESIGN_TARGET_TABLE[target].slot][nation_type][
                culture->generation[target][nation_type]
            ],
            pattern,
            sizeof(*own_pattern)
        );
    }

    culture->revision[target][nation_type] += 1;
}

// Writes a nation's design for a target to the target's save file. Returns true when the file was
// written.
int
culture_save(Culture *culture,
             const DesignTarget target,
             const NationType nation_type,
             const char *save_directory)
{
    char path[CULTURE_PATH_CAPACITY];

    SDL_snprintf(path, sizeof(path), "%s%s", save_directory, DESIGN_TARGET_TABLE[target].save_name);

    const VoxelDesign *voxel = culture_get_voxel_design(culture, target, nation_type);
    const PatternDesign *pattern = culture_get_pattern_design(culture, target, nation_type);
    const int is_saved = (
        voxel != NULL
            ? voxel_design_save(voxel, path)
            : (pattern != NULL && pattern_design_save(pattern, path))
    );

    if (is_saved)
    {
        LOG_INFO("Saved design: %s", path);
    }
    else
    {
        LOG_ERROR("Failed to save design %s: %s", path, SDL_GetError());
    }

    return is_saved;
}

// Adopts the design saved for a target, if there is one, as a nation's. Returns true when a saved
// design was read and adopted; the nation keeps the design it had otherwise.
int
culture_load_saved(Culture *culture,
                   const DesignTarget target,
                   const NationType nation_type,
                   const char *save_directory)
{
    // Both kinds of design are too big for the stack; one of them is read at a time.
    static VoxelDesign voxel;
    static PatternDesign pattern;
    char path[CULTURE_PATH_CAPACITY];

    SDL_snprintf(path, sizeof(path), "%s%s", save_directory, DESIGN_TARGET_TABLE[target].save_name);

    if (SDL_GetPathInfo(path, NULL) == false)
    {
        return false;
    }

    const int is_loaded = DESIGN_TARGET_TABLE[target].kind == DESIGN_KIND_VOXEL
        ? voxel_design_load(&voxel, path)
        : pattern_design_load(&pattern, path);

    if (!is_loaded)
    {
        LOG_ERROR("Failed to load saved design %s: %s", path, SDL_GetError());

        return false;
    }

    culture_adopt(culture, target, nation_type, &voxel, &pattern);

    LOG_INFO("Loaded saved design: %s", path);

    return true;
}

// Retires the generation of a pattern now in use, so that the next design adopted starts a new
// generation and leaves the retired one as it is. A nation that has used all of its generations
// stays on the last. Returns true when a new generation was started.
int
culture_begin_generation(Culture *culture,
                         const DesignTarget target,
                         const NationType nation_type)
{
    if (
        DESIGN_TARGET_TABLE[target].kind != DESIGN_KIND_PATTERN ||
        culture->generation[target][nation_type] >= DESIGN_GENERATION_CAPACITY - 1
    )
    {
        return false;
    }

    culture->generation[target][nation_type] += 1;

    return true;
}

// Finds the block a nation builds one of its patterns into now: the generation of its insignia or
// its corner post in use. Returns the block of the generation.
BlockType
culture_get_pattern_block(const Culture *culture,
                          const DesignTarget target,
                          const NationType nation_type)
{
    return design_get_generation_block(
        target,
        nation_type,
        culture->generation[target][nation_type]
    );
}

// Finds the block that carries a nation's insignia on its four sides. Returns
// BLOCK_TYPE_INSIGNIA_<nation>. The insignia block types are listed in block_types.def in
// NationType order.
BlockType
culture_get_insignia_block_type(const NationType nation_type)
{
    return (BlockType)(BLOCK_TYPE_INSIGNIA_BEAR + nation_type);
}
