# The `Unittest_SHELL_SNIPPET` Instrument

*McXtrace: SHELL %{ %} code snippet in TRACE*

## Identification

- **Site:** Tests_grammar
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** Dec 12th, 2026

## Description

```text
Unit test for a SHELL code snippet in TRACE, see
docs/GRAMMAR/ADR-records/ADR_20261212_SHELL_SNIPPET.md
At code generation, the snippet is written to the file Mons.py and run;
its output (three PSD_monitor components M0, M1, M2) is included in TRACE.
One unit of intensity is emitted from a 1x1 m square, so each monitor
reads 1.
```

## Examples

- **Test: Detector: M2_I=1**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Pp0 | 1 | Dummy input parameter used internally | 0 |

## Links

- [Source code](Unittest_SHELL_SNIPPET.instr) for `Unittest_SHELL_SNIPPET.instr`.
- docs/GRAMMAR/ADR-records/ADR_20261212_SHELL_SNIPPET.md

---
