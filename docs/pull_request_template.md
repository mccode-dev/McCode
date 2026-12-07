_**Note:** Please remove all sections and bullets below that are not relevant for your PR._

### Free-form text area
_Please describe what your PR is adding in terms of features or bugfixes:_

--------------
### Declaration of use of AI-tools
* [ ] Please add a checkmark here if you used AI-tools during the work for this contribution
* Further, please describe how / where and for what the tools were used:
* AI-assisted commits must carry a `Co-Authored-By` line naming the tool, see [CONTRIBUTING.md](https://github.com/mccode-dev/McCode/blob/main/CONTRIBUTING.md)

--------------
### Development OS / boundary conditions
_Please describe what OS you developed and tested your additions on, and if any special dependencies are required:_


--------------
# PR Checklist for contributing to McStas/McXtrace
## For a coherent and useful contribution to McStas/McXtrace, please fill in _relevant parts_ of the checklist:
* **Linter results:** CI lints every changed instrument. See the "linter state" table on the summary page of the `mcstas-basictest` / `mcxtrace-basictest` run. The full output (`lint.log`, `lint_summary.txt`) is in `run_mctest/` (McXtrace: `run_mxtest/`) inside the `*-artefacts-with-lint-*` artifact of that run.
* ### My contribution includes patches to an **existing component** file
  * [ ] I have reviewed the `mcdoc` page of the component in the `mcdoc-pages` artifact of the `check-doc-params` CI run
  * [ ] I have ensured that basic use of the component is OK (e.g. an instrument using it compiles?)
  * [ ] I have used the `mcrun --c-lint` "linter" and followed advice to remove most / all warnings that are raised
* ### My contribution includes patches to an **existing** instrument file
  * [ ] I have reviewed the `mcdoc` page of the instrument in the `mcdoc-pages` artifact of the `check-doc-params` CI run
  * [ ] I have used `mcrun --c-lint` "linter" (or inspected linting output - see above note) and followed advice to remove most / all warnings that are raised
* ### My contribution includes a **new component** file
  * [ ] I have ensured that naming of parameters are in the style of existing components. (Please check the [McStas](https://github.com/mccode-dev/McCode/blob/main/mcstas-comps/NOMENCLATURE.md) or [McXtrace](https://github.com/mccode-dev/McCode/blob/main/mcxtrace-comps/NOMENCLATURE) NOMENCLATURE docs.)
  * [ ] I have ensured that component parameters are in the usually units of McStas or McXtrace (SI + neutron/x-ray 'usual' units)
  * [ ] I have reviewed the `mcdoc` page of the component in the `mcdoc-pages` artifact of the `check-doc-params` CI run
  * [ ] I have ensured that basic use of the component is OK (e.g. an instrument using it compiles?)
  * [ ] I have included a corresponding **example** instrument and will fill in the **new instrument** section below
  * [ ] My new component is added within the `contrib` component category
* ### My contribution includes a **new instrument** file
  * [ ] I have reviewed the `mcdoc` page of the instrument in the `mcdoc-pages` artifact of the `check-doc-params` CI run
  * [ ] I have ensured that basic use of the instrument is OK (e.g. it compiles?)
  * [ ] ... and provided reasonable default parameters in that instrument that produce reasonable output
  * [ ] ... and maybe even added a `%Test:` line (or a `%TestScan:` line for a parameter scan) to describe expected behaviour
  * [ ] I have used `mcrun --c-lint` "linter" (or inspected linting output - see above note) and followed advice to remove most / all warnings that are raised
  * [ ] My new instrument is added within the `examples` hierarchy in a folder in the style of `examples/ESS/New_stuff/New_stuff.instr`
  * [ ] My new instrument has a new, unique filename, not clashing with existing example instruments
  * [ ] My new instrument folder has a `README.md` generated with `mcdoc --md --in-repo --dir <instrument folder>`
  * [ ] My new instrument requires a data/input file. If the datafile is _specific_ for my instrument I have left it in the same `example` folder, but if general use I have placed it in the global `data` folder.
* ### My work touches the code-generator in mccode/src
  * [ ] I have added reasoning and documentation for the change through an ADR record in our [GRAMMAR](https://github.com/mccode-dev/McCode/tree/main/docs/GRAMMAR) section
* ### My work touches / adds to the runtime lib code (.c,.h etc in multiple locations
  * [ ] I have added reasoning and documentation for the change below, including any change to simulation results
  * [ ] **Unit test:** every new or changed `common/lib/share`, `mccode/nlib/share`, `mccode/xlib/share`, `mcstas-comps/share` or `mcxtrace-comps/share` library and runtime file (`.c`, `.h`, `.h.in`) has a `Test_lib_<name>` instrument in `examples/libtest/` (McStas and/or McXtrace), with a `%Test:` line where the result can be checked. If it cannot be standalone, say why in the free-form text (e.g. needs a component or external package)
* ### My PR is meant to fix a specific, existing issue
  * [ ] I have indicated the issue number here:
  * [ ] I have added documentation for the fix and possible side effects
* ### My contribution contains something else
  * [ ] Explanation is added in free form text above or below the checklist

--------------
_Tip for reviewers: Visit `https://blueblazin.github.io/blockviz/#github=[URL_of_this_PR]` for a visual look at code changes_
