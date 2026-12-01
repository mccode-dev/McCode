# The `Mezei_SNS_decoupled_poisoned` Instrument

*McStas: Simple instrumentfile for estimating SNS brilliance, moderator is a rescaled ESS short-pulsed Mezei description.*

## Identification

- **Site:** SNS
- **Author:** Peter Willendrup <pkwi@fysik.dtu.dk>
- **Origin:** DTU Physics
- **Date:** May 2913

## Description

```text
Simple instrumentfile for estimating SNS brilliance, moderator is a rescaled ESS short-pulsed Mezei description.
The source is followed directly by a Brilliance_monitor, which records the peak and
mean brilliance between Lambda_min and Lambda_max.
```

## Examples

- **Test: -y Detector: Brillmon_I=1.178e+13**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Lambda_min | AA | Minimum wavelength produced at source | 0.5 |
| Lambda_max | AA | Maximum wavelength produced at source | 20 |

## Links

- [Source code](Mezei_SNS_decoupled_poisoned.instr) for `Mezei_SNS_decoupled_poisoned.instr`.

---
