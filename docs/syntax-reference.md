# SE Syntax Reference

[繁體中文版](syntax-reference-zh-TW.md)

This page is a compact syntax sheet. For explanations, use [Tutorial](tutorial.md) and [Language Reference](language-reference.md).

## Basic forms

| Purpose | Syntax |
| --- | --- |
| Output | `say value` |
| Input | `name = ask "Question"` |
| Assignment | `name = value` |
| Compound assignment | `+= -= *= /= %=` |
| Comment | `# text` |
| List | `[1, 2, 3]` |
| Map | `["key": value]` |
| Set | `set [1, 2, 3]` |
| Range | `1..10` |
| Function | `make name input` |
| Return | `give value` |
| Module | `use module` |
| Runtime error | `fail "message"` |

## Conditions

```se
if condition
    ...
else if other_condition
    ...
else
    ...
```

A newer source revision may also accept `elif` as an alias for `else if`.

## Loops

`break` exits the innermost `for`, `while`, or `repeat` loop. `continue` skips the rest of its current iteration. Both are standalone statements and are invalid outside loops (including inside a nested function without its own loop). Supported by the C++ backend; self-hosted backend unchanged.

```se
for i in 1..10
    if i == 3
        continue
    if i == 7
        break
    say i
```

```se
repeat count
    ...

for item in values
    ...

for key value in map_value
    ...

while condition
    ...
```

## Functions

```se
make add a b
    give a + b

answer = add 2 3
```

Typed/generic form:

```se
make identity[T] value:T -> T
    give value
```

## Types

```se
type User
    name = ""

    make hello
        say name

user = User
    name = "SE"
```

## Error handling

```se
try
    value = read "data.txt"
else err
    say err.message
```

Propagation form:

```se
make load
    give try read "data.txt"
```

## Match

```se
match value
    case 1
        ...
    case 2
        ...
    else
        ...
```

## Web component

```se
make Button text
    html
        button text

    css
        padding 12

    js
        when click
            say text

page "/"
    Button "Save"
```

## Operators

Approximate precedence, high to low:

```text
**
unary - / not
* / %
+ -
..
< <= > >=
== !=
and
or
```

`**` is right-associative.

## Text escapes

Text uses double quotes. Common escapes include newline, tab, escaped quotes and escaped backslashes.

## Low-punctuation calls

Normal calls usually omit parentheses:

```se
add 2 3
```

Use parentheses when grouping is needed to remove ambiguity.

## SE 0.10.4 developer experience

`se explain make` shows native SE syntax and examples. `se symbols file.se` exports compiler-resolved symbol locations and types. Diagnostics include error codes, source ranges and spelling suggestions. Use `SE_COLOR=always`, `SE_COLOR=never` or `NO_COLOR` to control terminal colors.
