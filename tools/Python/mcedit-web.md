[&larr; back to overview](README.md)

# mcedit-web / mxedit-web

Edits an instrument file in the web browser:

```
mcedit-web [--nobrowse] INSTRUMENT.instr
```

| Option | Description |
|---|---|
| `instr` | instrument file to edit, started from a template when missing or empty |
| `--nobrowse` | do not open a browser, only print the address |

The editor is served on `127.0.0.1` until Ctrl+C. It needs no extra Python packages.

## The page

- **Left:** the components of `TRACE` as blocks, in instrument order. Click to select, drag to reorder. The menu at the end adds a component, grouped by library category, with `local` for those in the instrument's folder.
- **Top right:** the instrument code, with syntax highlighting.
- **Bottom right:** the selected component: name, `SPLIT`, `WHEN`, `AT`, `ROTATED`, `GROUP` and its parameters, with defaults and docs. Required parameters are marked `*`.
- **Save** (Ctrl+S) writes the instrument file. **Export McStasScript** downloads the McStasScript `.py`, written by `mcstas-pygen` / `mcxtrace-pygen`.

The code is the only state: an edit in one pane shows in the others. Blocks and fields rewrite only the part of the code they show, so everything else stays as written. Instrument parameters, `DECLARE`, `INITIALIZE`, `EXTEND`, `JUMP` and the other sections are edited in the code.

- `SPLIT` shows as `×n` on the block and a line along the blocks it repeats.
- `WHEN` shows as `?` on a dashed block, with the condition on hover.
- `GROUP` members are indented under the group name, which is shown red when they are not consecutive. A block dragged into a group joins it, one dragged out leaves it.

## Limitations

- Reordering sets one empty line between components. A comment between two components moves with the one above it.
- A new component gets `AT (0, 0, 0) RELATIVE PREVIOUS` and no parameters, also no required ones.
- References are not updated: renaming or moving a component can break `RELATIVE`, `COPY` or `JUMP` to it.

---
[&larr; back to overview](README.md)
