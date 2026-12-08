// ============================================================================
// File:    src/app/data/message.c
// Layer:   app
// Purpose: Implementation of the message table declared in app/data/message.h.
// ============================================================================

#include "app/data/message.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

// ----------------------------------------------------------------------------
// Function: message_table_remove_oldest
// Purpose:  Drops the first row, keeping the order of the rest.
// Params:   table - table to edit; must have a row
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
static void
message_table_remove_oldest(MessageTable *table)
{
    for (s32 row = 1; row < table->row_count; ++row)
    {
        memcpy(table->text[row - 1], table->text[row], MESSAGE_TEXT_CAPACITY);
        table->age[row - 1] = table->age[row];
    }

    --table->row_count;
}

// Documented in src/app/data/message.h.
void
message_table_send(MessageTable *table,
                   const char *text)
{
    if (table->row_count >= MESSAGE_CAPACITY)
    {
        message_table_remove_oldest(table);
    }

    SDL_strlcpy(table->text[table->row_count], text, MESSAGE_TEXT_CAPACITY);
    table->age[table->row_count] = 0;

    ++table->row_count;
}

// Documented in src/app/data/message.h.
void
message_table_update(MessageTable *table)
{
    for (s32 row = 0; row < table->row_count; ++row)
    {
        ++table->age[row];
    }

    while (table->row_count > 0 && table->age[0] >= MESSAGE_LIFETIME_STEPS)
    {
        message_table_remove_oldest(table);
    }
}

// Documented in src/app/data/message.h.
f32
message_table_get_scroll(const MessageTable *table)
{
    if (table->row_count == 0)
    {
        return 0.0f;
    }

    const s32 age = table->age[table->row_count - 1];

    if (age >= MESSAGE_SCROLL_STEPS)
    {
        return 0.0f;
    }

    const f32 left = 1.0f - (f32)age / (f32)MESSAGE_SCROLL_STEPS;

    // Slows as it settles.
    return left * left;
}
