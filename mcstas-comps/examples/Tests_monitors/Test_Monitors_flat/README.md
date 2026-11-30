# The `Test_Monitors_flat` Instrument

*McStas: Cross-check of flat monitors against PSD_monitor*

## Identification

- **Site:** Tests_monitors
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
A small beam hits a set of flat monitors in the same plane, all with
restore_neutron=1 and windows larger than the beam. Every monitor must
record the same total intensity as the reference PSD_monitor.
TOF_PSDmonitor has no restore_neutron option and is placed next to last;
the non-propagating Flex_monitor_3D comes last, so it sees the propagated
neutron (x, y, t at the monitor plane).
```

## Examples

- **Test: Detector: psd_ref_I=7.99887e+06**
- **Test: Detector: epsd_I=7.99887e+06**
- **Test: Detector: psd_tof_I=7.99887e+06**
- **Test: Detector: psd_psf_I=7.99887e+06**
- **Test: Detector: toflog_I=7.99887e+06**
- **Test: Detector: tof_rad_I=7.99887e+06**
- **Test: Detector: tof_psd_I=7.99887e+06**
- **Test: Detector: flex3d_I=7.99887e+06**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lambda | AA | Mean wavelength | 5 |
| dlambda | AA | Wavelength half spread | 1 |

## Links

- [Source code](Test_Monitors_flat.instr) for `Test_Monitors_flat.instr`.

---
