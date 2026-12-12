#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
mcedit-web / mxedit-web: web-based instrument editor, served on 127.0.0.1.
'''
import argparse
import json
import subprocess
import sys
import tempfile
import webbrowser
from pathlib import Path
from urllib.parse import urlparse, parse_qs
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

sys.path.append(str(Path(__file__).resolve().parent.parent))
from mccodelib import mccode_config
from mccodelib.utils import ComponentParser, get_instr_comp_files, get_comp_category, MCCODE_KEYWORDS


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('instr', help='instrument file to edit, started from a template when missing or empty')
    ap.add_argument('--nobrowse', action='store_true', help='do not open a browser')
    args = ap.parse_args()

    mccode_config.load_config("user")
    mccode_config.check_env_vars()
    flavour = mccode_config.configuration['MCCODE']
    libdir = mccode_config.configuration['MCCODE_LIB_DIR']

    instr = Path(args.instr).resolve()
    template = Path(libdir, 'examples', 'Templates', 'template_simple', 'template_simple.instr')

    # library comps by category, overridden by comps next to the instrument
    comps, category = {}, {}
    examples = Path(libdir, 'examples')
    for f in get_instr_comp_files(libdir)[1]:
        if examples not in Path(f).parents:  # not on the code generator's search path
            comps[Path(f).stem], category[Path(f).stem] = f, get_comp_category(f)
    for f in get_instr_comp_files(str(instr.parent), recursive=False)[1]:
        comps[Path(f).stem], category[Path(f).stem] = f, 'local'

    def read_instr():
        text = instr.read_text(encoding='utf-8') if instr.exists() else ''
        return text if text.strip() else template.read_text(encoding='utf-8')

    def comp_info(name):
        p = ComponentParser(comps[name])
        p.parse()
        return {'name': name, 'file': comps[name], 'info': p.info, 'description': p.description,
                'pars': [{'name': q.par_name, 'default': q.default_value, 'doc': q.doc_and_unit} for q in p.pars]}

    def export_py(text):
        # the code generator writes the McStasScript version: <flavour>-pygen
        with tempfile.TemporaryDirectory() as d:
            src, out = Path(d, instr.name), Path(d, instr.stem + '.py')
            src.write_text(text, encoding='utf-8')
            # run from the instrument folder, so its local comps are found (pygen rejects -I)
            r = subprocess.run([flavour + '-pygen', '-o', str(out), str(src)],
                               cwd=instr.parent, capture_output=True, text=True)
            if r.returncode != 0:
                raise RuntimeError((r.stderr or r.stdout).strip()[-2000:])
            return out.read_text(encoding='utf-8')

    class Handler(SimpleHTTPRequestHandler):
        def __init__(self, *a, **kw):
            super().__init__(*a, directory=str(Path(__file__).resolve().parent), **kw)

        def log_message(self, fmt, *a):
            pass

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
                    self.reply({'flavour': flavour, 'file': str(instr), 'text': read_instr(),
                                'keywords': MCCODE_KEYWORDS,
                                'comps': dict(sorted(category.items()))})
                elif url.path == '/api/comp':
                    self.reply(comp_info(parse_qs(url.query)['name'][0]))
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
                if self.path == '/api/save':
                    instr.write_text(text, encoding='utf-8')
                    self.reply({'saved': str(instr)})
                elif self.path == '/api/export':
                    self.reply(export_py(text), ctype='text/x-python')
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
