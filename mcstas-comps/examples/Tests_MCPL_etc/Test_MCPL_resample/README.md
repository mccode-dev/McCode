# The `Test_MCPL_resample` Instrument

*McStas: A test instrument for MCPL_resample*

## Identification

- **Site:** Tests_MCPL_etc
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** Dec 2026

## Description

```text
This is a unit test for the MCPL_resample component. The file is resampled to any
requested ncount.

The axis monitor is a small aperture around the beam axis, dist from the source. It checks
that smearing does not remove neutrons that fly straight ahead. The 1000 neutrons of
voutput.mcpl.gz themselves give 2.28e11 +- 0.10e11 in the total and 7.6e9 +- 2.0e9 in axis_I.
```

## Examples

- **Test: -n1e6 MCPLFILE=voutput.mcpl.gz Detector: total_I=2.27516e+11**
- **Test: -n1e6 MCPLFILE=voutput.mcpl.gz Detector: axis_I=7.73e+09**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| MCPLFILE | str | Input MCPL file | "voutput.mcpl.gz" |
| pin | str | Groups that must keep their mutual correlations most tightly, any of "pos dir E t" | "pos dir E t" |
| smear | 1 | Smearing as fraction of the spread in a cell, 0 to 1 | 0.3 |
| ntable | 1 | Target number of neutrons in the table | 100000 |
| dist | m | Distance from source to psd and axis monitor | 2 |
| width | m | Width and height of axis monitor | 0.04 |

## Links

- [Source code](Test_MCPL_resample.instr) for `Test_MCPL_resample.instr`.

---
