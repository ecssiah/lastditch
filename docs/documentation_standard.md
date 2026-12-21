# Documentation standard

The same standard applies to every C file in `src/`, `tests/` and `tools/`.

The rule is that each thing is documented once, where it is defined, in plain prose. There are no
templated blocks, no fixed fields and no separators between documentation and code.

- A function is defined in a `.c` file, so its comment is in the `.c` file. The prototype in the
  header has no comment.
- A type is defined in a header, so its comment and the comments on its members are in the header.
- A reference table's rows are defined in a `.c` file, so its comment is there, beside the rows.
  The type of a row is documented in the header, like any type.
- A constant is documented where its `#define` is.

## 1. Comment syntax

All comments are `//` comments, on the line above what they describe, with no blank line between.
There are no end-of-line comments. A comment is written in full sentences and wraps at 100
characters, like the code.

## 2. File banner

Every file starts with a short banner. The example is the banner for `src/app/world.h`, and its
lines are, in order:

- `// ============================================================================`
- `// File:    src/app/world.h`
- `// Layer:   app`
- `// Purpose: The world database (cells, areas, links and their indexes), ...`
- `// ============================================================================`

The field names are padded with spaces so that the text of each field starts in the same column.
The fields are:

- `File` is the path of the file relative to the repository root.
- `Layer` is one of `core` (no knowledge of the game), `app` (the game), `platform` (the operating
  system boundary), `test` or `tool` (the asset generator, which is never part of the game).
- `Purpose` says what the file is responsible for.

## 3. Functions

A function has a plain comment directly above its definition, in the `.c` file. It says what the
function does, in a few sentences at most. Anything that a caller needs and the name and signature
do not say is added in the same prose:

- what a return value means, when it is not clear from the name
- what a parameter must be, when there is a precondition
- what the function changes outside its own arguments, when that is surprising, such as another
  table, a random stream or a task that is interrupted
- anything surprising about ordering, cost or failure

A function whose name and signature say everything needs only one sentence, or none when it is a
trivial accessor. The comment never lists parameters one by one, and never lists what is read and
written. The code and `docs/data_model.md` show which structs a system touches.

A function that has a prototype in a header is documented only at its definition, with no comment
at the prototype. A `static` function is documented at its definition in the same way.

Definitions are written with the return type on its own line, so that the function name starts the
line. The example is the comment and the start of the definition of `area_list_delete`, and its
lines are, in order:

- `// Deletes the area with the given id and keeps the order of the rest. Links are not removed, so`
- `// the caller must not leave a link that refers to the deleted area.`
- `void`
- `area_list_delete(AreaList *list,`
- `                  const s32 area_id)`
- `{`

The parameters after the first line up with the first parameter.

## 4. Types, tables and constants

A type has a comment above its definition, in the header. It says what one value stands for, and
why the type exists. For a struct kept in a list, the comment also says anything not obvious about
its id, its order or when it changes, for example that its id is issued by the list and never
reused, and that the list keeps its entries in id order. It does not repeat what
`docs/data_model.md` already says about every struct.

A reference table, in the `.c` file where its rows are defined, has a short comment that says what
it holds and how its rows are ordered, if the order matters.

Every struct member, every enumerator and every `#define` has a comment on the line directly above
it. Comments on members start with a tag when one applies. Each item below gives a tag and its
meaning:

- `[FK -> Struct.member]`: the member holds ids of another struct.
- `[derived]`: the member is computed from other data and can be recomputed.

The example is a struct and its first members, and its lines are, in order:

- `// One connection between two areas of the world. Its link_id is issued by its LinkList.`
- `typedef struct Link`
- `{`
- `    // Unique id of the link.`
- `    s32 link_id;`
- `    // [FK -> Area.area_id] First area joined by the link.`
- `    s32 area_1_id;`
- `...`

A group of related `#define` constants may have one comment above the first of them that says what
the group is for, in addition to the comment above each one.

## 5. Comments inside functions

Comments inside a function body are free-form `//` comments. They explain why the code does
something (an invariant, an ordering requirement, a non-obvious formula), not what the next line
does.

## 6. Keeping to the standard

- New code follows this standard.
- Code converted from the earlier standard has no `// ----` rule lines, no `Params:`, `Returns:`,
  `Reads:`, `Writes:`, `Notes:`, `Key:`, `Order:` or `Lifetime:` fields, and no `// Documented in`
  lines. Only the file banner keeps `File:`, `Layer:` and `Purpose:`.
- When a function changes, its comment is updated in the same change.
