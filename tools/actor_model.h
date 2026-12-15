// ============================================================================
// File:    tools/actor_model.h
// Layer:   tool
// Purpose: The generator of the actors' bodies: a model for each body, men's,
//          women's, boys' and girls', and a texture of each tribe's look to fit it. A body is data,
//          an ActorBodyRecord: a stack of boxes, square about the vertical axis or
//          nearly, from its feet to the top of its head, on the pixel grid of the
//          blocks. Every face that shows gets a swatch of the texture of its own,
//          one texel to a pixel, so that the eyes can be painted on the front of
//          the head alone.
//
//          The model shader does no lighting, so the shading is painted in, as on
//          the models of tools/box_model.h: lightest on top, darker on the sides
//          facing along Y than along X, darkest underneath, and a little lighter
//          up the body than at its feet. Agents face +X.
// ============================================================================

#ifndef TOOL_ACTOR_MODEL_H
#define TOOL_ACTOR_MODEL_H

#include "core/types.h"
#include "tool.h"

// ----------------------------------------------------------------------------
// Constants: actor model limits
// Purpose:   The most a body can have of each part. Its texture is
//            ACTOR_TEXTURE_SIZE on a side.
// ----------------------------------------------------------------------------
// Faces that show on a body, after its ledges are cut into strips.
#define ACTOR_MODEL_FACE_CAPACITY 128

// ----------------------------------------------------------------------------
// Macro:   ACTOR_LAYER
// Purpose: Write an ActorLayerRecord: a box reaching half_x to the front and back,
//          half_y to either side, from z0 to z1, in pixels.
// ----------------------------------------------------------------------------
#define ACTOR_LAYER(half_x, half_y, z0, z1) { (half_x), (half_y), (z0), (z1) }

// ----------------------------------------------------------------------------
// Record:  ActorLayerRecord
// Purpose: One box of a body's stack, centered on the vertical axis.
// ----------------------------------------------------------------------------
typedef struct ActorLayerRecord
{
    // Half its depth, from the middle to the front, in pixels.
    s32 half_x;

    // Half its width, from the middle to either side, in pixels.
    s32 half_y;

    // Its bottom, in pixels from the actor's center.
    s32 z0;

    // Its top, in pixels from the actor's center.
    s32 z1;
} ActorLayerRecord;

// ----------------------------------------------------------------------------
// Record:  ActorBodyRecord
// Purpose: Row type of ACTOR_BODY_TABLE: one body, written as
//          model/actor_<name>.obj and, for each look, textures/actor/<look>_<name>.png.
//          Each layer of the stack must be no smaller than the one beside it along
//          both axes, or no larger along both, so that the ledge between them is a
//          frame of strips.
// ----------------------------------------------------------------------------
typedef struct ActorBodyRecord
{
    // Name of the body, as its files are named.
    const char *name;

    // The stack of boxes, from the feet up.
    const ActorLayerRecord *layers;

    // Number of layers.
    s32 layer_count;

    // Height of the bottom of the eyes, in pixels from the actor's center. The eyes
    // are painted on the front of the layer that holds them.
    s32 eye_z;
} ActorBodyRecord;

// ----------------------------------------------------------------------------
// Record:  ActorLookRecord
// Purpose: Row type of ACTOR_LOOK_TABLE: the color of a look, painted on the sides
//          facing along X, the rest shaded from it.
// ----------------------------------------------------------------------------
typedef struct ActorLookRecord
{
    // Name of the look, as its texture files begin.
    const char *name;

    // Color of the sides facing along X.
    ToolColor color;
} ActorLookRecord;

// ----------------------------------------------------------------------------
// Function: actor_model_generate
// Purpose:  Writes a body's model and its texture of every look.
// Params:   body           - the body
//           looks          - the looks to paint
//           look_count     - number of looks
//           asset_directory - the assets directory
// Returns:  nothing; the tool stops on a body it cannot lay out.
// Reads:    body, looks
// Writes:   model/actor_<name>.obj and textures/actor/<look>_<name>.png under the
//           assets directory
// ----------------------------------------------------------------------------
void actor_model_generate(const ActorBodyRecord *body,
                          const ActorLookRecord *looks,
                          s32 look_count,
                          const char *asset_directory);

#endif
