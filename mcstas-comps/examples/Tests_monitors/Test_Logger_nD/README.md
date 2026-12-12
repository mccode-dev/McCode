# The `Test_Logger_nD` Instrument

*McStas: Test of Logger_nD scatter / loss maps in global coordinates*

## Identification

- **Site:** Tests_monitors
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A beam passes a slit rotated 30 degrees about y, an optional incoherent
sample and ends on a beamstop. Two Logger_nD log x-z maps in the global
frame: 'scat' where neutrons SCATTER, 'loss' where weight is lost.
The slit losses show up as a line tilted by 30 degrees at z=1 m.
Without the sample, all weight ends on the slit or the beamstop, so the
loss map holds the full intensity of the reference monitor.
'uvlog' logs the same losses against the USERVAR wavelength lam0 [AA], set at the source.
```

## Examples

- **Test: sample=0 Detector: ref_I=1.99558e+08**
- **Test: sample=0 Detector: loss_I=1.99558e+08**
- **Test: sample=0 Detector: uvlog_I=1.99558e+08**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lambda | AA | Mean wavelength | 5 |
| sample | 1 | 1: with the incoherent sample, 0: without | 1 |

## Links

- [Source code](Test_Logger_nD.instr) for `Test_Logger_nD.instr`.
- <a href="../../monitors/Logger_nD.html">Logger_nD</a>

---
