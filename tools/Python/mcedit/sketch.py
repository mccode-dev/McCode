#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
Draws the connection diagram of an instrument with McStasScript, as SVG:

  sketch.py INSTRUMENT.py OUT.svg

INSTRUMENT.py is the McStasScript version written by mcstas-pygen /
mcxtrace-pygen. McStasScript is optional: when missing, it is reported
with how to install it.
'''
import importlib.util
import sys


def main(py, out):
    try:
        spec = importlib.util.spec_from_file_location('instrument', py)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)  # imports mcstasscript
        instr = module.make()
        import matplotlib.pyplot as plt
        instr.show_diagram()
        plt.savefig(out, bbox_inches='tight')
    except ModuleNotFoundError as e:
        name = (e.name or 'mcstasscript').split('.')[0]
        print(f'{name} is needed for this view. Install it with\n\n'
              f'  conda install -c conda-forge {name}\n\nor\n\n  pip install {name}', file=sys.stderr)
        sys.exit(-1)
    except Exception as e:
        print(f'McStasScript could not draw the instrument:\n\n{type(e).__name__}: {e}', file=sys.stderr)
        if isinstance(e, (AttributeError, ImportError, TypeError)):  # typical of an old one
            from importlib.metadata import version
            print(f'\nMcStasScript {version("mcstasscript")} may be too old for this. Update it with\n\n'
                  '  conda update -c conda-forge mcstasscript\n\nor\n\n  pip install --upgrade mcstasscript', file=sys.stderr)
        sys.exit(-1)


if __name__ == '__main__':
    main(*sys.argv[1:3])
