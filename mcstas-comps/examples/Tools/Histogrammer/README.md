# The `Histogrammer` Instrument

*McStas: Takes MCPL eventfile input and applies Monitor_nD to generate
histograms. Histograms can be chosen freely using the options string, see mcdoc Monitor_nD.comp*

## Identification

- **Site:** Tools
- **Author:** Peter Willendrup (peter.willendrup@risoe.dk)
- **Origin:** Risoe
- **Date:** 2007-03-19

## Description

```text
Takes MCPL eventfile input and applies
Monitor_nD to generate user-selectable neutron histograms.

The 'options' parameter allows to customize the type of histogram to generate.
We suggest:
"sphere theta phi outgoing previous" (this is the default)
"previous, multiple, auto, x, y, z, vx, vy, vz, hdiv, vdiv, tof, lambda"
"previous, auto, x, y"
"previous, auto, tof, lambda"

Example: mcrun Histogrammer.instr filename="events.mcpl.gz" options="sphere theta phi outgoing previous"
- Reads an MCPL event file and applies a spherical PSD
```

## Examples



## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| filename | string | Input MCPL event file | 0 |
| options | string | Specifies the histogramming rules used by Monitor_nD. It <b>MUST</b> contain the 'previous' word - see mcdoc Monitor_nD | "sphere theta phi outgoing previous" |
| xwidth | m | Horizontal width of detector, or diameter for banana,cylinder and sphere geometry | 0.1 |
| yheight | m | Vertical height of detector, for plate, cylinder, banana shape | 0.1 |

## Links

- [Source code](Histogrammer.instr) for `Histogrammer.instr`.
- <a href="../monitors/Monitor_nD.html">Monitor_nD</a> component (detector/histogrammer)
- <a href="../misc/MCPL_input.html">MCPL_input</a> component (MCPL event file)

---
