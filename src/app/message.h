#ifndef APP_MESSAGE_H
#define APP_MESSAGE_H

#include "app/constants.h"

#include "core/types.h"

#define MESSAGE_CAPACITY 6
#define MESSAGE_TEXT_CAPACITY 80
#define MESSAGE_LIFETIME_STEPS STEPS_FROM_SECONDS(40)
#define MESSAGE_SCROLL_STEPS STEPS_FROM_MILLISECONDS(500)

typedef struct Message
{
    char text[MESSAGE_TEXT_CAPACITY];
    s32 age;
} Message;

typedef struct MessageLog
{
    s32 count;
    Message message[MESSAGE_CAPACITY];
} MessageLog;

void message_log_send(MessageLog *log,
                      const char *text);

void message_log_update(MessageLog *log);

f32 message_log_get_scroll(const MessageLog *log);

#endif
