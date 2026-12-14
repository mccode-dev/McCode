# The `ESS_BIFROST_shielding` Instrument

*McStas: Model of the ESS BIFROST guide that illustrates gamma-production estimates with Logger_nD_capture*

## Identification

- **Site:** ESS
- **Author:** Rodion Kolevatov, IFE <rodion.kolevatov@ife.no>
- **Origin:** IFE
- **Date:** 2020/01

## Description

```text
This model of the ESS BIFROST guide illustrates the estimate of gamma production in the guide
coatings, as described in the publications <a href="https://doi.org/10.3233/JNR-190123">https://doi.org/10.3233/JNR-190123</a>,
<a href="https://doi.org/10.3233/JNR-180088">https://doi.org/10.3233/JNR-180088</a> and <a href="https://doi.org/10.1016/j.nima.2018.12.069">https://doi.org/10.1016/j.nima.2018.12.069</a>.

An important note from the author:
Please note that the capture estimates are only sensible for guides with
borosilicate glass substrate. If the substrate is, e.g. copper, the dose rates from neutrons transmitted
through the coating and captured in the substrate will overshoot the coating contribution significantly,
so that shielding has to be enforced by few tens of centimeters of concrete.

The loggers NiCapture_* and TiCapture_* give the neutron weight captured in the Ni and Ti layers
of the coatings, one pair per guide section: the expanding ellipse (3), the straight section (2)
and the four parts of the focusing ellipse (1_1 to 1_4). TotalCapture gives all weight lost in
these sections. All are along the distance z from the moderator. The McStas 2 version also fed
these to Shielding_calculator and Dose_calculator, which are not part of McStas.

Accuracy: each logger uses one m per wall, the mean over the segments of its elliptic guide.
Compared to the m at each hit, this puts Ti capture about 9% low overall and about 18% low in
the expanding ellipse; Ni is barely affected. For a more detailed study, cut the guides into more,
shorter components, each with its own logger pair (at most 16 loggers per instrument), or use a
guide component that computes the capture itself at each reflection.

Changed from the McStas 2 version: straight_guide_2_2 now starts after straight_guide_2_1. Before,
it started 2 cm after the start of straight_guide_2_1, so the two overlapped, the straight section
was 61 m instead of 90 m and the guide ended at 132.7 m instead of 161.4 m. Virtual_output, which
is no longer in McStas, and its parameter makeVirtualSource are removed.

Example: ESS_BIFROST_shielding.instr WaveMin=1
```

## Examples

- **Test: Detector: NiCapture_3_I=1.20713e+09**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| WaveMin | AA | Minimum wavelength from moderator | 1 |
| WaveMax | AA | Maximum wavelength from moderator | 10 |
| E_0 | meV | Lowest energy in wavelength band - used for chopper settings | 4.0 |
| L_0 | AA | Alternative: highest wavelength in wavelength band - used for chopper settings | 0 |
| chopPulseOpening | s | Opening time of pulse shapping chopper | 0.004 |
| DivSlit0_width | m | Opening of Divergence Slit nr 0 | 0.1 |
| DivSlit1_width | m | Opening of Divergence Slit nr 1 | 0.1 |
| DivSlit2_width | m | Opening of Divergence Slit nr 2 | 0.1 |
| DivSlit3_width | m | Opening of Divergence Slit nr 3 | 0.1 |
| Npulse | 1 | Number of pulses to produce at the source | 1 |
| print | 1 | Bolean flag to print values of interest for debugging. mcdisplay does not work when this is set to 1 | 0 |
| printMValues | 1 | Bolean flag to indicate that M-values should be printed | 0 |
| power | MW | ESS accelerator power | 5.0 |
| BWopen | deg | Bandwidth-chopper opening angle - unused | 161 |

## Links

- [Source code](ESS_BIFROST_shielding.instr) for `ESS_BIFROST_shielding.instr`.
- See <a href="https://doi.org/10.3233/JNR-190123">https://doi.org/10.3233/JNR-190123</a>,
- <a href="https://doi.org/10.3233/JNR-180088">https://doi.org/10.3233/JNR-180088</a> and <a href="https://doi.org/10.1016/j.nima.2018.12.069">https://doi.org/10.1016/j.nima.2018.12.069</a>.

---
