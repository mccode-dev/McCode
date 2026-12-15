# The `Test_Pol_spiral_mirror` Instrument

*McStas: Test that Pol_spiral_mirror reflects, transmits and polarises.*

## Identification

- **Site:** Tests_polarization
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
An unpolarised beam from the focal point of a distal spiral polarising
mirror (ESTIA-like coating). The polarisation along x of the reflected and
the transmitted beams is measured separately. polTrans depends on the
spin update at the coated back face (both_coated=1).
```

## Examples

- **Test: Detector: polRefl_I=0.99838**
- **Test: both_coated=1 Detector: polTrans_I=-0.3474**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lin | m | Distance from the focal point to the mirror entrance | 0.2 |
| both_coated | 1 | If 1, the downstream surface is coated as well | 1 |
| m_d | 1 | m-value of the coating for spin down | 0.65 |

## Links

- [Source code](Test_Pol_spiral_mirror.instr) for `Test_Pol_spiral_mirror.instr`.

---
