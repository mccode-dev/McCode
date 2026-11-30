# The `Test_abs_logger_1D_time` Instrument

*McStas: Cross-check of Union_abs_logger_1D_time against Union_abs_logger_1D_space_tof*

## Identification

- **Site:** Tests_union
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
Same geometry and beam as Test_abs_logger_1D_space_t. Union_abs_logger_1D_time
and Union_abs_logger_1D_space_tof log the same time window, and the space
logger covers the full height of the geometry, so the total absorbed weight
must be the same. The same holds for the conditional versions, which only
log rays that end up in the right part of the transmitted beam.
```

## Examples



## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|

## Links

- [Source code](Test_abs_logger_1D_time.instr) for `Test_abs_logger_1D_time.instr`.

---
