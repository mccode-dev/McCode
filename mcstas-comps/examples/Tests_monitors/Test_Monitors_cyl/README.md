# The `Test_Monitors_cyl` Instrument

*McStas: Cross-check of cylindrical and 4pi monitors against Monitor_nD*

## Identification

- **Site:** Tests_monitors
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
An incoherent scatterer (Incoherent, no absorption) at the centre of a set of
cylindrical monitors with the same radius and height, all with restore_neutron=1
and time/Q ranges that cover the full beam. Each must record the same total
intensity as the reference Monitor_nD banana. The non-propagating Monitor_4PI
is placed last and must record the same intensity as the reference
Monitor_nD sphere.
```

## Examples

- **Test: Detector: banana_ref_I=605.871**
- **Test: Detector: tof_cyl_I=605.871**
- **Test: Detector: tof2q_cylpsd_I=605.871**
- **Test: Detector: tof2q_cyl_I=605.871**
- **Test: Detector: sphere_ref_I=2965.75**
- **Test: Detector: mon4pi_I=2965.75**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lambda | AA | Mean wavelength | 5 |
| dlambda | AA | Wavelength half spread | 1 |

## Links

- [Source code](Test_Monitors_cyl.instr) for `Test_Monitors_cyl.instr`.

---
