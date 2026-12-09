# The `Test_Pol_mirror_surface` Instrument

*McStas: Compare a Union polarizing mirror against Pol_mirror.*

## Identification

- **Site:** Tests_union
- **Author:** McStas contributors
- **Origin:** McStas
- **Date:** December 2026

## Description

```text
The same incoming neutron goes through each mirror model. Forced reflection
and transmission let the test compare the outgoing velocity, weight and spin
per neutron. The Union coating belongs to the lower-priority box at an
internal cut made by a higher-priority box. Its local -z axis maps to the
reference mirror's +y axis. The master has its own rotation and translation.
```

## Examples

- **Test: -n64 reflect=1 equal=0 Detector: detector_I=36.8**
- **Test: -n64 reflect=0 equal=0 Detector: detector_I=27.2**
- **Test: -n64 reflect=1 equal=1 Detector: detector_I=51.2**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reflect | 1 | Force reflection (1) or transmission (0) | 1 |
| equal | 1 | Use equal reflectivities to test that transverse spin is preserved | 0 |

## Links

- [Source code](Test_Pol_mirror_surface.instr) for `Test_Pol_mirror_surface.instr`.

---
