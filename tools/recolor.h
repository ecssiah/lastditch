// ============================================================================
// File:    tools/recolor.h
// Layer:   tool
// Purpose: The generator of textures made by recoloring another: every colored
//          texel takes a new color at its own brightness, and the greys and the
//          black are kept. A recoloring is data, a RecolorRecord.
// ============================================================================

#ifndef TOOL_RECOLOR_H
#define TOOL_RECOLOR_H

#include "core/types.h"
#include "tool.h"

// ----------------------------------------------------------------------------
// Record:  RecolorRecord
// Purpose: One texture made from another: the row type of RECOLOR_TABLE.
// ----------------------------------------------------------------------------
typedef struct RecolorRecord
{
    // Name of the texture made, as asked for on the command line.
    const char *name;

    // Texture read, relative to the assets directory.
    const char *source;

    // Texture written, relative to the assets directory.
    const char *target;

    // Color the brightest red of the source becomes, before the gain.
    ToolColor color;

    // Least spread between a texel's channels for it to count as colored: those
    // nearer grey, as the eyes and the unused texels are, keep as they are.
    s32 grey_spread;

    // Factor every new color is multiplied by.
    f64 gain;
} RecolorRecord;

// ----------------------------------------------------------------------------
// Function: recolor_generate
// Purpose:  Reads the source texture, gives every colored texel the new color
//           scaled by its red over the brightest red of the texture, and writes
//           the target. Alpha is kept.
// Params:   recolor         - the recoloring
//           asset_directory - the assets directory read and written
// Returns:  nothing
// Reads:    recolor, the source texture
// Writes:   the target texture
// ----------------------------------------------------------------------------
void recolor_generate(const RecolorRecord *recolor,
                      const char *asset_directory);

#endif
