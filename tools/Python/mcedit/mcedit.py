#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
mcedit-web / mxedit-web: web-based instrument editor, served on 127.0.0.1.
'''
import argparse
import html
import json
import os
import re
import shlex
import signal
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


def cmd_safe(*args):
    # .bat files run through cmd on Windows, which would act on these characters
    for a in args:
        if re.search(r'[&|<>^%\r\n]', str(a)):
            raise ValueError(f'On Windows, & | < > ^ % can not be used in: {a}')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('instr', help='instrument file to edit, started from a template when missing or empty, '
                    'or an http(s):// address to start from, where Save asks for a file')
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
        # start from the remote text; nothing is written before Save, which asks for a file
        name = Path(url.path).name
        if not name:
            print(f'ERROR: {args.instr} names no file', file=sys.stderr)
            sys.exit(-1)
        instr = Path(name).resolve()  # proposed by Save; the current folder gives local comps and runs pygen
        try:
            with urlopen(args.instr, timeout=30) as r:
                start = r.read().decode('utf-8')
        except Exception as e:
            print(f'ERROR: could not read {args.instr}: {e}', file=sys.stderr)
            sys.exit(-1)

    # library comps by category, overridden by comps next to the instrument
    comps, category = {}, {}

    def load_comps():
        comps.clear()
        category.clear()
        examples = Path(libdir, 'examples')
        for f in get_instr_comp_files(libdir)[1]:
            if examples not in Path(f).parents:  # not on the code generator's search path
                comps[Path(f).stem], category[Path(f).stem] = f, get_comp_category(f)
        for f in get_instr_comp_files(str(instr.parent), recursive=False)[1]:
            comps[Path(f).stem], category[Path(f).stem] = f, 'local'

    def saved_text():
        return instr.read_text(encoding='utf-8') if instr.exists() and not remote else None

    def read_instr():
        text = saved_text()
        return text if text and text.strip() else start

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
    latest = [None]  # editor text as last sent by the page, drawn by the diagram
    prefix = mccode_config.get_mccode_prefix()
    running = set()

    def run(*args):
        # a McCode tool in the instrument's folder, as mcgui does; returns what it printed
        win = sys.platform == 'win32'  # the tools are .bat files there, which need the shell
        if win:
            cmd_safe(*args)
        p = subprocess.Popen([str(a) for a in args], shell=win, cwd=instr.parent, stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace',
                             env={**os.environ, 'PYTHONUNBUFFERED': '1'}, start_new_session=not win)
        running.add(p)
        try:
            out = p.communicate()[0].strip()
        finally:
            running.discard(p)
        if p.returncode != 0:
            raise RuntimeError(f'{args[0]} failed:\n{out[-2000:]}')
        return out

    def stop(tool=None):
        # end the running tools, or only `tool`, with the programs they started
        for p in list(running):
            if tool in (None, p.args[0]):
                if sys.platform == 'win32':
                    subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
                else:
                    os.killpg(p.pid, signal.SIGTERM)

    def diagram():
        # McStasScript draws in a subprocess: no plot state here, and a failure can not stop the editor
        with tempfile.TemporaryDirectory() as d:
            out = Path(d, 'diagram.svg')
            r = subprocess.run([sys.executable, str(here / 'sketch.py'), str(pygen(latest[0] or read_instr(), d)), str(out)],
                               cwd=instr.parent, capture_output=True, text=True, timeout=300,
                               env={**os.environ, 'MPLBACKEND': 'Agg'})
            if r.returncode != 0:
                raise RuntimeError((r.stderr or r.stdout).strip()[-2000:])
            return out.read_text(encoding='utf-8')

    def full_path(name):
        return Path(instr.parent, Path(name).expanduser())  # as it is when absolute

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
                    load_comps()
                    self.reply({'flavour': flavour, 'file': str(instr), 'name': instr.name, 'remote': args.instr if remote else '',
                                'text': read_instr(), 'saved': saved_text(),
                                'keywords': MCCODE_KEYWORDS,
                                'comps': dict(sorted(category.items()))})
                elif url.path == '/api/comp':
                    self.reply(comp_info(parse_qs(url.query)['name'][0]))
                elif url.path == '/diagram':
                    try:
                        self.reply(diagram(), ctype='image/svg+xml')
                    except Exception as e:
                        self.reply(f'<!DOCTYPE html><meta name="color-scheme" content="light dark"><title>{html.escape(instr.name)} - diagram</title><h3>No diagram for {html.escape(instr.name)}</h3>'
                                   f'<pre style="white-space: pre-wrap">{html.escape(str(e))}</pre>', ctype='text/html', code=500)
                else:
                    super().do_GET()
            except Exception as e:
                self.reply({'error': str(e)}, code=500)

        def write(self, text, query, suffix):
            # to the file chosen in the page; replaces an existing one only when told to
            path = full_path(query['to'][0])
            if path.suffix != suffix:
                path = path.with_name(path.name + suffix)
            if path.exists() and 'replace' not in query:
                self.reply({'exists': str(path)}, code=409)
                return None
            path.write_text(text, encoding='utf-8')
            self.reply({'saved': str(path)})
            return path

        def do_POST(self):
            nonlocal instr, remote
            # custom header forces a CORS preflight, which is never granted: blocks posts from other sites;
            # the host name blocks a site whose own name is made to point at this address
            if self.headers.get('X-McEdit') != '1' or self.headers.get('Host', '').split(':')[0] not in ('127.0.0.1', 'localhost'):
                return self.reply({'error': 'forbidden'}, code=403)
            text = self.rfile.read(int(self.headers['Content-Length'])).decode('utf-8')
            url = urlparse(self.path)
            query = parse_qs(url.query)
            try:
                if url.path == '/api/save' and 'to' in query:  # Save as: goes on with the new file
                    path = self.write(text, query, '.instr')
                    if path:
                        instr, remote = path, False
                elif url.path == '/api/save' and not remote:
                    instr.write_text(text, encoding='utf-8')
                    self.reply({'saved': str(instr)})
                elif url.path == '/api/export':
                    self.write(export_py(text), query, '.py')
                elif url.path == '/api/open':  # an editor of its own, in a new browser tab
                    path = full_path(text)
                    if path.suffix != '.instr':
                        path = path.with_name(path.name + '.instr')
                    if not path.parent.is_dir():
                        raise FileNotFoundError(f'No such folder: {path.parent}')
                    subprocess.Popen([sys.executable, __file__, str(path)] + ['--nobrowse'] * args.nobrowse, stdin=subprocess.DEVNULL)
                    self.reply({'opened': str(path)})
                elif url.path == '/api/ls':  # the folder of a path being chosen
                    p = full_path(text)
                    d = (p if text.endswith(('/', os.sep)) else p.parent).resolve()
                    names = sorted((f for f in d.iterdir() if not f.name.startswith('.')), key=lambda f: f.name.lower())
                    self.reply({'dir': str(Path(d, 'x'))[:-1], 'dirs': [f.name for f in names if f.is_dir()],
                                'files': [f.name for f in names if f.suffix in ('.instr', '.py') and f.is_file()]})
                elif url.path == '/api/text':
                    latest[0] = text
                    self.reply({})
                elif url.path == '/api/mcrun':
                    self.reply({'out': run(prefix + 'run', instr.name, '-y', *json.loads(text))})
                elif url.path == '/api/stop':
                    stop(prefix + 'run')
                    self.reply({})
                elif url.path == '/api/plot':
                    run(prefix + 'plot-html', json.loads(text)['dir'])
                    self.reply({})
                elif url.path == '/api/display':  # with the folder of a run, the detectors show its data, as mcrun --autodisplay
                    q = json.loads(text)
                    run(prefix + 'display-webgl-classic', instr.name, '-y',
                        *(['--simdir', q['dir'], '-d', Path(q['dir'], 'mcdisplay')] if q['dir'] else []), *q['pars'])
                    self.reply({})
                elif url.path == '/api/jupylab':
                    # as mcgui: McStasScript notebook of the saved file, opened by jupyter lab in the browser
                    # on Windows the same is mcstas-labenv.bat, in its own console as jupyter runs on
                    win = sys.platform == 'win32'
                    if win:
                        cmd_safe(instr.name)
                        tool = f"start {mccode_config.configuration['MCCODE']}-labenv.bat"
                    else:
                        tool = mccode_config.configuration['JUPYLAB']
                    subprocess.Popen(f'{tool} "{instr.name}"' if win else [*shlex.split(tool), instr.name], shell=win,
                                     cwd=instr.parent, stdin=subprocess.DEVNULL,
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    self.reply({'started': tool})
                elif url.path == '/api/mcdoc':
                    # as mcgui: mcdoc/mxdoc opens its overview with the configured browser
                    cmd = prefix + 'doc'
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
        stop()


if __name__ == '__main__':
    main()
