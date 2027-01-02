# The `Test_lib_dispersion_roots_lib` Instrument

*McStas: Checks the roots found by dispersion-roots-lib against a fine scan.*

## Identification

- **Site:** libtest
- **Author:** Henrik Jacobsen
- **Origin:** ESS
- **Date:** December 2026

## Description

```text
For each ray, a model dispersion omega(Q) = E0 + A (1 - cos(b (Q_x + Qc))) is
searched for the final speeds v with omega(Q) = |E_i - E_f|, Q = k_i - k_f,
k_i along z and k_f along x. E0 is set so that where the dispersion and the
energy transfer have the same slope, the dispersion lies just below the energy
transfer (a pair of roots 2 to 200 m/s apart, often closer than the intervals
of a uniform search) or just above it (no root there).
The roots are compared with those of a scan in steps of 0.005 m/s.
A ray scores 1 when the library finds the same roots, to 0.01 m/s, else 0.

The second part checks dispersion_table_roots on a table of 6 x 7 x 9 points, whose last
point lies on the edge of the unit cell on the first axis and one step before it on the
others, along random final directions. A ray scores 1 when every root of a scan in steps of
0.002 m/s is found and every root found is one, and when a flat band at 1 meV, below E_i,
gives its two roots.

The third part checks the search for a sorted eigenvalue, on the lower or upper eigenvalue
of a 2 x 2 matrix. The two cross, or nearly so, just above or below the energy transfer, so
that the branch has a kink there and often a close pair of roots. A ray scores 1 when the
library finds the same roots as a scan in steps of 0.005 m/s, to 0.01 m/s, else 0.

The fourth part checks the lattice, interpolation and cross section. For a triclinic unit
cell, tables of the energy and the cross section are filled with functions linear in the
reduced coordinates, which trilinear interpolation reproduces exactly. A ray scores 1 when
the volume of the cell, and the energy and the cross section at every final speed, agree
with the analytic results, else 0. The reading of dispersion files is checked by
Test_Dispersion_relation_TAS.
```

## Examples

- **Test: Ncount=100 Detector: PSD_I=100**
- **Test: Ncount=100 Detector: PSD_table_I=100**
- **Test: Ncount=100 Detector: PSD_sorted_I=100**
- **Test: Ncount=100 Detector: PSD_cross_section_I=100**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 100 |

## Links

- [Source code](Test_lib_dispersion_roots_lib.instr) for `Test_lib_dispersion_roots_lib.instr`.

---
