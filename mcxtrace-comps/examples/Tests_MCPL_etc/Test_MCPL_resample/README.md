# The `Test_MCPL_resample` Instrument

*McXtrace: A test instrument for MCPL_resample*

## Identification

- **Site:** Tests_MCPL_etc
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** Dec 2026

## Description

```text
This is a unit test for the MCPL_resample component. The file is resampled to any
requested ncount.

The axis monitor is a small aperture around the beam axis, dist from the source. The beam
of voutput.mcpl.gz is too narrow to show a loss of photons that fly straight ahead. The 1000 photons of
voutput.mcpl.gz themselves give 7.96e-8 +- 0.25e-8 in the total and 1.33e-8 +- 0.10e-8 in axis_I.
```

## Examples

- **Test: -n1e6 MCPLFILE=voutput.mcpl.gz Detector: total_I=7.95774e-08**
- **Test: -n1e6 MCPLFILE=voutput.mcpl.gz Detector: axis_I=1.303e-08**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| MCPLFILE | str | Input MCPL file | "voutput.mcpl.gz" |
| pin | str | Groups that must keep their mutual correlations most tightly, any of "pos dir E t" | "pos dir E t" |
| smear | 1 | Smearing as fraction of the spread in a cell, 0 to 1 | 0.3 |
| smearE | 1 | If !=0 smear the energy too | 0 |
| ntable | 1 | Target number of photons in the table | 100000 |
| dist | m | Distance from source to psd and axis monitor | 50 |
| width | m | Width and height of axis monitor | 0.02 |

## Links

- [Source code](Test_MCPL_resample.instr) for `Test_MCPL_resample.instr`.

---
