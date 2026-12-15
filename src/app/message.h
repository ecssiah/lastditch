// ============================================================================
// File:    src/app/message.h
// Layer:   app
// Purpose: The message table: what the game has told the player lately. Sending a
//          message and aging it happen here; app/screen.h draws what is left.
// ============================================================================

#ifndef APP_MESSAGE_H
#define APP_MESSAGE_H

#include "app/constants.h"

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: message limits
// Purpose:   How many messages are kept, how long they last and how they move.
// ----------------------------------------------------------------------------
// Messages kept at once. Sending another drops the oldest.
#define MESSAGE_CAPACITY 6
// Longest message text, with terminator.
#define MESSAGE_TEXT_CAPACITY 80
// Simulation steps a message stays before it disappears: 40 seconds.
#define MESSAGE_LIFETIME_STEPS STEPS_FROM_SECONDS(40)
// Simulation steps a new message takes to scroll into place: half a second.
#define MESSAGE_SCROLL_STEPS STEPS_FROM_MILLISECONDS(500)

// ----------------------------------------------------------------------------
// Table:    MessageTable
// Purpose:  The messages the player can still see.
// Key:      row number
// Order:    oldest first, newest last
// Lifetime: starts empty; rows are added by message_table_send and removed by
//           message_table_update when their time is up; never allocates
// ----------------------------------------------------------------------------
typedef struct MessageTable
{
    // Number of rows stored.
    s32 row_count;
    // Text of the message, null-terminated UTF-8.
    char text[MESSAGE_CAPACITY][MESSAGE_TEXT_CAPACITY];
    // Simulation steps since the message was sent.
    s32 age[MESSAGE_CAPACITY];
} MessageTable;

// ----------------------------------------------------------------------------
// Function: message_table_send
// Purpose:  Tells the player something: adds it as the newest message, dropping
//           the oldest if the table is full.
// Params:   table - table to edit
//           text  - the message; truncated to fit MESSAGE_TEXT_CAPACITY
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table
// ----------------------------------------------------------------------------
void message_table_send(MessageTable *table,
                        const char *text);

// ----------------------------------------------------------------------------
// Function: message_table_update
// Purpose:  Ages every message by one simulation step and removes those whose time
//           is up.
// Params:   table - table to edit
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void message_table_update(MessageTable *table);

// ----------------------------------------------------------------------------
// Function: message_table_get_scroll
// Purpose:  Finds how far the messages still have to scroll up to make room for the
//           newest.
// Params:   table - table to read
// Returns:  The distance in lines, from 1.0 just after a message is sent down to
//           0.0 once it is in place.
// Reads:    table.age, table.row_count
// Writes:   nothing
// ----------------------------------------------------------------------------
f32 message_table_get_scroll(const MessageTable *table);

#endif
