# The `Test_Sapphire_filter` Instrument

*McStas: Cross-check of Sapphire_Filter against NCrystal_filter.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
Compares the analytic Sapphire_Filter (Filter=0) with NCrystal_filter (Filter=1)
for room-temperature Al2O3. Coherent elastic scattering is switched off in
NCrystal to mimic a single crystal without Bragg reflections. Total
transmission agrees within 2%; at short wavelengths the Freund fit in
Sapphire_Filter gives lower transmission than NCrystal.
```

## Examples

- **Test: Filter=0 Detector: L_out_I=6.74655e-11**
- **Test: Filter=1 Detector: L_out_I=6.6309e-11**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Filter | 1 | 0: Sapphire_Filter, 1: NCrystal_filter | 0 |
| zdepth | m | Filter thickness | 0.1 |
| cfg | str | NCrystal configuration string | "Al2O3_sg167_Corundum.ncmat;temp=300K;coh_elas=false" |

## Links

- [Source code](Test_Sapphire_filter.instr) for `Test_Sapphire_filter.instr`.

---
