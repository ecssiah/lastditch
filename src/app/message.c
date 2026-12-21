// ============================================================================
// File:    src/app/message.c
// Layer:   app
// Purpose: Implementation of the message log declared in app/message.h.
// ============================================================================

#include "app/message.h"

#include <SDL3/SDL_stdinc.h>
#include <string.h>

// Drops the first message, keeping the order of the rest.
static void
message_log_remove_oldest(MessageLog *log)
{
    for (s32 i = 1; i < log->count; ++i)
    {
        log->message[i - 1] = log->message[i];
    }

    --log->count;
}

// Tells the player something: adds it as the newest message, dropping the oldest if the log is
// full.
void
message_log_send(MessageLog *log,
                 const char *text)
{
    if (log->count >= MESSAGE_CAPACITY)
    {
        message_log_remove_oldest(log);
    }

    Message *message = &log->message[log->count];

    SDL_strlcpy(message->text, text, MESSAGE_TEXT_CAPACITY);
    message->age = 0;

    ++log->count;
}

// Ages every message by one simulation step and removes those whose time is up.
void
message_log_update(MessageLog *log)
{
    for (s32 i = 0; i < log->count; ++i)
    {
        ++log->message[i].age;
    }

    while (log->count > 0 && log->message[0].age >= MESSAGE_LIFETIME_STEPS)
    {
        message_log_remove_oldest(log);
    }
}

// Finds how far the messages still have to scroll up to make room for the newest. Returns the
// distance in lines, from 1.0 just after a message is sent down to 0.0 once it is in place.
f32
message_log_get_scroll(const MessageLog *log)
{
    if (log->count == 0)
    {
        return 0.0f;
    }

    const s32 age = log->message[log->count - 1].age;

    if (age >= MESSAGE_SCROLL_STEPS)
    {
        return 0.0f;
    }

    const f32 left = 1.0f - (f32)age / (f32)MESSAGE_SCROLL_STEPS;

    // Slows as it settles.
    return left * left;
}
