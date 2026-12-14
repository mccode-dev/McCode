# The `Test_lib_mcvine_lib` Instrument

*McStas: Unit test of mcstas-comps/share/mcvine-lib on small synthetic inputs with
known answers.*

## Identification

- **Site:** libtest
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
INITIALIZE runs the checks below and exits with an error when one fails:
- the expression evaluator: precedence, functions, comparisons, if(), and
that malformed expressions are refused (these print parse errors)
- mcvine_func_setup with a constant, an expression and the three file types,
and the image reader, on bilinear and trilinear functions that the
interpolation reproduces exactly (small files written to the run folder)
- mcvine_frame and mcvine_dir_from_frame give an orthonormal frame
- mcvine_shape_segments for a box, a sphere and a hollow cylinder
- mcvine_scatterer_interact with a box and a constant energy transfer: the
energy transfer and the weight L sigma exp(-sigma (s_in + s_out))
- the ConstantQE, ConstantvQE, E_Q and E_vQ kernels conserve energy and
momentum; E_vQ with a constant E(Q) has the weight kf/ki
- a DOS g(E) ~ E^2 read from file is normalised to 3 E^2/E_max^3, and its
Debye-Waller core at low T is hbar^2/(2M) 3/(2 E_max)
- detailed balance of mcvine_phonon_bose_factor, and mcvine_xs2coeff
- mcvine_dispersion_energy on a dispersion tabulated in memory on a skewed
reciprocal cell: grid values, interpolation and periodicity
- the single-crystal coherent phonon kernel, aimed at one direction: each
final speed is a root of omega(Q) = |Ei - Ef|, and over many calls every
root found by a fine scan is returned
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=1000**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_mcvine_lib.instr) for `Test_lib_mcvine_lib.instr`.

---
