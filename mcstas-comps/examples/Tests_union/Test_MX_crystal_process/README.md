# The `Test_MX_crystal_process` Instrument

*McStas: Test of MX_crystal_process.*

## Identification

- **Site:** Tests_union
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A Rubredoxin crystal in a white beam, with spherical detectors for neutrons scattered
once and more than once. The material also has absorption and incoherent scattering.
The result must not depend on stride, and must agree with Single_crystal_process
(reference=1), which is much slower.
```

## Examples

- **Test: stride=0 Detector: once_I=14650**
- **Test: stride=1 Detector: once_I=14650**
- **Test: reference=1 -n1e5 Detector: once_I=14640**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reference | 1 | 1: use Single_crystal_process instead | 0 |
| mosaic | arc minutes | Mosaic of the crystal, FWHM | 10 |
| stride | 1 | Test one in 'stride' lattice rows, 0: automatic, 1: all | 0 |
| lambda | AA | Mean wavelength | 3 |
| dlambda | AA | Half width of the wavelength band | 1 |
| thickness | m | Side of the cubic crystal | 0.001 |
| incoherent | 1 | 1: with absorption and incoherent scattering, 0: without | 1 |

## Links

- [Source code](Test_MX_crystal_process.instr) for `Test_MX_crystal_process.instr`.

---
