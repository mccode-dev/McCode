# The `Union_particle_test_process` Component

*McStas: Union_particle_test_process component*

## Identification

- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Provides deterministic process callbacks and can deliberately modify
forbidden particle fields to exercise Union safe mode.
```


## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| sigma | barns | Test scattering cross section | 30 |
| interact_fraction | 1 | Fraction of scattering events assigned to this process | 0.75 |
| corrupt | 1 | 0 modifies the query, 1 also modifies scattering, 2 leaves both unchanged, 3 modifies only scattering | 0 |
| init | string | Deprecated and unused compatibility parameter | "" |

## Links

- [Source code](Union_particle_test_process.comp) for `Union_particle_test_process.comp`.

---
