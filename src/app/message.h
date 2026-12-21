// ============================================================================
// File:    src/app/message.h
// Layer:   app
// Purpose: The message log: what the game has told the player lately. Sending a
//          message and aging it happen here; app/screen.h draws what is left.
// ============================================================================

#ifndef APP_MESSAGE_H
#define APP_MESSAGE_H

#include "app/constants.h"

#include "core/types.h"

// How many messages are kept, how long they last and how they move.
// Messages kept at once. Sending another drops the oldest.
#define MESSAGE_CAPACITY 6
// Longest message text, with terminator.
#define MESSAGE_TEXT_CAPACITY 80
// Simulation steps a message stays before it disappears: 40 seconds.
#define MESSAGE_LIFETIME_STEPS STEPS_FROM_SECONDS(40)
// Simulation steps a new message takes to scroll into place: half a second.
#define MESSAGE_SCROLL_STEPS STEPS_FROM_MILLISECONDS(500)

// One message the player can still see.
typedef struct Message
{
    // Text of the message, null-terminated UTF-8.
    char text[MESSAGE_TEXT_CAPACITY];

    // Simulation steps since the message was sent.
    s32 age;
} Message;

// The messages the player can still see, oldest first and newest last. It starts empty. Messages
// are added by message_log_send and removed by message_log_update when their time is up.
typedef struct MessageLog
{
    // Number of messages in the log.
    s32 count;

    // The messages, count of them in use.
    Message message[MESSAGE_CAPACITY];
} MessageLog;

void message_log_send(MessageLog *log,
                      const char *text);

void message_log_update(MessageLog *log);

f32 message_log_get_scroll(const MessageLog *log);

#endif
