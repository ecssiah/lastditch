// ============================================================================
// File:    src/core/table.h
// Layer:   core
// Purpose: Storage primitives for the application's column-oriented tables:
//          column storage taken once from an arena, the capacity check of an
//          insert, key sequences and key lookup.
//          Every runtime table in src/app is built from these pieces, so the
//          conventions documented here (and in docs/data_model.md) apply to
//          all of them.
// ============================================================================

#ifndef CORE_TABLE_H
#define CORE_TABLE_H

#include "core/memory.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: table sentinels
// Purpose:   Reserved values shared by every table. Keys and row numbers are
//            never negative, so -1 can mark "no such key" and "no such row".
// ----------------------------------------------------------------------------
// Key value that refers to no row.
#define TABLE_KEY_NONE (-1)
// Row number returned by failed lookups.
#define TABLE_ROW_NONE (-1)

// ----------------------------------------------------------------------------
// Value:   Sequence
// Purpose: Generator of surrogate primary keys for one table. Keys are handed
//          out in strictly increasing order starting at zero and are never
//          reused, which is what allows tables to stay sorted by key.
// ----------------------------------------------------------------------------
typedef struct Sequence
{
    // Key the next call to sequence_next returns.
    s32 next_value;
} Sequence;

// ----------------------------------------------------------------------------
// Function: column_reserve
// Purpose:  Takes the storage of one table column from an arena, for every row
//           the table will ever hold. A table's columns are taken once, when the
//           table is set up, and are never grown.
// Params:   arena        - arena of the table's database
//           element_size - size in bytes of one row of the column
//           row_capacity - number of rows the column holds
// Returns:  Zeroed storage for row_capacity rows; never NULL.
// Reads:    arena
// Writes:   arena.used
// ----------------------------------------------------------------------------
void *column_reserve(MemoryArena *arena,
                     size_t element_size,
                     s32 row_capacity);

// ----------------------------------------------------------------------------
// Function: table_require_room
// Purpose:  Checks that a table has room for a number of rows. A table is given
//           room for everything it will ever hold when it is set up, so a full
//           table is a fault of its capacity: it is logged and the program
//           exits.
// Params:   table_name   - name of the table, for the log
//           row_required - number of rows that must fit
//           row_capacity - number of rows the table holds
// Returns:  nothing
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
void table_require_room(const char *table_name,
                        s32 row_required,
                        s32 row_capacity);

// ----------------------------------------------------------------------------
// Function: sequence_next
// Purpose:  Issues the next surrogate key of a table.
// Params:   sequence - the key generator of the table
// Returns:  A key that is greater than every key issued before it.
// Reads:    sequence
// Writes:   sequence
// ----------------------------------------------------------------------------
s32 sequence_next(Sequence *sequence);

// ----------------------------------------------------------------------------
// Function: key_column_find_row
// Purpose:  Looks up a key in a key column that is sorted in ascending
//           order, which is the invariant of every clustered table.
// Params:   key_column - the sorted key column
//           row_count  - number of rows in the column
//           key        - key to look up
// Returns:  The row holding key, or TABLE_ROW_NONE when no row holds it.
// Reads:    key_column
// Writes:   nothing
// Notes:    Binary search, O(log row_count).
// ----------------------------------------------------------------------------
s32 key_column_find_row(const s32 *key_column,
                        s32 row_count,
                        s32 key);

// ----------------------------------------------------------------------------
// Function: key_column_find_insert_row
// Purpose:  Finds where a new key belongs in an ascending key column.
// Params:   key_column - the sorted key column
//           row_count  - number of rows in the column
//           key        - key about to be inserted
// Returns:  The first row whose key is not less than key; row_count when
//           every stored key is smaller.
// Reads:    key_column
// Writes:   nothing
// Notes:    Binary search, O(log row_count).
// ----------------------------------------------------------------------------
s32 key_column_find_insert_row(const s32 *key_column,
                               s32 row_count,
                               s32 key);

// ----------------------------------------------------------------------------
// Function: column_open_row
// Purpose:  Makes room for one row in the middle of a column by moving the
//           rows at and after it one position towards the end. Used to
//           insert into a clustered table while keeping it sorted.
// Params:   column       - storage of the column
//           element_size - size in bytes of one row of the column
//           row_count    - number of rows stored before the insert
//           row          - row position to open, 0 <= row <= row_count
// Returns:  nothing
// Reads:    column rows [row, row_count)
// Writes:   column rows (row, row_count]
// Notes:    The column must already have capacity for row_count + 1 rows.
// ----------------------------------------------------------------------------
void column_open_row(void *column,
                     size_t element_size,
                     s32 row_count,
                     s32 row);

// ----------------------------------------------------------------------------
// Function: column_close_row
// Purpose:  Removes one row from the middle of a column by moving the rows
//           after it one position towards the start. Used to delete from a
//           clustered table while keeping it sorted.
// Params:   column       - storage of the column
//           element_size - size in bytes of one row of the column
//           row_count    - number of rows stored before the delete
//           row          - row position to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    column rows (row, row_count)
// Writes:   column rows [row, row_count - 1)
// ----------------------------------------------------------------------------
void column_close_row(void *column,
                      size_t element_size,
                      s32 row_count,
                      s32 row);

#endif
