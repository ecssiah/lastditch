// ============================================================================
// File:    src/app/data/dialog.h
// Layer:   app
// Purpose: The dialog: what an actor said to the judge when the player last
//          interacted with it. It holds the words as they were spoken, never the
//          state behind them, so the player learns only what the actor told them.
//          app/interact.h opens and closes it; app/screen.h draws it.
// ============================================================================

#ifndef APP_DATA_DIALOG_H
#define APP_DATA_DIALOG_H

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: dialog limits
// Purpose:   Longest texts the dialog holds.
// ----------------------------------------------------------------------------
// Longest speaker name, with terminator.
#define DIALOG_SPEAKER_CAPACITY 48
// Longest line, with terminator.
#define DIALOG_TEXT_CAPACITY 96

// ----------------------------------------------------------------------------
// State:   Dialog
// Purpose: The conversation the judge is in, if any.
// Lifetime: zero-initialised closed; opened by dialog_open and closed by
//           dialog_close; never allocates
// ----------------------------------------------------------------------------
typedef struct Dialog
{
    // Non-zero while the dialog is shown.
    u8 is_open;
    // [FK -> ActorTable.actor_id] Actor speaking. Meaningful only while open.
    s32 speaker_id;
    // Who is speaking, as shown to the player, null-terminated UTF-8.
    char speaker[DIALOG_SPEAKER_CAPACITY];
    // What the speaker said, null-terminated UTF-8.
    char text[DIALOG_TEXT_CAPACITY];
} Dialog;

// ----------------------------------------------------------------------------
// Function: dialog_open
// Purpose:  Shows what an actor said, replacing whatever was shown.
// Params:   dialog     - dialog to edit
//           speaker_id - key of the actor speaking
//           speaker    - who is speaking; truncated to fit DIALOG_SPEAKER_CAPACITY
//           text       - what it said; truncated to fit DIALOG_TEXT_CAPACITY
// Returns:  nothing
// Reads:    arguments only
// Writes:   dialog
// ----------------------------------------------------------------------------
void dialog_open(Dialog *dialog,
                 s32 speaker_id,
                 const char *speaker,
                 const char *text);

// ----------------------------------------------------------------------------
// Function: dialog_close
// Purpose:  Hides the dialog.
// Params:   dialog - dialog to edit
// Returns:  nothing
// Reads:    nothing
// Writes:   dialog.is_open
// ----------------------------------------------------------------------------
void dialog_close(Dialog *dialog);

#endif
