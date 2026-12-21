// ============================================================================
// File:    src/app/dialog.c
// Layer:   app
// Purpose: Implementation of the dialog declared in app/dialog.h.
// ============================================================================

#include "app/dialog.h"

#include <SDL3/SDL_stdinc.h>

// Shows what an actor said, replacing whatever was shown. The speaker and the text are truncated to
// fit their capacities.
void
dialog_open(Dialog *dialog,
            const s32 speaker_id,
            const char *speaker,
            const char *text)
{
    dialog->is_open = true;
    dialog->speaker_id = speaker_id;

    SDL_strlcpy(dialog->speaker, speaker, DIALOG_SPEAKER_CAPACITY);
    SDL_strlcpy(dialog->text, text, DIALOG_TEXT_CAPACITY);
}

// Hides the dialog.
void
dialog_close(Dialog *dialog)
{
    dialog->is_open = false;
}
