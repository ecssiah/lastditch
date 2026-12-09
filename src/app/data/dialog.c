// ============================================================================
// File:    src/app/data/dialog.c
// Layer:   app
// Purpose: Implementation of the dialog declared in app/data/dialog.h.
// ============================================================================

#include "app/data/dialog.h"

#include <SDL3/SDL_stdinc.h>

// Documented in src/app/data/dialog.h.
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

// Documented in src/app/data/dialog.h.
void
dialog_close(Dialog *dialog)
{
    dialog->is_open = false;
}
