[&larr; back to overview](README.md)

# mcgui / mxgui

A graphical front-end (editor, compile/run, visualize).

| `mcgui` / `mxgui` | |
|---|---|
| `INSTR` | *(optional)* name of an instrument file to open on startup |
| `--palette=dark\|light` | override the system palette, e.g. on desktops whose theme Qt cannot pick up |

The instrument editor completes keywords and component names. After `(` or
`,` of a component instance it lists the component's parameters, and after
`RELATIVE` the earlier instances, `PREVIOUS` and `ABSOLUTE`.

## Component panels

Two panels next to the code, as in [mcedit-web](mcedit-web.md). **View > Components** switches them off and on.

- **Components:** the components of `TRACE`, in instrument order. Click to select, drag to reorder, Delete or right-click to remove. `×n` is `SPLIT`, `?` is `WHEN`; `GROUP` members are indented, red when they are not consecutive.
- **+ add component:** type a part of the name, choose, and press Enter to add it at the end.
- **Component:** the fields of the selected component. The code follows as you type; a value that would break the code is marked red and not written. Required parameters are marked `*`.

Edits rewrite only the text they show, and can be undone in the code editor. The [limitations of mcedit-web](mcedit-web.md#limitations) also apply.

The panels need mcedit-web and Qt's QtQml. Without them the menu item is greyed out.

---
[&larr; back to overview](README.md)
