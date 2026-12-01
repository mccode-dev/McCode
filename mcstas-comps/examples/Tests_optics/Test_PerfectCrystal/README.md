# The `Test_PerfectCrystal` Instrument

*McStas: Si(111) backscattering: PerfectCrystal compared with an NCrystal single crystal.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
A near-parallel beam hits a flat Si(111) crystal at normal incidence. The
backscattered spectrum is recorded upstream. PerfectCrystal (crystal=0) uses an
Ewald curve with plateau width dtauovertau. NCrystal_sample (crystal=1) uses a
mosaic single crystal; at backscattering its acceptance is a one-sided band of
relative width about <span class="latex">$\mathrm{mos}^2/2$</span> below 2d, so mos=0.35 deg matches the Darwin width.
Both give the same peak wavelength (2d=6.2708 AA) and plateau reflectivity
(R=1); the line shapes differ.
```

## Examples

- **Test: crystal=0 Detector: lam_I=5.37981e-16**
- **Test: crystal=1 mos=0.35 Detector: lam_I=8.97065e-16**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| crystal | 1 | 0: PerfectCrystal, 1: NCrystal_sample | 0 |
| dtauovertau | 1 | Ewald plateau width of PerfectCrystal | 1.86e-5 |
| mos | deg | NCrystal mosaicity | 0.001 |
| zdepth | m | NCrystal crystal thickness | 0.002 |
| dL | AA | Source wavelength half spread around 2d | 0.0005 |

## Links

- [Source code](Test_PerfectCrystal.instr) for `Test_PerfectCrystal.instr`.

---
