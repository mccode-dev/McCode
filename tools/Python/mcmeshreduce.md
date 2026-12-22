[&larr; back to overview](README.md)

# mcmeshreduce / mxmeshreduce

Reduces the number of faces in an OFF, STL, OBJ or PLY mesh, e.g. to speed up tracing of large geometry files:

```
mcmeshreduce -r 90 input.stl output.off
```

| Option | Description |
|---|---|
| `input` | input mesh file |
| `output` | output mesh file, format from the extension (e.g. `.off`, `.stl`) |
| `-r`, `--reduction PCT` | percentage of faces to remove, from 0 to below 100 |
| `-n`, `--faces N` | wanted number of faces, at least 4; a mesh that already has no more than `N` is not reduced |
| `--lossless` | only merge exactly flat regions |

Give exactly one of `-r`, `-n` and `--lossless`. The boundaries of open meshes are kept fixed. A warning is given if a closed mesh is no longer closed after the reduction.

Requires `trimesh` and `fast-simplification`.

---
[&larr; back to overview](README.md)
