# The `Test_Source_multi_surfaces` Instrument

*McStas: Test of Source_multi_surfaces with mock spectra*

## Identification

- **Site:** Tests_sources
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
Source_multi_surfaces with 2x2 subareas, each with a flat mock spectrum of
constant intensity C = 1, 2, 3, 4 (Source_multi_surfaces_spec_k.dat, listed in
Source_multi_surfaces_files.dat). A monitor covering the target records
I = mean(C) * (xw/dist) * (yh/dist) = 2.5 * 6.25e-4 = 1.5625e-3.
```

## Examples

- **Test: Detector: psd_I=0.00156238**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| files | str | File listing the spectrum file of each subarea | "Source_multi_surfaces_files.dat" |

## Links

- [Source code](Test_Source_multi_surfaces.instr) for `Test_Source_multi_surfaces.instr`.

---
