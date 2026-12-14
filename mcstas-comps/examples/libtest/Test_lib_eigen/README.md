# The `Test_lib_eigen` Instrument

*McStas: Unit test of the library eigen (eigensystem_hermitian).*

## Identification

- **Site:** libtest
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Diagonalises small Hermitian matrices with known spectra using
eigensystem_hermitian, as done in Phonon_BvK_PG. For each case it checks
the sorted eigenvalues against the analytic values, the residual
A.v = lambda.v for each eigenvector (v = conjugate of a row of Q), and that
Q is unitary. Cases: real 2x2, complex 2x2, diagonal 4x4, complex 3x3 with a
doubly degenerate eigenvalue and complex 12x12 (size used in Phonon_BvK_PG)
with a triply degenerate eigenvalue.
All rays get weight 1 if every check passes, else weight 0.
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=1000**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_eigen.instr) for `Test_lib_eigen.instr`.

---
