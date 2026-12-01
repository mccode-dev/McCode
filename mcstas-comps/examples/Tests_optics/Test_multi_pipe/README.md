# The `Test_multi_pipe` Instrument

*McStas: Test of multi_pipe against its analytic open fraction.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
A near-parallel beam illuminates a 4x4 cm multi_pipe plate with a generated
grid of holes. The transmitted intensity psd_out should equal psd_in times the
open fraction <span class="latex">$N\pi\,\mathrm{radius}^2/(0.04\,\mathrm{m})^2$</span>: 36 holes for the defaults, 25 holes
for gap=0.003.
```

## Examples

- **Test: Detector: psd_out_I=2.76531e-11**
- **Test: thickness=0.01 Detector: psd_out_I=2.75873e-11**
- **Test: gap=0.003 thickness=0.01 Detector: psd_out_I=1.91664e-11**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| radius | m | Radius of a single hole | 0.002 |
| gap | m | Distance between holes | 0.002 |
| thickness | m | Thickness of the plate | 0 |

## Links

- [Source code](Test_multi_pipe.instr) for `Test_multi_pipe.instr`.

---
