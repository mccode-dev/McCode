# The `Test_union_particle` Instrument

*McStas: Union particle state regression instrument.*

## Identification

- **Site:** Tests_union
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Nested, rotated Union volumes with a test process, scattering loggers and
absorption loggers that record the particle they receive. Both %Test lines
should give the same result; safe_mode=1 stops on a callback contract violation.
```

## Examples

- **Test: -n5e4 safe_mode=0 Detector: detector_I=167.263 detector_ERR=4.56879**
- **Test: -n5e4 safe_mode=1 Detector: detector_I=167.263 detector_ERR=4.56879**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| safe_mode | 1 | Exit on forbidden particle writes by callbacks | 0 |
| bad_process | 1 | Forbidden particle writes: 0 in queries, 1 in queries and scattering, 2 none, 3 in scattering | 2 |
| abs_scope | 1 | Select absorption logger scope | 0 |
| logger_scope | 1 | Select scattering logger scope | 0 |

## Links

- [Source code](Test_union_particle.instr) for `Test_union_particle.instr`.

---
