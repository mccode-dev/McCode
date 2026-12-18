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

The `#!` line picks the language; there is no language keyword:
- Unix: `file` is made executable and run, so the system reads its `#!` line.
- Windows: the code generator reads the `#!` line and runs the named interpreter from `PATH` (e.g. `#!/usr/bin/env perl` runs `perl file`). In the shipped conda environment this finds the environment's own Python, which is not registered with Windows. `python3` is run as `python`, as Windows Pythons have no `python3.exe`. Without a `#!` line, `file` is run through `cmd.exe` and its extension picks the registered program (`assoc` / `ftype`).

Portable snippets therefore start with a `#!` line.

## Consequences

Scripts that generate TRACE can live inside the instrument file. Code generation now runs code from TRACE as well as from the header, so an untrusted `.instr` must not be translated or `%include`d. Tools that parse `.instr` files themselves (e.g. mccode-antlr, McStasScript readers) do not know the new form.

## Behaviour

- Code generation stops with `exit(-1)` if the file can not be written or the script fails.
- `file` and `file.instr` are written relative to the working directory and are kept.
- Write `%{` on the `SHELL` line, like `METADATA`, so `mccode-clangformat` does not format the script as C.
- The rule ends at `%}` and needs no lookahead token, so `file.instr` is included before the next line is read.
- Tested with `Unittest_SHELL_SNIPPET` (McStas and McXtrace, Python snippet) and with a failing and a `/bin/sh` snippet, on macOS arm64 only. The Windows `#!` parsing was tested in a standalone harness on macOS; Windows itself is not tested.
