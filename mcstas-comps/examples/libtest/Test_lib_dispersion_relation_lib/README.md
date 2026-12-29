# The `Test_lib_dispersion_relation_lib` Instrument

*McStas: Checks the lattice, interpolation and cross section of dispersion-relation-lib.*

## Identification

- **Site:** libtest
- **Author:** Daniel Lomholt Christensen
- **Origin:** NBI
- **Date:** December 2026

## Description

```text
For a triclinic unit cell, tables of the energy and the cross section are filled with
functions linear in the reduced coordinates (h, k, l), which trilinear interpolation
reproduces exactly. A ray gets a random initial velocity and final direction, and scores 1
when the volume of the cell, and the interpolated energy and the cross section at every
final speed, agree with the analytic results, else 0.

The reading of dispersion files is checked by Test_Dispersion_relation_TAS.
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=1000**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_dispersion_relation_lib.instr) for `Test_lib_dispersion_relation_lib.instr`.

---
