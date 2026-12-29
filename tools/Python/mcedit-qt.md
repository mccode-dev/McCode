[&larr; back to overview](README.md)

# mcedit-qt / mxedit-qt

[mcedit-web](mcedit-web.md) as a Qt window:

```
mcedit-qt [--palette=dark|light] [INSTRUMENT.instr]
```

| Option | Description |
|---|---|
| `INSTRUMENT.instr` | existing instrument file to edit; without it, use **New…** or **Open…** |
| `--palette=dark\|light` | colours, default as the system |

It uses the code editor, run dialogue, log and configuration of [mcgui](mcgui.md), and needs the same Python packages plus Qt's QtQml.

## The window

- **Toolbar:** **Documentation**, **Run…** (**Halt** while running), **Plot**, **3D display**, **jupyter**, **Configuration…**, **New…**, **Open…**, **Save** and **Save As…**. The tools run the saved file, so unsaved edits are saved first, after asking.
- **Configuration…** is mcgui's dialogue for `mccode_config`. **Plot** and **3D display** use the `mcplot` and `mcdisplay` chosen there.
- **Components:** the components of `TRACE`, in instrument order. Click to select, drag to reorder, Delete or right-click to remove. `×n` is `SPLIT`, `?` is `WHEN`; `GROUP` members are indented, red when they are not consecutive.
- **+ add component:** type a part of the name, choose, and press Enter to add it at the end.
- **Component:** the fields of the selected component. The code follows as you type; a value that would break the code is marked red and not written. Required parameters are marked `*`.
- **Log:** output of the tools.

Edits rewrite only the text they show, and can be undone in the code editor.

## Not in this version

The diagram, export to McStasScript and opening from an `http(s)://` address: use mcedit-web. The limitations [listed there](mcedit-web.md#limitations) also apply.

---
[&larr; back to overview](README.md)
