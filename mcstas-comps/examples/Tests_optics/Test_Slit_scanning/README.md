# The `Test_Slit_scanning` Instrument

*McStas: Test that the opening of Slit_scanning follows the wavelength.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A pulsed point source (t=0) illuminates Slit_scanning at the flight path
L_tof. The x-wavelength monitor behind the slit shows the opening moving
linearly with wavelength over the band Lmin..Lmax.
```

## Examples

- **Test: Detector: xlambda_I=5.05776e-09**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| eps | deg | Angle at the centre of the band | 1.25 |
| dthet | deg | Angular range scanned over the band | 1.5 |

## Links

- [Source code](Test_Slit_scanning.instr) for `Test_Slit_scanning.instr`.

---
