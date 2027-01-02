# The `Template_Laue` Instrument

*McXtrace: A simple X-ray Laue diffractometer*

## Identification

- **Site:** Templates
- **Author:** Peter Willendrup
- **Origin:** DTU Physics
- **Date:** January 2nd, 2027

## Description

```text
A small, fixed single crystal is illuminated with a white X-ray beam. Each
reflection picks its own energy from the beam, so many spots are seen at once
on the flat detector behind the sample.
The default sample is adrenaline, including its Compton background.
X-ray counterpart of the McStas instrument templateLaue.
```

## Examples

- **Test: Detector: det_I=7.29e+05**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reflections | str | Single crystal reflection list, LAU format | "adrenaline.lau" |
| E0 | keV | Mean energy of the white beam | 12.5 |
| dE | keV | Energy half spread of the white beam | 7.5 |

## Links

- [Source code](Template_Laue.instr) for `Template_Laue.instr`.

---
