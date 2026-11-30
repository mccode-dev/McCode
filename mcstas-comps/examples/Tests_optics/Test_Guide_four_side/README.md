# The `Test_Guide_four_side` Instrument

*McStas: Cross-check of Guide_four_side against Guide and Elliptic_guide_gravity.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
Compares Guide_four_side (four=1) with Guide (four=0, lin=0) for straight and
tapered guides, and with Elliptic_guide_gravity (four=0, lin>0) for an
elliptic guide. The four walls of Guide_four_side are set alike, with
absorbing outer walls. Qc is set to the Guide_four_side default in all cases.
```

## Examples

- **Test: four=1 Detector: psd_I=0.090771**
- **Test: four=1 w2=0.02 Detector: psd_I=0.0368031**
- **Test: four=1 lin=1 lout=1 Detector: psd_I=0.10061**
- **Test: four=1 R0=0.99 Detector: psd_I=0.0897847**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| four | 1 | 1: Guide_four_side, 0: Guide or Elliptic_guide_gravity | 1 |
| w1 | m | Entrance width and height | 0.04 |
| w2 | m | Exit width and height (straight/tapered case) | 0.04 |
| lin | m | Distance from 1st focal point to entrance, 0 for straight/tapered | 0 |
| lout | m | Distance from 2nd focal point to exit | 0 |
| m | 1 | m-value of all inner walls | 2 |
| R0 | 1 | Low-angle reflectivity | 1 |

## Links

- [Source code](Test_Guide_four_side.instr) for `Test_Guide_four_side.instr`.

---
