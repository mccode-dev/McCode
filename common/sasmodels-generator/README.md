# Description

The `sasmodels2mccode.py` script, shared by McStas and McXtrace, contains
three main methods that create:

- c files from the `models` folder.
- component files from the generated c files.
- test folders from the generated component files.

The `kernel_header.c` file is needed as a prefix for all .c files, and
all folders in this directory should keep their names.

For the moment, 93 components are created from 72 SAS models, 21 of
which also have an anisotropic (`_aniso`) description.

# Run 
In a McStas or McXtrace environment, from any working folder, run

`python <path-to>/sasmodels2mccode.py mcstas` or
`python <path-to>/sasmodels2mccode.py mcxtrace`

It creates a `generated_<flavour>_models` folder in the working folder, in which all
c files will be stored. An `indiv_comps` folder with all the individual 
model components and a test folder with one test per model will also be created.
The C code of the components is formatted with `devel/bin/mccode-clangformat`,
which needs `clang-format`.

The generated components are then copied to `<flavour>-comps/sasmodels`,
where they replace the checked-in ones. `SasView_rectangular_prism` there
is maintained by hand: the sasmodels `rectangular_prism` kernel no longer
has a 1D `Iq`, so only the `_aniso` component is generated.

## TODO
The vector-input models `onion`, `core_multi_shell` and `rpa` are created
with `vector` parameters and compile, but their results have not been
validated against SasView. Vector parameters have no polydispersity.
`spherical_sld` is not created, as no kernel function is detected for it.
