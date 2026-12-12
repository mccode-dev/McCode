# SHELL code snippets in TRACE

## Status

proposed

## Context

Repetitive or computed parts of a TRACE (many guide segments, detector banks, parameter-driven layouts) are easier to write in a script (Python, bash, McStasScript) than by hand. Today this needs a script kept next to the instrument, run by hand or with a header `SHELL "cmd"`, and its output pulled in with `%include`.

## Decision

Allow a code snippet in TRACE, among the `COMPONENT` lines:

```c
SHELL "file" %{
...script...
%}
```

At code generation the block is written to `file`, run, and its standard output is written to `file.instr` and `%include`d at that place. The existing `SHELL` keyword, `%{ %}` block and `%include` are reused: one parser rule, no new keyword and no lexer change.

The language is picked by the operating system:
- Unix: `file` is made executable and run, so its `#!` line picks the interpreter.
- Windows: `file` is run through `cmd.exe`, so its extension picks the registered program (`assoc` / `ftype`).

## Consequences

Scripts that generate TRACE can live inside the instrument file. Code generation now runs code from TRACE as well as from the header, so an untrusted `.instr` must not be translated or `%include`d. Tools that parse `.instr` files themselves (e.g. mccode-antlr, McStasScript readers) do not know the new form.

## Behaviour

- Code generation stops with `exit(-1)` if the file can not be written or the script fails.
- `file` and `file.instr` are written relative to the working directory and are kept.
- Write `%{` on the `SHELL` line, like `METADATA`, so `mccode-clangformat` does not format the script as C.
- The rule ends at `%}` and needs no lookahead token, so `file.instr` is included before the next line is read.
- Tested with `Unittest_SHELL_SNIPPET` (McStas and McXtrace, Python snippet) and with a failing and a `/bin/sh` snippet, on macOS arm64 only. Windows is not tested.
