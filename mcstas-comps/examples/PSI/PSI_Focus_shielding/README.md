# The `PSI_Focus_shielding` Instrument

*McStas: Special version of the FOCUS Spectrometer at PSI (Paul Scherrer Institute,Switzerland), adapted
to illustrate gamma-production estimates with Logger_nD_capture*

## Identification

- **Site:** PSI
- **Author:** Rodion Kolevatov, IFE <rodion.kolevatov@ife.no>, derived from work by Uwe Filges, PSI
- **Origin:** IFE
- **Date:** Jan 2004

## Description

```text
This instrument is a model of the FOCUS Spectrometer at PSI, Villigen, CH, modified to illustrate
the estimate of gamma production in the guide coatings, as described in the publications <a href="https://doi.org/10.3233/JNR-190123">https://doi.org/10.3233/JNR-190123</a>,
<a href="https://doi.org/10.3233/JNR-180088">https://doi.org/10.3233/JNR-180088</a> and <a href="https://doi.org/10.1016/j.nima.2018.12.069">https://doi.org/10.1016/j.nima.2018.12.069</a>.

An important note from the author:
Please note that the capture estimates are only sensible for guides with
borosilicate glass substrate. If the substrate is, e.g. copper, the dose rates from neutrons transmitted
through the coating and captured in the substrate will overshoot the coating contribution significantly,
so that shielding has to be enforced by few tens of centimeters of concrete.

The loggers NiCapture, TiCapture and TotalCapture give the neutron weight captured in the
Ni and Ti layers of the m=2 coating, and all weight lost, along the curved guide, bunker and
guide 3, as a function of the distance z from the moderator. The McStas 2 version also fed
these to Shielding_calculator and Dose_calculator, which are not part of McStas.
```

## Examples

- **Test: lambda=4.4 Detector: PSD_Fermi1_I=1.08177e+07**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| lambda | AA | Central source wavelength | 4.4 |
| dL | AA | Half-width of source wavelength distribution | 4.0 |
| chopp_ratio | 1 | Chopper radio Fermi Chopper to Disk Chopper | 1 |
| DET | deg | Detector angle | -69.9 |

## Links

- [Source code](PSI_Focus_shielding.instr) for `PSI_Focus_shielding.instr`.
- <a href="https://doi.org/10.3233/JNR-180088">https://doi.org/10.3233/JNR-180088</a> and <a href="https://doi.org/10.1016/j.nima.2018.12.069">https://doi.org/10.1016/j.nima.2018.12.069</a>.

---
