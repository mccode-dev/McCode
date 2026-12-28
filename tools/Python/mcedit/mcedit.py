#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
mcedit-web / mxedit-web: web-based instrument editor, served on 127.0.0.1.
'''
import argparse
import html
import json
import os
import subprocess
import sys
import tempfile
import webbrowser
from pathlib import Path
from urllib.parse import urlparse, parse_qs
from urllib.request import urlopen
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

sys.path.append(str(Path(__file__).resolve().parent.parent))
from mccodelib import mccode_config
from mccodelib.utils import ComponentParser, get_instr_comp_files, get_comp_category, MCCODE_KEYWORDS


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('instr', help='instrument file to edit, started from a template when missing or empty, '
                    'or an http(s):// address to start from, where Save downloads the file in the browser')
    ap.add_argument('--nobrowse', action='store_true', help='do not open a browser')
    args = ap.parse_args()

    mccode_config.load_config("user")
    mccode_config.check_env_vars()
    flavour = mccode_config.configuration['MCCODE']
    libdir = mccode_config.configuration['MCCODE_LIB_DIR']

    instr = Path(args.instr).resolve()
    start = Path(libdir, 'examples', 'Templates', 'template_simple', 'template_simple.instr').read_text(encoding='utf-8')
    url = urlparse(args.instr)
    remote = url.scheme in ('http', 'https')
    if remote:
        # start from the remote text; nothing is written here, Save downloads in the browser
        name = Path(url.path).name
        if not name:
            print(f'ERROR: {args.instr} names no file', file=sys.stderr)
            sys.exit(-1)
        instr = Path(name).resolve()  # for its name; the current folder gives local comps and runs pygen
        try:
            with urlopen(args.instr, timeout=30) as r:
                start = r.read().decode('utf-8')
        except Exception as e:
            print(f'ERROR: could not read {args.instr}: {e}', file=sys.stderr)
            sys.exit(-1)

    # library comps by category, overridden by comps next to the instrument
    comps, category = {}, {}
    examples = Path(libdir, 'examples')
    for f in get_instr_comp_files(libdir)[1]:
        if examples not in Path(f).parents:  # not on the code generator's search path
            comps[Path(f).stem], category[Path(f).stem] = f, get_comp_category(f)
    for f in get_instr_comp_files(str(instr.parent), recursive=False)[1]:
        comps[Path(f).stem], category[Path(f).stem] = f, 'local'

    def read_instr():
        if remote:
            return start
        text = instr.read_text(encoding='utf-8') if instr.exists() else ''
        return text if text.strip() else start

    def comp_info(name):
        p = ComponentParser(comps[name])
        p.parse()
        return {'name': name, 'file': comps[name], 'info': p.info, 'description': p.description,
                'pars': [{'name': q.par_name, 'default': q.default_value, 'doc': q.doc_and_unit} for q in p.pars]}

    def pygen(text, d):
        # the code generator writes the McStasScript version of text into folder d: <flavour>-pygen
        src, out = Path(d, instr.name), Path(d, instr.stem + '.py')
        src.write_text(text, encoding='utf-8')
        # run from the instrument folder, so its local comps are found (pygen rejects -I)
        r = subprocess.run([flavour + '-pygen', '-o', str(out), str(src)],
                           cwd=instr.parent, capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError((r.stderr or r.stdout).strip()[-2000:])
        return out

    def export_py(text):
        with tempfile.TemporaryDirectory() as d:
            return pygen(text, d).read_text(encoding='utf-8')

    here = Path(__file__).resolve().parent
    latest = [None]  # editor text as last sent by the page, drawn by the sketch views

    def display_file(text, d=None):
        # the file mcdisplay compiles: the saved one, in its folder with its comps and data files;
        # from an address, the text in folder d, or in a new one that is kept
        if not remote:
            return instr
        f = Path(d or tempfile.mkdtemp(prefix='mcedit-'), instr.name)
        f.write_text(text, encoding='utf-8')
        return f

    def run(tool, f, opts):
        # tool on instrument file f, in its folder as mcgui does
        r = subprocess.run(f'{tool} "{f.name}" {opts}', shell=True, cwd=f.parent, capture_output=True, text=True)
        if r.returncode != 0:
            # the tool reports on stdout; stderr ends with the exception
            raise RuntimeError(f'{tool} failed:\n' + r.stdout.strip()[-1500:] + '\n'
                               + (r.stderr.strip().splitlines() or [''])[-1])

    def mcdisplay(kind, f, *opts):
        # as mcgui: compile and trace 100 rays with the default parameters
        run(mccode_config.get_mccode_prefix() + 'display-' + kind, f, '-n100 -y ' + ' '.join(opts))

    def sketch(kind):
        text, note, args = latest[0] or read_instr(), '', []
        with tempfile.TemporaryDirectory() as d:
            if kind == '3d':  # the geometry mcdisplay writes, else McStasScript's guess
                try:
                    mcdisplay('webgl', display_file(text, d), '--nobrowse', f'-d "{Path(d, "view")}"')
                    args = [str(Path(d, 'view', 'instrument.json'))]
                    if not remote and text != read_instr():  # McStasScript matches the geometry by component name
                        text, note = read_instr(), 'The saved file, as compiled by mcdisplay: unsaved edits are not shown.'
                except Exception as e:
                    note = f'Geometry guessed by McStasScript from the parameters, as mcdisplay failed:\n{e}'
            elif kind == 'guess':
                note = 'Sketch: geometry guessed by McStasScript from the component parameters, without compiling.'
            # McStasScript draws in a subprocess: no plot state here, and a failure can not stop the editor
            out = Path(d, 'sketch.svg' if kind == 'diagram' else 'sketch.html')
            r = subprocess.run([sys.executable, str(here / 'sketch.py'), 'diagram' if kind == 'diagram' else '3d',
                                str(pygen(text, d)), str(out), *args],
                               cwd=instr.parent, capture_output=True, text=True, timeout=300,
                               env={**os.environ, 'MPLBACKEND': 'Agg'})
            if r.returncode != 0:
                raise RuntimeError((note + '\n\n' if note else '') + (r.stderr or r.stdout).strip()[-2000:])
            page = out.read_text(encoding='utf-8')
            if kind != 'diagram':
                page = page.replace('</head>', '<style>canvas { border: 1px solid #888; }</style></head>', 1)
                if not args:  # a guess, which can be incomplete
                    note += '\nNot all components may render.'
            return page.replace('<body>', f'<body><pre style="white-space: pre-wrap">{html.escape(note)}</pre>', 1) if note else page

    # flavour logo: installed as logo.png, in a source tree linked to mcgui's
    logo = here / 'logo.png'
    if not logo.exists():
        logo = here / f'{flavour}-py.png'

    class Handler(SimpleHTTPRequestHandler):
        def __init__(self, *a, **kw):
            super().__init__(*a, directory=str(Path(__file__).resolve().parent), **kw)

        def log_message(self, fmt, *a):
            pass

        def translate_path(self, path):
            return str(logo) if urlparse(path).path == '/logo.png' else super().translate_path(path)

        def reply(self, body, ctype='application/json', code=200):
            data = (json.dumps(body) if ctype == 'application/json' else body).encode('utf-8')
            self.send_response(code)
            self.send_header('Content-Type', ctype + '; charset=utf-8')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            url = urlparse(self.path)
            try:
                if url.path == '/api/init':
                    self.reply({'flavour': flavour, 'file': args.instr if remote else str(instr), 'name': instr.name, 'remote': remote, 'text': read_instr(),
                                'keywords': MCCODE_KEYWORDS,
                                'comps': dict(sorted(category.items()))})
                elif url.path == '/api/comp':
                    self.reply(comp_info(parse_qs(url.query)['name'][0]))
                elif url.path == '/api/geometry':  # for the 2D view: what mcdisplay draws, without the rays
                    with tempfile.TemporaryDirectory() as d:
                        mcdisplay('webgl', display_file(latest[0] or read_instr(), d), '--nobrowse', f'-d "{Path(d, "view")}"')
                        geometry = json.loads(Path(d, 'view', 'instrument.json').read_text(encoding='utf-8'))
                    geometry.pop('rays', None)
                    self.reply(geometry)
                elif url.path in ('/sketch/diagram', '/sketch/3d', '/sketch/guess'):  # guess: 3D without compiling
                    kind = url.path.split('/')[-1]
                    try:
                        self.reply(sketch(kind), ctype='image/svg+xml' if kind == 'diagram' else 'text/html')
                    except Exception as e:
                        self.reply(f'<!DOCTYPE html><meta name="color-scheme" content="light dark"><title>{html.escape(instr.name)} - {kind}</title><h3>No {kind} for {html.escape(instr.name)}</h3>'
                                   f'<pre style="white-space: pre-wrap">{html.escape(str(e))}</pre>'
                                   + ('<p>The <a href="diagram">diagram</a> needs no geometry.</p>' if kind != 'diagram' else ''),
                                   ctype='text/html', code=500)
                else:
                    super().do_GET()
            except Exception as e:
                self.reply({'error': str(e)}, code=500)

        def do_POST(self):
            # custom header forces a CORS preflight, which is never granted: blocks posts from other sites
            if self.headers.get('X-McEdit') != '1':
                return self.reply({'error': 'forbidden'}, code=403)
            text = self.rfile.read(int(self.headers['Content-Length'])).decode('utf-8')
            try:
                if self.path == '/api/save' and not remote:
                    instr.write_text(text, encoding='utf-8')
                    self.reply({'saved': str(instr)})
                elif self.path == '/api/text':
                    latest[0] = text
                    self.reply({})
                elif self.path == '/api/export':
                    self.reply(export_py(text), ctype='text/x-python')
                elif urlparse(self.path).path == '/api/mcrun':
                    # the page saved it first; from an address, kept: the browser reads the view from there
                    try:
                        n = float(parse_qs(urlparse(self.path).query)['n'][0])
                    except (KeyError, ValueError):
                        n = 0
                    if not n >= 1:  # also false for nan
                        raise ValueError('ncount must be a number, at least 1')
                    p = mccode_config.get_mccode_prefix()
                    run(p + 'run', display_file(text), f'--mpi=auto -y -n {n!r} --autodisplayer={p}display-webgl-classic')
                    self.reply({'started': p + 'run'})
                elif self.path == '/api/jupylab':
                    # as mcgui: McStasScript notebook of the saved file, opened by jupyter lab in the browser
                    # on Windows the same is mcstas-labenv.bat, in its own console as jupyter runs on
                    f = display_file(text)
                    tool = (f"start {mccode_config.configuration['MCCODE']}-labenv.bat" if sys.platform == 'win32'
                            else mccode_config.configuration['JUPYLAB'])
                    subprocess.Popen(f'{tool} "{f.name}"', shell=True, cwd=f.parent, stdin=subprocess.DEVNULL,
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    self.reply({'started': tool})
                elif self.path == '/api/mcdoc':
                    # as mcgui: mcdoc/mxdoc opens its overview with the configured browser
                    cmd = mccode_config.get_mccode_prefix() + 'doc'
                    subprocess.Popen(f'start {cmd}.bat' if sys.platform == 'win32' else cmd, shell=True,
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    self.reply({'started': cmd})
                else:
                    self.reply({'error': 'not found'}, code=404)
            except Exception as e:
                self.reply({'error': str(e)}, code=500)

    httpd = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    url = f'http://127.0.0.1:{httpd.server_address[1]}/'
    print(f'Editing {instr} at {url}\nPress Ctrl+C to exit')
    if not args.nobrowse:
        webbrowser.open(url)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
