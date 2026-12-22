#ifndef APP_DIALOG_H
#define APP_DIALOG_H

#include "core/types.h"

#define DIALOG_SPEAKER_CAPACITY 64
#define DIALOG_TEXT_CAPACITY 96

typedef struct Dialog
{
    u8 is_open;
    s32 speaker_id;
    char speaker[DIALOG_SPEAKER_CAPACITY];
    char text[DIALOG_TEXT_CAPACITY];
} Dialog;

void dialog_open(Dialog *dialog,
                 s32 speaker_id,
                 const char *speaker,
                 const char *text);

void dialog_close(Dialog *dialog);

#endif
