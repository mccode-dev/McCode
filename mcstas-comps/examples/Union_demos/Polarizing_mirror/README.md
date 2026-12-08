# The `Polarizing_mirror` Instrument

*McStas: A coated iron blade splits an unpolarized beam into two polarized beams.*

## Identification

- **Site:** Union_demos
- **Author:** McStas contributors
- **Origin:** McStas
- **Date:** December 2026

## Description

```text
A collimated beam grazes the local +x face of a thin powder iron blade in
air. NCrystal supplies the bulk scattering and absorption for both
materials. The coating preferentially reflects spin-up neutrons along the
blade's local +y axis; the straight-through beam is enriched in spin-down.

Both beam monitors measure the mean polarization along +y. The reflected
monitor follows twice the grazing angle; the transmitted monitor stays on
the incident axis. The absorption loggers map mean sy and absorbed intensity
versus x and z in the air-box frame, including absorption in both air and iron.

Set Bx to enable a uniform lab-x magnetic field across the Union system.
It rotates the spin about x. The absorption logger records the spin at the
absorption position, and the beam monitors record it after leaving the field.

Example: mcrun -y -n 100000 Polarizing_mirror.instr Bx=0.04
```

## Examples



## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| wavelength | AA | Central incident wavelength | 4.5 |
| grazing_angle | deg | Positive yaw of the blade relative to the incident beam | 0.7 |
| Bx | mT | Signed field along lab x inside the Union system (0 turns it off) | 0.15 |

## Links

- [Source code](Polarizing_mirror.instr) for `Polarizing_mirror.instr`.

---
