# The `Test_MX_crystal_compare` Instrument

*McXtrace: MX_crystal and Single_crystal side by side, in the same beam.*

## Identification

- **Site:** Tests_samples
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** January 2027

## Description

```text
Depending on input-parameter 'branch', the photons go to either
of two identical 0.1 mm crystals: MX_crystal or
Single_crystal. The resulting output is measured by a spherical detector.
The two test-scenarios allows to directly compare the simulated diffraction
patterns pixel by pixel. The default crystal is lysozyme.

Single_crystal is used with single scattering (order=1), as in MX_crystal. It has no
polarisation factor, so this is applied after it here, for the unpolarised beam along z.

For protein crystals Single_crystal is slow, so use a high value of SPLITS there.

With dmin set, reflections is a structure file, which only MX_crystal can read.
```

## Examples

- **Test: branch=1 Detector: psd_I=1.591e-3**
- **Test: branch=1 stride=0 Detector: psd_I=1.591e-3**
- **Test: branch=2 SPLITS=100 Detector: psd_I=1.591e-3**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reflections | str | Reflection list, or structure file if dmin is set | "6lyz.lau" |
| material_datafile | str | File with the absorption of the crystal, "NULL": none | "NULL" |
| dmin | AA | Resolution limit for a structure file, needs gemmi (see MX_crystal) | 0 |
| solvent | 1 | 1: fill a structure file with water between the molecules | 0 |
| mosaic | arc minutes | Mosaic of the crystal, FWHM | 3 |
| stride | 1 | MX_crystal tests one in 'stride' lattice rows, 0: automatic, 1: all | 1 |
| E0 | keV | Mean energy | 12.67 |
| dE | keV | Half width of the energy band | 0.1 |
| SPLITS | 1 | SPLIT before the sample | 1 |
| branch | 1 | Choice of MX_crystal (=1) or Single_crystal (=2) sample | 1 |

## Links

- [Source code](Test_MX_crystal_compare.instr) for `Test_MX_crystal_compare.instr`.

---
