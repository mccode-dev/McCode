# The `Test_MX_crystal` Instrument

*McStas: Test of MX_crystal.*

## Identification

- **Site:** Tests_samples
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A 1 mm protein crystal in a white beam, with a spherical detector. The result must
not depend on stride, apart from the approximate extinction (see MX_crystal).
See Test_MX_crystal_compare for a comparison with Single_crystal.
```

## Examples

- **Test: stride=1 Detector: detector_I=10440**
- **Test: stride=0 Detector: detector_I=10460**
- **Test: reflections=PPase_D_P1.lau stride=0 Detector: detector_I=2.30**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reflections | str | Reflection list, or structure file if dmin is set | "Rubredoxin.lau" |
| dmin | AA | Resolution limit for a structure file, needs gemmi (see MX_crystal) | 0 |
| d2o | 1 | D2O fraction of the solvent in a structure file, -1: no solvent and no H/D exchange | -1 |
| mosaic | arc minutes | Mosaic of the crystal, FWHM | 10 |
| stride | 1 | Test one in 'stride' lattice rows, 0: automatic, 1: all | 0 |
| lambda | AA | Mean wavelength | 3 |
| dlambda | AA | Half width of the wavelength band | 1 |
| SPLITS | 1 | SPLIT before the sample | 1 |

## Links

- [Source code](Test_MX_crystal.instr) for `Test_MX_crystal.instr`.

---
