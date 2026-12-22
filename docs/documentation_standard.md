# Documentation standard

Source files hold no comments. This applies to every C file and header in `src/`, `tests/` and
`tools/`, to the `.def` files, the shaders, the Makefile and the files it includes, and to
`.gitignore`.

- No file banners.
- No comments on types, struct members, enumerators, constants or reference arrays.
- No comments above functions or inside them.
- No end-of-line comments.

A comment of any kind is added only when it is explicitly requested, and only where it was asked
for. A request for one comment is not a reason to add others.

Names and structure carry the meaning instead: a clear name, a named constant in place of a bare
number, a named variable for a test, a small function for a step.

What the project documents is in markdown: `README.md` for how the game plays, `docs/data_model.md`
for the structs and systems, and the other files in `docs/`.
