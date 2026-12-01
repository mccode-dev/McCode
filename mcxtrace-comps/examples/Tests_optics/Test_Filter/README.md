# The `Test_Filter` Instrument

*McXtrace: Test instrument for checking the Filter.comp component*

## Identification

- **Site:** Tests_optics
- **Author:** Erik Knudsen (erkn@risoe.dtu.dk)
- **Origin:** Ris&oslash; DTU
- **Date:** July 5th 2011

## Description

```text
Test instrument for checking the Filter.comp component
A point source with a uniform wavelength band illuminates the filter, with wavelength
monitors before and after it. F2=1 adds a second filter further downstream.
```

## Examples



## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| filter_mat |  | Chemical symbol / datafile of the filter material | "Rh.txt" |
| thickness | m | thickness of the filter block | 100e-6 |
| L0 | AA | centre wavelength of the source | 1 |
| DL | AA | half width of the (uniform) wavelength distribution | 0.1 |
| F2 | 1 | add a 2nd filter component further away | 0 |
| mu_col | idx | Index of mu-column (from 0) in datafile (required for some inputs). | -1 |

## Links

- [Source code](Test_Filter.instr) for `Test_Filter.instr`.

---
