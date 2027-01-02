# The `Test_Logger_nD_guide` Instrument

*McStas: Test of Logger_nD on a guide: losses, momentum transfer and coating capture*

## Identification

- **Site:** Tests_monitors
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
A beam fills a straight 10 m guide with coating m. Logger_nD maps, in the
guide frame:
'loss': the weight lost along the guide. ref_I = exit_I + loss_I.
'qlog': the momentum transfer q at each reflection (direction="change",
option k), which ends near m*Qc = m*0.0219 1/AA. Its first bin holds
the SCATTER on entry of the guide, at q=0.
'ni', 'ti': the weight captured in the Ni and Ti layers of the coating
(Logger_nD_capture), the input for gamma production and shielding.

This replaces the McStas 2 Scatter_logger examples (Test_Scatter_log_losses,
Test_Scatter_log_mvalues) and the Shielding_log_iterator_Ni_new / _Ti_new
components used in PSI_Focus_shielding (mcstas-comps/parked).
```

## Examples

- **Test: Detector: ref_I=2.24805e+08**
- **Test: Detector: exit_I=8.73014e+07**
- **Test: Detector: loss_I=1.37504e+08**
- **Test: Detector: ni_I=2.6364e+06**
- **Test: Detector: ti_I=806296**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| m | 1 | Coating m-value of the guide | 2 |

## Links

- [Source code](Test_Logger_nD_guide.instr) for `Test_Logger_nD_guide.instr`.
- <a href="../../monitors/Logger_nD.html">Logger_nD</a>
- <a href="../../monitors/Logger_nD_capture.html">Logger_nD_capture</a>

---
