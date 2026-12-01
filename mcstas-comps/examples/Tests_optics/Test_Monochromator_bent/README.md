# The `Test_Monochromator_bent` Instrument

*McStas: Basic test instrument for the Monochromator_bent component*

## Identification

- **Site:** Tests_optics
- **Author:** Daniel Lomholt Christensen
- **Origin:** ILL
- **Date:** 14:13:59 on January 23, 2024

## Description

```text
Basic test instrument for the Monochromator_bent component
A slit-limited Source_gen illuminates the bent monochromator, with PSD monitors
before it and in the reflected beam.
```

## Examples

- **Test: Test_Monochromator_bent.instr mono_mos=0 Detector: PSD_exit_monitor_I=0.543355**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| mono_rotation | deg | Rotation of the monochromator, relative to the z axis | 43.5337 |
| mono_mos | arcmin | Monochromator mosaicity | 0 |

## Links

- [Source code](Test_Monochromator_bent.instr) for `Test_Monochromator_bent.instr`.

---
