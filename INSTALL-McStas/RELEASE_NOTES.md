Changes in McStas/McXtrace 3.10.5

## Highlights

* **Obsolete Vitess, MCNP and Tripoli4 interfaces removed**: the `Vitess_input`/`Vitess_output`, `Virtual_mcnp_*` and `Virtual_tripoli4_*` components, `Vitess_ChopperFermi` and the obsolete `Beam_spy` and `SasView_model` are gone, together with `vitess-lib`. Use MCPL to exchange particles with other codes. `Virtual_input`/`Virtual_output` stay in the obsolete components. By @willend.
* **Wider test coverage, with the bugs it found fixed**: new test instruments for about 15 components, which turned up and fixed bugs in `Guide_four_side` (R0, table weight), `multi_pipe` (hole grid), the Bispectral mirrors (back-side hits), the cylindrical TOF monitors (2θ binning, end caps), `Source_adapt`, `SANS_Liposomes_Abs` (zero output), `Pol_bender_tapering` and the `File` component under MPI. *Note: results for these components can change.* By @willend.
* **Physics fixes**: Union `PhononSimple_process` finds the nearest fcc Bragg point correctly and uses the phonon wavevector in Å⁻¹, `SNS_source_analytic` samples time correctly with `sample_t=1`, and the SANS/SAXS nanodisc models are accurate for small arguments. *Note: results for these components change.* By @henrikjacobsenfys and @willend.
* **Very long runs on Windows**: `--ncount` above 2³² is now traced in full on Windows. By @henrikjacobsenfys and @willend.
* **Cleaner code and documentation**: all components and instruments are formatted with `mccode-clangformat`, and a new linter in CI checks doc headers, parameter docs and formatting. `mcrun --c-lint` now uses the much faster `clang --analyze`, and `mcgui` shows parameter docs in the Insert Component dialog again. By @willend.
* **`Mirror_toroid` (McXtrace) supports concave mirrors**: a new `concave` parameter (default 0, as before), checks of the geometry at start-up and a corrected display. By @farhi and @willend.

## What's Changed

### Common to McStas and McXtrace

#### Running simulations (`mcrun`/`mxrun`, `mcgui`/`mxgui`)
* `mcrun -y` is forwarded to the display started by `--autodisplay`, by @willend in #3208
* `mcrun --c-lint` uses `clang --analyze` instead of `cppcheck` (10–30 s per instrument instead of minutes), with the build's include and define flags. The flag conversion for `cl.exe` on Windows is fixed. By @willend in #3217
* `mcgui`/`mxgui`: the Insert Component dialog shows parameter docs again, by @willend in #3218

#### Runtime and code generator
* `--ncount` above 2³² is traced in full on Windows (ray count kept in 64 bits), and `gpu_innerloop` is capped at `INT_MAX` under OpenACC with a note, by @henrikjacobsenfys and @willend in #3230
* Three bugs found by static analysis: `SNS_source_analytic` time sampling with `sample_t=1` (*results change*), an unset value in `solve_2nd_order` and a wrong pointer in `pol-lib`, by @willend in #3214

#### Documentation and code style
* All components (#3213) and instruments (#3233) formatted with `mccode-clangformat`; whitespace only, by @willend
* New `mccode-check-doc-params` linter in CI: parameter docs (`%P`), descriptions (`%D`), formatting, and header and `DEFINE` names matching the file name. It found and fixed many doc headers, and `mcdoc` pages from CI are available for review. By @willend in #3211, #3232, #3234
* Example instrument headers write `[parameters=values]` instead of `<...>`, which `mcdoc` dropped as HTML tags, by @willend in #3219

#### Installation, platforms and packaging
* `mccode-create-conda-yml` leaves out `clang` (its linker breaks NVIDIA builds) and notes it for `--c-lint`, by @willend in #3217
* For contributors: parked items covered elsewhere removed (#3212), and the v3.10.4 install docs (#3207), by @willend

### McStas only

#### Removed components
* Vitess, MCNP and Tripoli4 readers and writers removed with `vitess-lib`: `Vitess_input`, `Vitess_output`, `Vitess_ChopperFermi`, `Virtual_mcnp_input`, `Virtual_mcnp_output`, `Virtual_mcnp_ss_input`, `Virtual_mcnp_ss_output`, `Virtual_mcnp_ss_Guide`, `Virtual_tripoli4_input`, `Virtual_tripoli4_output`, and the obsolete `Beam_spy` and `SasView_model`, with the `Vin_test`, `Vout_test` and `vinput2mcpl` examples. By @willend in #3219
* Parked `Monitor_Sqw` (replaced by `Sqw_monitor`) and `MCPL_merge` (replaced by `mcpltool --merge`) removed, by @willend in #3212

#### Component fixes and new tests
* Inventory cleanup with new tests and fixes, by @willend in #3219:
  * `Guide_four_side`: R0, table weight and an uninitialised wall index fixed
  * `multi_pipe`: generated hole grid fixed
  * Bispectral mirrors: back-side hits and transmitted reflection fixed
  * Cylindrical TOF monitors: end-cap exits skipped, `restore_neutron` honoured on misses, 2θ binning fixed
  * `Source_adapt`: dropped `DECLARE` variables restored
  * `SANS_Liposomes_Abs`: zero output fixed
  * `Pol_bender_tapering`: absorbs at top and bottom only before the exit
  * `Pol_bender` and `Vertical_Bender`: distance threshold scaled with the radius
  * `Sapphire_Filter` gets an exit aperture, `SiC` a display, and uninitialised values found by `clang --analyze` are fixed
  * New tests: `Test_Guide_four_side`, `Test_multi_pipe`, `Test_Bispectral_mirrors`, `Test_Monitors_cyl`, `Test_Monitors_flat`, `Test_Mask`, `Test_PerfectCrystal` (vs NCrystal), `Test_Sapphire_filter` (vs `NCrystal_filter`), `Test_SiC` (vs `Multilayer_Sample`), `Test_Pol_bender_tapering`, `Test_Source_adapt`, `Test_Source_multi_surfaces`, `Test_AF_HB_1D` and `Test_abs_logger_1D_time`
* `File`: with MPI only the master process writes the file, so other processes no longer read a truncated file, and `test_File` gets a `%Test`. `Demo_shape_primitives` adds `Shape_simple`. By @willend in #3222
* `FermiChopper`: a slit package as long as the cylinder diameter is adjusted, by @henrikjacobsenfys in #3228
* Union `PhononSimple_process`: nearest fcc Bragg point by distance and parity, phonon wavevector in Å⁻¹, and the energy-gain side searched as the loss side, by @henrikjacobsenfys and @willend in #3229
* OpenACC fixes: `TOF_PSDmonitor` with atomic updates, `SiC`, and the nanodisc models with series for small arguments (*small numerical change*), plus an updated `FZJ_BenchmarkSfin2` test value, by @willend in #3231

### McXtrace only
* `Mirror_toroid`: concave geometry with a new `concave` parameter (default 0, compatible), geometry checks in `INITIALIZE`, the aperture re-checked at the true reflection point, and display and doc updates, by @farhi and @willend in #3209
* `SAXSCurve` closes its curve file, and `Test_SAXS` now tests it, by @willend in #3224
* SAXS nanodisc models: series for small arguments, as in McStas, by @willend in #3231

**Full Changelog**: https://github.com/mccode-dev/McCode/compare/v3.10.4...v3.10.5

