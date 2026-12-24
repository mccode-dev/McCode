#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
Draws an instrument with McStasScript, without compiling it:

  sketch.py diagram|3d INSTRUMENT.py OUT [instrument.json]

INSTRUMENT.py is the McStasScript version written by mcstas-pygen /
mcxtrace-pygen. "diagram" writes the connection diagram as SVG, "3d" the
geometry as a standalone HTML page: from the instrument.json of
mcdisplay-webgl when given, else guessed from the component parameters.
McStasScript and, for 3d, pythreejs are optional: a missing one is
reported with how to install it.
'''
import importlib.util
import json
import sys
from pathlib import Path


def scene(widget):
    # the three.js view: the notebook controls around it need a live Python kernel
    import pythreejs
    if isinstance(widget, pythreejs.Renderer):
        return widget
    for child in getattr(widget, 'children', ()):
        found = scene(child)
        if found:
            return found


def main(kind, py, out, geometry=None):
    try:
        spec = importlib.util.spec_from_file_location('instrument', py)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)  # imports mcstasscript
        instr = module.make()
        if kind == 'diagram':
            import matplotlib.pyplot as plt
            instr.show_diagram()
            plt.savefig(out, bbox_inches='tight')
        else:
            import pythreejs  # noqa: F401, checked here for a clear message
            from ipywidgets.embed import embed_minimal_html
            from mcstasscript.geometry_viewer.api import view_with_guess, view_with_json
            size = {'backend': 'pythreejs', 'verbose': False, 'width': 1200, 'height': 750}
            if geometry:
                with open(geometry, encoding='utf-8') as f:
                    widget = view_with_json(instr, json.load(f), **size)
            else:  # not show_instrument(guess=True): that falls back to mcdisplay, which compiles
                widget = view_with_guess(instr, **size)
            embed_minimal_html(out, views=[scene(widget)], title=Path(py).stem + ' - 3D')
    except ModuleNotFoundError as e:
        name = (e.name or 'mcstasscript').split('.')[0]
        print(f'{name} is needed for this view. Install it with\n\n'
              f'  conda install -c conda-forge {name}\n\nor\n\n  pip install {name}', file=sys.stderr)
        sys.exit(-1)
    except Exception as e:
        print(f'McStasScript could not draw the instrument:\n\n{type(e).__name__}: {e}', file=sys.stderr)
        sys.exit(-1)


if __name__ == '__main__':
    main(*sys.argv[1:5])
