# The `Test_Bispectral_mirrors` Instrument

*McStas: Single-point test of Mirror_Curved_Bispectral and Mirror_Elliptic_Bispectral against Mirror.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
A white pencil beam is reflected at grazing angle theta at one point of a flat
Mirror (mirror=0), of Mirror_Curved_Bispectral set flat with
theta_1=theta_2=theta_3=theta (mirror=1), and of Mirror_Elliptic_Bispectral
placed where an axis-parallel beam meets the elliptic wall at angle theta
(mirror=2). Mirror uses analytic parameters equivalent to the m-value model
built into the Bispectral mirrors, so the reflected spectra L_out agree.
Mirror and Mirror_Curved_Bispectral deflect towards -x, the elliptic wall
towards +x. With transmit=1 the elliptic mirror also transmits the
non-reflected part. Non-scattered neutrons are absorbed.
```

## Examples

- **Test: mirror=0 Detector: L_out_I=1.57513e-15**
- **Test: mirror=1 Detector: L_out_I=1.57472e-15**
- **Test: mirror=2 Detector: L_out_I=1.57379e-15**
- **Test: mirror=2 transmit=1 Detector: L_out_I=2.62418e-15**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| mirror | 1 | 0: Mirror, 1: Mirror_Curved_Bispectral, 2: Mirror_Elliptic_Bispectral | 0 |
| theta | deg | Grazing angle at the reflection point | 1 |
| m | 1 | m-value of the Bispectral mirrors | 2 |
| transmit | 1 | Bispectral transmit option | 0 |

## Links

- [Source code](Test_Bispectral_mirrors.instr) for `Test_Bispectral_mirrors.instr`.

---
