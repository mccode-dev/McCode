Changes in McStas/McXtrace 3.11.2

## Highlights

* **Physics and unit fixes**: `focus_aw`/`focus_ah` are now converted from degrees to radians in `Magnon_bcc`, `Sans_spheres`, `Phonon_BvK_PG` and all `SasView_*` components (and in McXtrace `Fluorescence`, `FluoPowder`, `FluoCrystal`, `Saxs_spheres` and `SasView_*`). `Magnon_bcc` weights were 629.6 times too large, `Single_magnetic_crystal` could not reach most reflections, and `KDSource` weights from `MCPL_output` files with `weight_mode=1` were about 1e8 too high. *Note: results for these components change, some substantially.* By @henrikjacobsenfys, @ebknudsen and @willend.
* **Polarizing mirrors in Union**: the new `Pol_mirror_surface` brings the `Pol_mirror` spin-dependent reflection model to Union surface stacks, and Union now carries the neutron spin through magnetic fields and absorption logging. A new `Polarizing_mirror` Union demo shows a coated iron blade splitting an unpolarized beam into two polarized beams. By @mads-bertelsen-agentic.
* **Spin precession under gravity**: in magnetic fields, the spin now precesses along the gravity parabola, also on backpropagation. Fields are registered once in `INITIALIZE` and pushed by id onto a small stack carried by each neutron, so tracing allocates nothing, and `Pol_tabled_field` uses the shared stack. Rays that never reach a plane under gravity are now absorbed instead of left alive off the plane. *Note: results with gravity and magnetic fields can change.* The field still only turns the spin: the Stern-Gerlach force of a field gradient on the trajectory is not included yet (#3307). By @willend.
* **Static analysis across the code base**: a five-part sweep with `clang --analyze` fixed leaks, unchecked allocations, uninitialised values, out-of-bounds reads and a use-after-free in the runtime, the Union framework and the McStas and McXtrace libraries. The linter now runs in CI on changed instruments and nightly on all of them, with summary tables. By @willend and @henrikjacobsenfys.
* **Union particle refactor**: Union processes, surfaces, loggers and conditionals now work on a shared particle state, with less copying during transport. A new `safe_mode=1` on `Union_master` stops a run when a process breaks the callback contract. Union memory is now freed properly, long name lists no longer overflow fixed buffers (fixes #2788), and overlap and containment tests are corrected for cones, boxes, cylinders and meshes (fixes #3216). By @mads-bertelsen-agentic, @henrikjacobsenfys, @lomholy-agentic and @willend.
* **Compiler errors point at your source again**: the generated C carries `#line` directives once more, also across `%include`, so compiler messages and debuggers show the `.comp`, `.instr` or library line. `--info` and the `.sim` header report whether a binary was built with MPI, OpenACC and NeXus. By @willend.
* **Faster user variables**: components access `USERVARS` by offset instead of by name, without string comparisons per ray, also on GPUs. `Source_adapt`, `Res_monitor`, `TOFRes_monitor`, `Rotator`/`Derotator` and `Monochromator_curved` use it. By @willend.
* **Renames and removals**: `geometry-mesh-lib` is renamed `mccode-mesh-lib`, with the `gmesh` prefix now `mccode_mesh`, to avoid a clash with gmsh (#3293). The unused OpenCL support, `r-interoff-lib` and the nlib `intersection` helper are removed. By @willend.

* **3.11.1 replaced by 3.11.2**: in 3.11.1, every instrument using `Union_master` failed to compile, because it still called `PROP_MAGNET` with one argument after the change to four. 3.11.2 fixes this. By @willend.

## What's Changed

### Common to McStas and McXtrace

#### Runtime and code generator
* `#line` directives restored in the generated C, also across `%include`, and MPI, OpenACC and NeXus build flags reported by `--info` and in the `.sim` header, with a design note, by @willend in #3284
* `USERVARS` accessed by offset with `particle_uservar_offset()` and the `PARTICLE_USERVAR` macros, also on GPUs, with a design note and an updated `Unittest_USERVARS_TYPES`, by @willend in #3273 (from #3257)
* `SPLIT` branch end points drawn in the right frame in `mcdisplay`, by @willend in #3283
* `clang --analyze` fixes in the runtime and common libraries (`mccode-r`, `read_table-lib`, `interpolation-lib`, `adapt_tree-lib`, `monitor_nd-lib`; #3247, #3286, #3294), the McXtrace libraries (`box_intersect` on grazing rays, `perfect_crystals-lib`, `reflectivity-lib`; #3251) and the McStas libraries (`cov-lib`, `ess_source-lib`, `polyhedron`, `supermirror-lib`, `eigen`; #3250), by @willend
* `geometry-mesh-lib` renamed `mccode-mesh-lib` and its `gmesh` prefix `mccode_mesh`, by @willend in #3297 (fixes #3293)
* Unused OpenCL support (#3276), `r-interoff-lib` and the nlib `intersection` helper (#3278) removed, by @willend
* New library tests `Test_lib_mcvine_lib` (#3277) and `Test_lib_eigen` (#3279), and READMEs for the `mcvine_union_lib` and `union_ncrystal` tests (#3280), by @willend

#### Polarisation and gravity
* Spin precession along the gravity parabola, reversed on backpropagation, with a fixed field transform. The field stack uses a static registry (`mcmagnet_register` in `INITIALIZE`, push by id), with up to 8 fields packed into each neutron, and errors stop the run, also on GPUs. `Pol_tabled_field` pushes onto the stack instead of its own stepper, and `Pol_Bfield` and `Foil_flipper_magnet` are updated. Dead magnet-stack code is removed, the McStas manual's field-stack section is updated, and `Test_lib_pol_lib` checks the precession. `Union_master` calls `PROP_MAGNET` with the four arguments it now takes, fixing the compile failure of all Union instruments in 3.11.1, in #3317. Not yet supported: the Stern-Gerlach force, which would deflect the trajectory in a field gradient depending on the spin (#3307). By @willend in #3253
* `PROP_X0`/`PROP_Y0`/`PROP_Z0` with gravity absorb a neutron that never reaches the plane, and `PROP_GRAV_DT` absorbs NaN/Inf weights like `PROP_DT`, with a new `Test_lib_mcstas_r`. The interpolator's k-d tree lookup is CPU only, so pol-lib instruments run on GPUs. By @willend in #3253

#### Union
* Union particle refactor: callbacks work on a shared particle state with transport snapshots, loggers and conditionals get a `const` particle, and `Union_master` `safe_mode=1` stops on contract violations. New `Test_union_particle` and library smoke tests, by @mads-bertelsen-agentic in #3095, with its test logs limited (#3305)
* Union memory: `clang --analyze` fixes including a use-after-free and a broken bounding-sphere check (#3248), what `Union_master`, `union-lib` and the 3D loggers allocate is freed (#3265, by @henrikjacobsenfys, fixes #3264), material process arrays freed only after the history file is written (#3256), and name lists no longer overflow fixed buffers (#3166, fixes #2788), by @willend
* Union geometry: the cone-box overlap test uses a correct bounding sphere (#3298) and cylinder containment no longer leaks (#3299), by @mads-bertelsen-agentic. No volume counts as completely within a mesh parent, since a mesh may be non-convex, and a cylinder parent with a mesh child is handled, with new `Test_lib_union_lib` checks, by @lomholy-agentic in #3306 (fixes #3216)

#### Visualisation and GUI
* `mcdisplay-webgl(-classic)`: the space bar pauses or continues the tour (#3304), and in `mcdisplay-webgl-classic` setting the surface opacity to 0 turns Lines on (#3310), by @willend

#### Testing (`mctest`)
* `mctest` adds monitor data only to a finished display (#3245, fixes #3244), reports lint results once per instrument with warning counts (#3246, #3296), reports instruments skipped by `--skipnontest` as "SKIPPED - NO %Test" (#3292), and writes a `summary.txt` per result folder, linked from `mcviewtest` (#3303). `mcviewtest` has no double slash in plot links (#3289), by @willend

#### Installation, platforms and packaging
* For contributors: the clang linter runs on changed instruments in basic tests and on all instruments in a nightly job, with summary tables (#3246, #3252, #3255, #3288, #3291, #3294); older CI runs of a pull request are cancelled on a new push (#3281); a simpler PR template, with a full CI run on runtime changes (#3274); `AGENTS.md` rules for `Test_lib` instruments, the clang formatter and `isnan`/`isinf` instead of `isfinite`, which NVIDIA builds cannot link (#3274, #3282, #3311); the v3.10.5 install docs (#3242), and the release docs and install docs for v3.11.1 (#3312, #3316), by @willend

### McStas only

#### Union
* New `Pol_mirror_surface` for Union surface stacks, using the `Pol_mirror` model with a polarization axis set on the owning geometry. Union keeps the spin through magnetic-field precession and absorption logging. New `Polarizing_mirror` demo and `Test_Pol_mirror_surface`, shared per-channel reflectivity lookup in `ref-lib` (fixing spin-down-only table loading), and clearer `Pol_mirror` docs. By @mads-bertelsen-agentic in #3260

#### Samples
* `focus_aw`/`focus_ah` converted from degrees to radians in `Magnon_bcc`, `Sans_spheres`, `Phonon_BvK_PG` and the `SasView_*` components and their generator, with an updated `Test_Magnon_bcc_2D` target, by @henrikjacobsenfys in #3267 (fixes #3266). *Results change.*
* `Magnon_bcc`: no `K2V` in the Jacobian of the delta function, which made every weight 629.6 times too large; the two examples' test targets are rescaled, by @henrikjacobsenfys in #3269. *Results change.*
* `Single_magnetic_crystal`: the reflection list is sorted by τ, so reflections the search skipped are reached (*results change*), the unit cell is checked, memory leaks and error codes are fixed, and the atom file format is documented, by @ebknudsen in #3106
* `IncoherentPhonon_process` checks its file opens and cache reads (#3285), and `Texture_process` writes its rejection statistics only when it opens (#3271, by @henrikjacobsenfys), by @willend

#### Sources
* `KDSource`: weights scaled by `initial_ray_count`, as in `MCPL_input`, so files from `MCPL_output` with `weight_mode=1` give the right intensity (*results change*), and the bandwidth file follows the MCPL file under MPI, also on Windows, by @willend in #3300
* `ESS_butterfly`: in TBL mode each cold wing is weighted for half the sampling, and the collimated brilliance monitors of the MCPL and `Guide_curved` tests are mirrored for sectors N and S, by @willend in #3301
* `Source_gen` sets `rf` for angular focusing (#3287), and `Source_gen4` gets a `target_index` (#3261), by @willend
* `Source_adapt` runs on GPUs, and the `Test_Source_adapt` reference value is updated, by @willend in #3258, #3272

#### Other components and examples
* `Guide_curved` resets wall-hit times on each pass, and `ESS_butterfly_MCPL_test` smears around the neutron direction (*results change when `thres` is set*), by @willend in #3295
* `mcvine-lib`: `clang --analyze` fixes, by @willend in #3249
* `PSI_ICON`: geometry and focusing adapted, with a variable aperture, by @willend in #3261, #3262
* `Tools_ONION` and `TOF_Reflectometer` display again, by @willend in #3258
* `SANSNanodiscsWithTags` and the other nanodisc models call the real Bessel J0 on GPUs (CPU results unchanged), by @willend in #3305

### McXtrace only
* `focus_aw`/`focus_ah` converted from degrees to radians in `Fluorescence`, `FluoPowder`, `FluoCrystal`, `Saxs_spheres` and the `SasView_*` components, by @henrikjacobsenfys in #3267. *Results change.*
* `SOLEIL`: DIFFABS and SIXS swapped in the beamline sequence, by @farhi in #3243

**Full Changelog**: https://github.com/mccode-dev/McCode/compare/v3.10.5...v3.11.2

