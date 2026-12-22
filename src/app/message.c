#include "app/message.h"

#include <SDL3/SDL_stdinc.h>
#include <string.h>

static void
message_log_remove_oldest(MessageLog *log)
{
    for (s32 i = 1; i < log->count; ++i)
    {
        log->message[i - 1] = log->message[i];
    }

    --log->count;
}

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

    return left * left;
}
