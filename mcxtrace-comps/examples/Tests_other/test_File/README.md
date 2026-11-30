# The `test_File` Instrument

*McXtrace: Demonstrates how to use the File.comp component for storing instrument
input-files as METADATA blocks*

## Identification

- **Site:** Tests_other
- **Author:** Greg Tucker
- **Origin:** ESS
- **Date:** 2024

## Description

```text
Demonstrates how to use the File.comp component for storing instrument
input-files as METADATA blocks, of a component instance or of the instrument.
The last File writes a uniform 0.5 opacity table that Mask reads in its
INITIALIZE, so the monitor after the mask sees half the incoming beam.
With MPI, every process writes and removes the same file.
```

## Examples



## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|

## Links

- [Source code](test_File.instr) for `test_File.instr`.
- From https://github.com/g5t/mccode-file

---
