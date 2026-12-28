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

From an address, the instrument is read once and nothing is written on disk: the **Save** button becomes **Export .instr** and downloads the file in the browser. Components from the instrument's remote folder are not fetched; those in the current folder are listed as `local`.

The editor is served on `127.0.0.1` until Ctrl+C. It needs no extra Python packages.

## The page

- **Top left:** the McStas / McXtrace logo, and **mcdoc** / **mxdoc**, which opens the documentation overview in a new browser tab, as in mcgui.
- **Diagram**, **3D sketch** and **3D view** are drawn by McStasScript, in a new browser tab:
  - **Diagram:** the components with their `AT` (blue) and `ROTATED` (red) references and groups. Drawn from the code as it is, unsaved edits included, without compiling.
  - **3D sketch** (experimental): the geometry McStasScript guesses from the component parameters of the code as it is, unsaved edits included, without compiling. A note says that not all components may render. Needs `pythreejs` and internet access, for its JavaScript.
  - **3D view:** the geometry of the saved instrument, as `mcdisplay-webgl` writes it, to turn and zoom with the mouse. When the instrument does not compile, it falls back to the sketch, and the page says why. Same needs as the 3D sketch.

  When a package is missing, the tab says how to install it with conda or pip. Neither is needed for the rest of the editor.
- **mcrun + mcdisplay** / **mxrun + mxdisplay** runs `mcrun --mpi=auto -y -n NCOUNT --autodisplayer=mcdisplay-webgl-classic` with the default parameters and the **ncount** next to it, in the instrument's folder. The results go to a new dataset folder there, and the 3D view of up to 1000 rays and the monitors opens in a new browser tab. Unsaved edits are saved first, after asking. An instrument from an address runs in a temporary folder.
- **jupyter** opens the saved instrument as a McStasScript notebook in jupyter lab, as mcgui does: `mcstas-jupylab` / `mcxtrace-jupylab` (on Windows `mcstas-labenv.bat` / `mcxtrace-labenv.bat`, in a console window of its own) writes `<instrument>_generated.ipynb` next to it, and jupyter lab opens it in the browser. Unsaved edits are saved first, after asking. Jupyter lab keeps running after the editor stops: close it with File › Shut Down.
- **Left:** the components of `TRACE` as blocks, in instrument order. Click to select, drag to reorder. The menu at the end adds a component, grouped by library category, with `local` for those in the instrument's folder.
- **Top right:** the instrument code, with syntax highlighting and, as in mcgui, lists at the caret (↑ ↓ to choose, Enter or Tab to insert, Esc to close):
  - keywords and components, while typing a word;
  - the component's parameters, with defaults, after `(` or `,` in `= Type(`, leaving out those already given;
  - the earlier components, `PREVIOUS` and `ABSOLUTE`, after `RELATIVE`.

  The bracket at the caret is shown with its partner, or red when it has none. No lists in comments, strings or `%{ %}` code.
- **2D** (experimental) shows a top view in place of the code, z along the beam and x up, as mcdisplay draws the saved instrument; **Code** goes back. Save redraws it.
  - Click selects a component, as in the list.
  - Dragging the selected component moves it in the view, along the x and z axes of the component it is placed relative to. Only the parts of its `AT` that are plain numbers change.
  - Ctrl-drag or Alt-drag turns it about the vertical y axis: the y angle of `ROTATED` changes, or a `ROTATED (0, angle, 0)` is added.
  - Right-click adds a component at that point of the beam, `RELATIVE` to the component before it. A following component placed `RELATIVE PREVIOUS` is given that name instead, so it stays where it is.
  - Wheel zooms, dragging the background pans, double-click fits.
  - Components that are new since the last save, or all of them when the instrument does not compile, are dashed boxes placed from numeric `AT` values; the view says why.
- **Bottom right:** the selected component: name, `SPLIT`, `WHEN`, `AT`, `ROTATED`, `GROUP`, the C code of `EXTEND` (written as an `EXTEND %{ %}` block, removed when emptied) and its parameters, with defaults and docs. Required parameters are marked `*`.
- Light or dark colours follow the setting of the OS or browser. The Diagram and 3D pages stay light.
- **Save** (Ctrl+S) writes the instrument file, or downloads it when started from an address. **Export McStasScript** downloads the McStasScript `.py`, written by `mcstas-pygen` / `mcxtrace-pygen`.

The code is the only state: an edit in one pane shows in the others. Blocks and fields rewrite only the part of the code they show, so everything else stays as written. Instrument parameters, `DECLARE`, `INITIALIZE`, `EXTEND`, `JUMP` and the other sections are edited in the code.

- `SPLIT` shows as `×n` on the block (`×10` for a plain `SPLIT`, its default) and a line along the blocks it repeats.
- `WHEN` shows as `?` on a dashed block, with the condition on hover.
- `GROUP` members are indented under the group name, which is shown red when they are not consecutive. A block dragged into a group joins it, one dragged out leaves it.

## Limitations

- Reordering sets one empty line between components. A comment between two components moves with the one above it.
- A new component gets `AT (0, 0, 0) RELATIVE PREVIOUS` and no parameters, also no required ones.
- The guessed 3D geometry fails when `AT` or `ROTATED` use a variable set in `INITIALIZE`, and leaves out components whose shape it can not guess.
- The 2D view ignores `ROTATED` for components that are not compiled yet, does not draw polygons and polyhedra, and does not move or turn the components placed relative to a dragged one until the next save.
- References are not updated: renaming or moving a component can break `RELATIVE`, `COPY` or `JUMP` to it.

---
[&larr; back to overview](README.md)
