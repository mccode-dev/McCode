# McStas / McXtrace User Tools Cheat Sheet

Source: `McCode/tools/Python` (plus `McCode/tools/matlab` for the legacy Matlab/Octave/iFit variants)

**Naming convention:** almost everything named `mc<something>` on the McStas
side has a direct `mx<something>` counterpart on the McXtrace side, built
from the *same* source, with the neutron/photon ("particle") wording
and a few McStas-only options (e.g. `--gravity`, time-of-flight mode)
adjusted accordingly. Where a tool has several rendering **variants**
(html / matplotlib / pyqtgraph / webgl / ...), the variant is appended after
a dash, e.g. `mcplot-html` / `mxplot-html`.

**On the commandline:** Most tools accept `--help`

## Tool-class pages

| Page | Covers |
|---|---|
| [Code generators](codegen.md) | `mcstas`/`mcxtrace`, `mcstas-pygen`/`mcxtrace-pygen`, `mcstas-jupylab`/`mcxtrace-jupylab` |
| [mcgui](mcgui.md) | `mcgui` / `mxgui` |
| [mcedit-web](mcedit-web.md) | `mcedit-web` / `mxedit-web` |
| [mcedit-qt](mcedit-qt.md) | `mcedit-qt` / `mxedit-qt` |
| [mcrun](mcrun.md) | `mcrun` / `mxrun` |
| [mcplot family](mcplot.md) | `mcplot` / `mxplot`, `mcplotdiff` / `mxplotdiff`, `mccoplot` / `mxcoplot` — html / matplotlib / pyqtgraph / plopp / matlab variants |
| [mcmerge](mcmerge.md) | `mcmerge` / `mxmerge` |
| [mcmeshreduce](mcmeshreduce.md) | `mcmeshreduce` / `mxmeshreduce` |
| [mcdisplay family](mcdisplay.md) | `mcdisplay` / `mxdisplay` — pyqtgraph (default) / matplotlib / webgl / webgl-classic / plopp / cad / mantid / matlab variants |
| [mctest family](mctest.md) | `mctest` / `mxtest`, `mcviewtest` / `mxviewtest`; [statistical acceptance](mctest-statistics.md) of test values |
| [mcdoc](mcdoc.md) | `mcdoc` / `mxdoc` |

## Quick reference: which tool for which job?

| I want to... | Use |
|---|---|
| Compile an `.instr` file to C directly (rarely needed by hand) | [`mcstas` / `mcxtrace`](codegen.md#mcstas-mcxtrace) |
| Convert an `.instr` model to Python for use with McStasScript | [`mcstas-pygen` / `mcxtrace-pygen`](codegen.md#mcstas-pygen-mcxtrace-pygen-convert-an-instrument-to-python) |
| Explore an instrument interactively in Jupyter via McStasScript | [`mcstas-jupylab` / `mcxtrace-jupylab`](codegen.md#mcstas-jupylab-mcxtrace-jupylab-explore-an-instrument-in-jupyter) |
| Edit/compile/run instruments interactively | [`mcgui` / `mxgui`](mcgui.md) |
| Edit an instrument in the web browser, as component blocks and code | [`mcedit-web` / `mxedit-web`](mcedit-web.md) |
| The same in a Qt window, with the run dialogue and configuration of mcgui | [`mcedit-qt` / `mxedit-qt`](mcedit-qt.md) |
| Run a simulation from the command line, or a parameter scan/optimisation | [`mcrun` / `mxrun`](mcrun.md) |
| Plot one simulation's results | [`mcplot-{html,matplotlib,pyqtgraph,plopp}` <br> `mxplot-{html,matplotlib,pyqtgraph,plopp}`](mcplot.md#mcplot-mxplot) |
| Compare exactly two simulations (`a - b`) | [`mcplotdiff-{html,matplotlib,pyqtgraph}` <br> `mxplotdiff-{html,matplotlib,pyqtgraph}`](mcplot.md#mcplotdiff-mxplotdiff) |
| Overlay 2+ simulations for direct comparison | [`mccoplot-{html,matplotlib,pyqtgraph}` <br> `mxcoplot-{html,matplotlib,pyqtgraph}`](mcplot.md#mccoplot-mxcoplot) |
| Merge separate runs into one with better statistics | [`mcmerge` / `mxmerge`](mcmerge.md) |
| Reduce the number of faces in an OFF/STL/OBJ/PLY mesh | [`mcmeshreduce` / `mxmeshreduce`](mcmeshreduce.md) |
| Visualise instrument geometry + particle trajectories | [`mcdisplay-{pyqtgraph,matplotlib,webgl,webgl-classic,plopp}` <br> `mxdisplay-{pyqtgraph,matplotlib,webgl,webgl-classic,plopp}`](mcdisplay.md) |
| Export instrument geometry to a CAD file | [`mcdisplay-cad` <br> `mxdisplay-cad`](mcdisplay.md#mcdisplay-cad-mxdisplay-cad-bonus-export-instrument-geometry-to-cad) |
| Export instrument geometry to a Mantid IDF (`.xml`) | [`mcdisplay-mantid` <br> `mxdisplay-mantid`](mcdisplay.md#mcdisplay-mantid-mxdisplay-mantid-export-mantid-instrument-definition) |
| Plot/display results in Matlab, Octave, or iFit instead | [`mcplot-matlab` / `mxplot-matlab`](mcplot.md#mcplot-matlab-mxplot-matlab-legacy-matlaboctaveifit-variant) <br> [`mcdisplay-matlab` / `mxdisplay-matlab`](mcdisplay.md#mcdisplay-matlab-mxdisplay-matlab-legacy-matlaboctaveifit-variant) |
| Test/benchmark the whole instrument library against a McCode installation | [`mctest` / `mxtest`](mctest.md#mctest-mxtest) |
| Build a browsable pass/fail + diff report from `mctest` results | [`mcviewtest` / `mxviewtest`](mctest.md#mcviewtest-mxviewtest) |
| Generate/browse instrument & component documentation | [`mcdoc` / `mxdoc`](mcdoc.md) |
| Plot the resolution ellipsoid from `Res_monitor` output *(McStas only)* | `mcresplot` (no page: see `mcresplot --help`) |
