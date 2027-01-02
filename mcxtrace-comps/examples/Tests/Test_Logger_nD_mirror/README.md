# The `Test_Logger_nD_mirror` Instrument

*McXtrace: Test of Logger_nD momentum transfer on a mirror*

## Identification

- **Site:** Tests
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A narrow beam hits a flat mirror at grazing angle theta and ends on a
beamstop. Logger_nD records, at the mirror:
'qlog': the momentum transfer (direction="change", option k), a peak at
q = 2 k sin(theta) = 0.212 1/AA for 12 keV and 1 deg.
'elog': the energy before the reflection (direction="before"), at E0.
```

## Examples

- **Test: Detector: ref_I=198.944**
- **Test: Detector: qlog_I=198.944**
- **Test: Detector: elog_I=198.944**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| E0 | keV | Energy | 12 |
| theta | deg | Grazing angle of the mirror | 1 |

## Links

- [Source code](Test_Logger_nD_mirror.instr) for `Test_Logger_nD_mirror.instr`.
- <a href="../../monitors/Logger_nD.html">Logger_nD</a>

---
