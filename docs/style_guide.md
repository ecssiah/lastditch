# Style guide

## Layout

- Indent with 4 spaces, never tabs.
- A line is at most 100 characters, comments included.
- Braces go on their own lines (Allman style), for every if, else, for, while and
  function. A simple if with a one statement body can omit its braces.
- The return type goes on its own line above the function name.
- Each parameter of a declaration or definition that does not fit on one line goes on its
  own line, aligned under the first.
- The pointer star goes with the name: const Population *population.
- One statement to a line, and one declaration to a line.
- A blank line separates the parts of a function: declarations, a loop, a final return.

## Long expressions

- When an expression does not fit in 100 characters, wrap it in parentheses and put one
  operand to a line, with the operator at the end of each line except the last.
- A return of a long expression is written as: return, an opening parenthesis, the
  operands on lines of their own, and the closing parenthesis on its own line.
- A long call puts one argument to a line, aligned under the first, or indented once on the
  lines after the opening parenthesis.
- A ternary that does not fit on one line puts the question, the first value and the
  second value on lines of their own, each starting with its ? or :.

## Conditions

- A condition with more than one operator is written with each part in parentheses when
  it mixes and and or, and always when it spans lines.
- A condition that spans lines puts one test to a line, with the && or || at the end of the
  line.
- A test that has a meaning of its own gets a named variable above the if. Name it with an
  is_, has_ or wants_ prefix, as in is_resting or wants_water.
- Compare to a value only for numbers. Test pointers and booleans as they are.
- A long chain of tests on the same value is a switch.

## Names

- Functions, variables and files are snake_case. A function starts with its module's name:
  survival_choose_activity, rule_set_focus.
- Types are PascalCase. Constants, enumerators and macros are UPPER_SNAKE_CASE, and an
  enumerator starts with the name of its type: ACTIVITY_REST.
- A name says what the thing is, in full words. Abbreviate only what the code already
  abbreviates (id, nation).
- A boolean is named for the question it answers: is_child, wants_trade.
- A count is count or the thing followed by _count. An index into an array is index.
- A typedef for a struct does not repeat the name of the struct, but only lists it at the end.

## Functions

- A function does one thing, and its name says what. A function that needs a comment to
  separate its parts is two functions.
- A function that is only used in its file is static.
- Order in a file: constants, reference tables, static helpers, then the functions the header
  declares.
- No end-of-line comments. Every comment goes on the line above the code it describes.

## Checking

- A function over about 60 lines, or a line over 100 characters, is a reason to look again,
  and usually to split it.
- awk 'length > 100' on a file lists its long lines.
