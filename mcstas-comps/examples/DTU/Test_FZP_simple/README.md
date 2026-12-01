# The `Test_FZP_simple` Instrument

*McStas: Simple test instrument for the FZP_simple component*

## Identification

- **Site:** DTU
- **Author:** Peter Willendrup (pkwi@fysik.dtu.dkl)
- **Origin:** DTU
- **Date:** March 2023

## Description

```text
Simple test instrument for the FZP_simple component
A Source_simple illuminates the Fresnel zone plate, and a series of PSD monitors placed
1 m to 10 m after it shows the beam profile through the focus.
```

## Examples

- **Test: Test_FZP_simple.instr lambda0=10 dlambda=1e-1 l1=40 Detector: psd_monitor_9_I=1.53e-05**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lambda0 | AA | Centre of wavelength distribution | 10 |
| dlambda | AA | Width of wavelength distribution | 1e-1 |
| l1 | m | Distance source to FZP | 40 |

## Links

- [Source code](Test_FZP_simple.instr) for `Test_FZP_simple.instr`.
- <reference/HTML link>

---
