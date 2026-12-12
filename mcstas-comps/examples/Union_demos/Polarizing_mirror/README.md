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
the incident axis. Plot absorbed_spin.dat for mean sy at the absorption
positions and absorbed_intensity.dat for absorbed intensity. Both maps use x
and z in the air-box frame and include absorption in both air and iron.

Bx controls the uniform magnetic field along lab x across the Union system.
It defaults to 0.15 mT; set Bx=0 for a field-free comparison. The field causes
spin precession about x. The absorption logger records spin at the absorption
position, and the beam monitors record it after the neutrons leave the field.

For smoother maps at the default field, run:
mcrun -y -n 3e7 Polarizing_mirror.instr
```

## Examples

- **Test: -n100000 Bx=0.0 Detector: reflected_I=0.999394**
- **Test: -n100000 Bx=0.0 Detector: transmitted_I=-0.843346**
- **Test: -n100000 Bx=0.04 Detector: reflected_I=-0.485687**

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
