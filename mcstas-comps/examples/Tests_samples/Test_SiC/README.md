# The `Test_SiC` Instrument

*McStas: Reflectometry cross-check of SiC against Multilayer_Sample.*

## Identification

- **Site:** Tests_samples
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
A white, near-parallel beam hits a flat sample at grazing angle theta. The
reflectivity is R(lambda) = L_out/L_in with q = 4 pi sin(theta)/lambda.
SiC (sample=0) uses the Born approximation for its built-in 80 AA layer on Si;
Multilayer_Sample (sample=1) uses the exact Parratt formalism for the same
profile. Both reproduce their analytic curves; the Born approximation is
20-35% below Parratt for q up to about 0.06 AA^-1. Non-reflected neutrons are
absorbed.
```

## Examples

- **Test: sample=0 Detector: L_out_I=1.23219e-12**
- **Test: sample=1 Detector: L_out_I=1.69897e-12**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| sample | 1 | 0: SiC, 1: Multilayer_Sample | 0 |
| theta | deg | Grazing angle of incidence | 1 |
| L | m | Sample length along the beam | 0.2 |

## Links

- [Source code](Test_SiC.instr) for `Test_SiC.instr`.

---
