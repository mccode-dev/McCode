Changes in McStas/McXtrace 3.11.3

## Highlights

* **SasView samples give absolute intensities**: the `SasView_*` components now scatter in absolute units, as sasmodels does: no extra 1/(4π), and I(q) normalised by the particle volume (the generator had written a volume of 1 for every model). The `poly_gauss_coil`, `teubner_strey`, `polymer_excl_volume` and `fcc_paracrystal` kernels are also fixed, and one generator now serves both McStas and McXtrace. *Note: results for all SasView components change, by the factor 4π/V and more for the fixed kernels.* By @MilanKlausz and @willend.
* **Every final speed found in dispersion samples**: `Phonon_simple`, `Magnon_bcc` and the Union `PhononSimple_process` now use a new `dispersion-roots-lib` that finds every root of the dispersion relation. The old search lost both roots when two fell close together (fixes #3259). *Note: results can change.* By @henrikjacobsenfys.
* **Guide and source fixes**: neutrons no longer slip through the inner wall of `Guide_curved` or the walls of `Pol_bender` at large radius, `Elliptic_guide_gravity` finds the first wall hit, and `SNS_source` reads its time table without an off-by-one and column shift. *Note: results for these components change.* By @willend.
* **Magnetic form factor in `Single_magnetic_crystal`**: the magnetic moment now includes the orbital moment (gS·S + gL·L; with gL = 0, S holds the total J and gS is the Landé g). The new `formfactor=1` option applies the Brown magnetic form factor from the atom file's j0/j2 coefficients. It is off by default. *Note: results for atom files with a non-zero orbital moment change.* By @ebknudsen.
* **New ESTIA components**: `Pol_spiral_mirror`, a polarising supermirror bent as a logarithmic spiral, and `Slit_scanning`, a slit whose opening moves with time, both from the ESS ESTIA instrument model, with test instruments. `Elliptic_guide_gravity` gets per-wall mirror waviness, received from Artur Glavic (PSI). By @willend.
* **Smoother `mcgui` and `mcrun`**: `mcgui` gets a usable dark mode (with a `--palette=dark|light` switch), context lists of component parameters and `RELATIVE` targets in the editor, and no longer crashes under PyQt6 on a "q" key. `mcrun` gains `--format=Mantid` (McStas), `--mpi=auto` with MPICH, and creates missing parent directories for `-d`. By @willend.

## What's Changed

### Common to McStas and McXtrace

#### GUI and running simulations
* `mcgui`/`mxgui`: readable editor and input fields (#3323) and lighter log and label colours (#3355) in dark mode, and a `--palette=dark|light` switch for desktops whose theme Qt cannot pick up (#3370), by @willend
* `mcgui`/`mxgui`: the editor lists a component's parameters after `(` or `,`, and earlier instances, `PREVIOUS` and `ABSOLUTE` after `RELATIVE`. The keyword list is completed from the grammar, and the Ctrl-Q check no longer crashes under PyQt6. By @willend in #3324
* `mcrun`: `--format=Mantid` as shorthand for `--format=NeXus --IDF`, shown as (Mantid) in `mcgui` (McStas only), and more detailed HDF5 messages (#3325); `--mpi=auto` works with MPICH (#3353); `-d` creates missing parent directories (#3351), by @willend
* `mctest` retries an MPI test once when `mpirun` fails to start (an occasional OpenMPI 5 problem), and OpenMPI is pinned to version 5 in the conda environments, by @willend in #2786

#### Visualisation
* `Text` gets an optional colour setting (empty by default, so the viewer picks the colour as before), by @willend in #3373

#### Code generator
* `GROUP` boundaries are correct after `REMOVABLE` components are dropped, with a design note and new `Test_GROUP` instruments, by @mads-bertelsen-agentic in #3335

#### SasView samples
* Absolute intensities as in sasmodels: no 1/(4π) in the scattered weight, and I(q) normalised by the volume from the model's parameter table. The `%Test` values of the SasView examples are scaled by 4π/V. By @MilanKlausz in #3341 (fixes #3338)
* `SasView_poly_gauss_coil` divides by z² as in sasmodels, by @MilanKlausz in #3342 (fixes #3339)
* `teubner_strey`, `polymer_excl_volume` (I(q) was 0 at large q·Rg) and `fcc_paracrystal` kernels fixed, by @MilanKlausz in #3346 (fixes #3345)
* One generator, `sasmodels2mccode.py`, for McStas and McXtrace, writing the components to `<flavour>-comps/sasmodels/`, by @willend in #3343

#### Runtime and libraries
* Linter warnings fixed in the shared libraries (`union-lib`, `mccode-mesh-lib`, `read_table-lib`, `monitor_nd-lib`, NeXus MPI output) and components, without changes to results (#3334, #3352), by @willend
* Library tests run 1000 rays instead of 10, so they also pass with MPI, by @willend in #3336

#### Installation, platforms and packaging
* `mcdisplay-webgl`: Vite updated to 6.4.6 (security alert; Vite only builds the static viewer), by @willend in #3374
* Tool documentation: `mcgui --palette`, a new `mcmeshreduce`/`mxmeshreduce` page, the `--trace` levels of the pyqtgraph and Mantid displays, the `mcrun --showcfg` values and `mctest --ncount 0`, by @willend in #3371
* For contributors: `AGENTS.md` asks every design note to check its impact on `mccode-antlr` (#3340), the nightly sites retry their deployment once (#3348), the ESS nightly survives failed reference runs (#3368), and the v3.11.2 install docs (#3320), by @willend

### McStas only

#### Samples
* `Phonon_simple`, `Magnon_bcc` and Union `PhononSimple_process` find every final speed with the new `dispersion-roots-lib`, with a `Test_lib_dispersion_roots_lib` instrument, by @henrikjacobsenfys in #3263 (fixes #3259)
* `PowderN` finds a CIF file in the data folder again, by @willend in #3357
* `Single_magnetic_crystal`: moment gS·S + gL·L (with gL = 0 for a total J with Landé g), new `formfactor` parameter (default 0) to apply the Brown form factor from j0/j2 coefficients, with the j2 term scaled by s² and no NaN for non-magnetic atoms, clearer atom-file docs, and a fixed coefficient in the example La2CuO4 file, with a form-factor `%Test` in `Test_single_magnetic_crystal`, by @ebknudsen in #3359

#### Optics and sources
* `Guide_curved`: neutrons no longer slip through the inner wall, by @willend in #3328
* `Pol_bender`: no wall leaks at large radius, by @willend in #3329
* `Elliptic_guide_gravity`: the first wall hit is found and the wall chosen at the hit (#3331), and per-wall mirror waviness (from Artur Glavic, PSI; unchanged results with all `wavy_*` zero), with walls without an m-value array using their scalar m (#3337), by @willend
* `Test_Guides_Curved` bends all four guides the same way, by @willend in #3330
* New `Pol_spiral_mirror` and `Slit_scanning` from the ESS ESTIA model (revised from components by Matsinos, Glavic and Stahn), with test instruments, by @willend in #3344. Back-face reflections of `Pol_spiral_mirror` leave through the front coating with the right absorption and spin dependence (#3347)
* `SNS_source`: off-by-one and column shift fixed when loading the time table, and an error if the file has no time data, by @willend in #3362
* `Monochromator_bent(_complex)`: negative mosaicity is rejected, and `radius_x=0` is treated as 10000 m with a warning, by @willend in #3369
* Linter fixes with small robustness changes in `ISIS_moderator`, `ViewModISIS`, `SNS_source`, `FermiChopper`, `Collimator_radial`, `Filter_gen` (#3360, #3365), `Brilliance_monitor` (peak index started at -1), `Pol_Bfield_stop`, `Pol_guide_vmirror`, `Monochromator_bent`, `Vertical_Bender` (#3364), `StatisticalChopper_Monitor` (#3365), `PSD_Detector` (#3356), `PowderN` and `templateTAS` (#3357), by @willend

### McXtrace only
* `Source_div` uses `fabs` for the gaussian radial divergence (*results change for `gauss_a=1` with `focus_ar`*), and `Source_gaussian`, `Source_pt` and `Wiggler` get linter fixes, by @willend in #3356
* `PowderN` linter fixes and memory handling (#3357), `PSD_monitor_coh` and the AstroX optics (#3363), by @willend

**Full Changelog**: https://github.com/mccode-dev/McCode/compare/v3.11.2...v3.11.3

