# The `Pump_probe` Instrument

*McXtrace: Design study of a pump and probe type instrument. The sample is an excitable molecule*

## Identification

- **Site:** DTU
- **Author:** Erik B Knudsen
- **Origin:** DTU Fysik
- **Date:** 2013

## Description

```text
A point source and a Chopper_simple form a short X-ray pulse, which probes a
Molecule_2state sample a time Dt after a laser pulse has excited a fraction
excitation_prob of the molecules. Scattering between PMN and PMX is recorded
on a 4pi PSD, a banana Monitor_nD and a flat PSD.
```

## Examples

- **Test: Pump_probe.instr Dt=2e-9 Detector: dpsd1_I=1.7077e-28**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| excitation_prob | 1 | Fraction of the molecules in solution that are excited at t=0. | 0.2 |
| Dt | s | Time delay between laser pulse exciting the sample and the x-ray pulse. | 100e-9 |
| PMN | deg. | Minimum scattering angle to be sampled | 0 |
| PMX | deg. | Maximum scattering angle to be sampled | 45 |

## Links

- [Source code](Pump_probe.instr) for `Pump_probe.instr`.

---
