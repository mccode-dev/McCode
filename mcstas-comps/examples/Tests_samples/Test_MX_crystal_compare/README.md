# The `Test_MX_crystal_compare` Instrument

*McStas: MX_crystal and Single_crystal side by side, in the same beam.*

## Identification

- **Site:** Tests_samples
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
Depending on input-parameter 'branch', the neutrons go to either
of two identical 1 mm crystals: MX_crystal or
Single_crystal. The resulting output is measured by a spherical detector.
The two test-scenarios allows to directly compare the simulated diffraction
patterns pixel by pixel.

With the default order=1 and extra_order=2, Single_crystal allows one coherent
scattering and follows the incoherent scattering after it. This is what MX_crystal
approximates, so peaks and background agree. With extra_order=0 the peaks of
Single_crystal are too high, as they are not attenuated by incoherent scattering on
the way out. More than 2 makes no visible difference for leucine.

Single_crystal keeps at most MCSX_REFL_SLIST_SIZE (128) reflections per neutron,
which is enough for the default leucine.lau, but not for protein crystals. For
these, compile with a larger limit, e.g.
MCSTAS_CFLAGS_OVERRIDE="-O2 -DMCSX_REFL_SLIST_SIZE=20000" mcrun -c ...
On GPU the list is per thread, so there the limit can not be raised this much.
```

## Examples

- **Test: reflections=leucine.lau branch=1 Detector: psd_I=3.01e+05**
- **Test: reflections=leucine.lau branch=2 Detector: psd_I=3.01e+05**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| reflections | str | Reflection list | "leucine.lau" |
| mosaic | arc minutes | Mosaic of the crystal, FWHM | 10 |
| stride | 1 | MX_crystal tests one in 'stride' lattice rows, 0: automatic, 1: all | 1 |
| lambda | AA | Mean wavelength | 3 |
| dlambda | AA | Half width of the wavelength band | 1 |
| sigma_inc | barns | Incoherent cross section of both, 0: from file, -1: none | 0 |
| order | 1 | Single_crystal order of multiple scattering, 0: all, 1: single | 1 |
| extra_order | 1 | Single_crystal further scattering, incoherent only, after 'order' | 2 |
| SPLITS | 1 | SPLIT before the sample | 1 |
| branch | 1 | Choice of MX_crystal (=1) or Single_crystal (=2) sample | 1 |

## Links

- [Source code](Test_MX_crystal_compare.instr) for `Test_MX_crystal_compare.instr`.

---
