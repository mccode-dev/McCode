# Restore #line directives in the generated C

## Status

proposed

## Context

The code generator has helpers to write `#line` directives (`code_set_source()`, `code_reset_source()` in `cogen.c.in`), but they were switched off in 2019. Compiler errors and debuggers therefore point into the generated `.c` file, not into the `.comp` or `.instr` line that holds the code.

Turning the helpers back on is not enough: one directive at the start of a `%{ ... %}` block cannot describe it.

- `%include` inside a C block is transparent to the parser. The included file (e.g. `read_table-lib.h` and `.c`) is spliced into the same block, so every line after the `%include` would be attributed to the wrong file and line.
- `INHERIT` and `EXTEND` concatenate blocks from different places into one, which has the same problem.
- Two `coutf()` calls wrote an embedded newline, so the generator's own output line count drifted.

## Decision

The origin of C code travels with the code lines as `#line` lines:

- The parser (`instrument.y`, rule `codeblock`) starts every non-empty block with a `#line` for its first line. It survives `INHERIT`/`EXTEND` concatenation unchanged.
- The lexer (`instrument.l`) adds a `#line` when it enters an `%include`d file inside a C block, and another when it returns to the including file.
- `cogen` writes the lines as they are, and writes a `#line` back to the generated file after each block. The two multi-line `coutf()` calls are split.
- `METADATA` blocks drop the leading `#line`, and `mcstas-pygen`/`mcxtrace-pygen` skip `#line` lines, so their output is unchanged.

## Consequences

Compiler errors, warnings and debuggers point at the right line of the component, library or instrument file, also after `%include`, `INHERIT` and `EXTEND`. No new syntax or options. Simulation results are not affected.

## Behaviour

- Code lines from components and libraries map to their source line.
- Generated glue code (parameter values, `AT`/`ROTATED` expressions) points at the instrument line it comes from, as the existing helpers intended. Default values from a component definition are also attributed to the instrument file, not to the component.
- Checked by matching every `#line` target against the source text, for all McStas (399) and McXtrace (148) example instruments; all generated files pass `clang -fsyntax-only` except those that need external packages (KDSource) or generated input files. macOS arm64 only.
