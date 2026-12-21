// ============================================================================
// File:    src/app/dialog.h
// Layer:   app
// Purpose: The dialog: what an actor said to the judge when the player last
//          interacted with it. It holds the words as they were spoken, never the
//          state behind them, so the player learns only what the actor told them.
//          app/interact.h opens and closes it; app/screen.h draws it.
// ============================================================================

#ifndef APP_DIALOG_H
#define APP_DIALOG_H

#include "core/types.h"

// Longest speaker name, with terminator.
#define DIALOG_SPEAKER_CAPACITY 64
// Longest line, with terminator.
#define DIALOG_TEXT_CAPACITY 96

// The conversation the judge is in, if any. It starts closed, is opened by dialog_open and closed
// by dialog_close, and never allocates.
typedef struct Dialog
{
    // Non-zero while the dialog is shown.
    u8 is_open;
    // [FK -> Agent.id] Actor speaking. Meaningful only while open.
    s32 speaker_id;
    // Who is speaking, as shown to the player, null-terminated UTF-8.
    char speaker[DIALOG_SPEAKER_CAPACITY];
    // What the speaker said, null-terminated UTF-8.
    char text[DIALOG_TEXT_CAPACITY];
} Dialog;

void dialog_open(Dialog *dialog,
                 s32 speaker_id,
                 const char *speaker,
                 const char *text);

void dialog_close(Dialog *dialog);

#endif
