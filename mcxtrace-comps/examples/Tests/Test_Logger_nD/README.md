# The `Test_Logger_nD` Instrument

*McXtrace: Test of Logger_nD scatter / loss maps in global coordinates*

## Identification

- **Site:** Tests
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A beam passes a slit rotated 30 degrees about y and ends on a beamstop.
Two Logger_nD log x-z maps in the global frame: 'scat' where photons
SCATTER, 'loss' where weight is lost. The slit losses show up as a line
tilted by 30 degrees at z=1 m. All weight ends on the slit or the
beamstop, so the loss map holds the full intensity of the reference monitor.
'uvlog' logs the same losses against the USERVAR energy e0 [keV], set at the source.
```

## Examples

- **Test: Detector: ref_I=3.97009e+06**
- **Test: Detector: loss_I=3.97009e+06**
- **Test: Detector: uvlog_I=3.97009e+06**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| E0 | keV | Mean energy | 12 |

## Links

- [Source code](Test_Logger_nD.instr) for `Test_Logger_nD.instr`.
- <a href="../../monitors/Logger_nD.html">Logger_nD</a>

---
