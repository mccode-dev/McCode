[&larr; back to overview](README.md)

# mcedit-web / mxedit-web

Edits an instrument file in the web browser:

```
mcedit-web [--nobrowse] INSTRUMENT.instr
mcedit-web [--nobrowse] https://.../INSTRUMENT.instr
```

| Option | Description |
|---|---|
| `instr` | instrument file to edit, started from a template when missing or empty, or an `http(s)://` address to start from |
| `--nobrowse` | do not open a browser, only print the address |

From an address, the instrument is read once and nothing is written until **Save**, which asks for a file and goes on with that one. Components from the instrument's remote folder are not fetched; those in the current folder are listed as `local`.

The editor is served on `127.0.0.1` until Ctrl+C. It needs no extra Python packages.

## The page

- **Top left:** the McStas / McXtrace logo, and **Documentation**, which opens the overview by `mcdoc` / `mxdoc` in a new browser tab, as in mcgui.
- **Run…** opens a dialogue with the instrument parameters, their defaults shown in grey, and the settings for `mcrun` / `mxrun`: ncount, MPI, seed, scan points, output folder, format, gravitation (McStas), OpenACC, forced compilation, and a field for any other option. For a scan, give the parameter as `min,max` and the number of scan points.
  - The dialogue shows the command and its output. **Stop** ends the run; closing the dialogue does not.
  - After a run, **Plot** opens the monitors with `mcplot-html`, and **3D display** the instrument with rays and the monitors of the run, with `mcdisplay-webgl-classic` (not for a scan). Both are greyed out until there is a run.
  - Results go to a new folder next to the instrument. Unsaved edits are saved first, after asking.
- **jupyter** opens the saved instrument as a McStasScript notebook in jupyter lab, as mcgui does: `mcstas-jupylab` / `mcxtrace-jupylab` (on Windows `mcstas-labenv.bat` / `mcxtrace-labenv.bat`, in a console window of its own) writes `<instrument>_generated.ipynb` next to it, and jupyter lab opens it in the browser. Unsaved edits are saved first, after asking. Jupyter lab keeps running after the editor stops: close it with File › Shut Down.
- **Views**, in a new browser tab:
  - **Diagram:** the components with their `AT` (blue) and `ROTATED` (red) references and groups. Drawn by McStasScript from the code as it is, unsaved edits included, without compiling. When McStasScript is missing or too old, the tab says how to install or update it with conda or pip; the rest of the editor does not need it.
  - **mcdisplay-webgl-classic** / **mxdisplay-webgl-classic** compiles the instrument and shows it in 3D with rays, for the default parameters (`-y`). Unsaved edits are saved first, after asking.
- **File name:** hover for the whole path or address, click to copy it.
- **Open…** starts another editor, in its own browser tab, for an instrument you choose. A name that does not exist starts from the template. Ctrl+C in the terminal ends them all.
- **Left:** the components of `TRACE` as blocks, in instrument order. Click to select, which also marks the component in the code; drag to reorder; ✕ removes, after asking and naming the components that refer to it.
- **+ add component** searches the library: the letters need only come in order, so `psdmon` finds `PSD_monitor` (↑ ↓ to choose, Enter to add at the end). Empty, it lists all components by category, first `local` for those in the instrument's folder.
- Drag the bars between the panes to resize them.
- **Top right:** the instrument code, with syntax highlighting and, as in mcgui, lists at the caret (↑ ↓ to choose, Enter or Tab to insert, Esc to close):
  - keywords and components, while typing a word;
  - the component's parameters, with defaults, after `(` or `,` in `= Type(`, leaving out those already given;
  - the earlier components, `PREVIOUS` and `ABSOLUTE`, after `RELATIVE`.

  The bracket at the caret is shown with its partner, or red when it has none. No lists in comments, strings or `%{ %}` code.
- **Bottom right:** the selected component: name, `SPLIT`, `WHEN`, `AT`, `ROTATED`, `GROUP`, the C code of `EXTEND` (written as an `EXTEND %{ %}` block, removed when emptied) and its parameters, with defaults and docs. Required parameters are marked `*`. The code follows as you type; a value left with an open bracket or quote is not written.
- Light or dark colours follow the setting of the OS or browser. The diagram stays light.
- **Save** (Ctrl+S) writes the instrument file. **Save as…** asks for a file and goes on editing that one. **Export McStasScript…** asks where to write the McStasScript `.py`, made by `mcstas-pygen` / `mcxtrace-pygen`. A file that exists is only replaced after asking.

The code is the only state: an edit in one pane shows in the others. Blocks and fields rewrite only the part of the code they show, so everything else stays as written. Instrument parameters, `DECLARE`, `INITIALIZE`, `EXTEND`, `JUMP` and the other sections are edited in the code.

- `SPLIT` shows as `×n` on the block (`×10` for a plain `SPLIT`, its default) and a line along the blocks it repeats.
- `WHEN` shows as `?` on a dashed block, with the condition on hover.
- `GROUP` members are indented under the group name, which is shown red when they are not consecutive. A block dragged into a group joins it, one dragged out leaves it.

## Limitations

- Reordering sets one empty line between components. A comment between two components moves with the one above it.
- A new component gets `AT (0, 0, 0) RELATIVE PREVIOUS` and no parameters, also no required ones.
- References are not updated: renaming, moving or removing a component can break `RELATIVE`, `COPY` or `JUMP` to it.

---
[&larr; back to overview](README.md)
