'''
Self-check of the edits comppanels.py writes to the code. In a source tree, with an installed McStas:

  QT_QPA_PLATFORM=offscreen PYTHONPATH=<tools>/Python python test_comppanels.py
'''
from qtpy.QtWidgets import QApplication, QMessageBox
from viewclasses import ComponentParser, McCodeEditorWindow, Qsci, richDoc
from comppanels import CompPanels

SRC = '''/* Å 😀 */
DEFINE INSTRUMENT t(L=1)
TRACE
COMPONENT origin = Arm()
AT (0, 0, 0) RELATIVE ABSOLUTE
// about s
SPLIT 10 COMPONENT s = Slit(xwidth=0.01, // the "width"
  yheight=0.02 // last
) WHEN (L > 0) AT (0, 0, 1) RELATIVE origin
GROUP g
COMPONENT c = COPY(s)()
AT (0, 0, 1) RELATIVE s
GROUP g
FINALLY %{ %}
END
'''
app = QApplication([])
QMessageBox.question = lambda *a: QMessageBox.StandardButton.Yes
ew = McCodeEditorWindow()
ed = CompPanels(ew, ew.findChild(Qsci.QsciScintilla), {})


def start(row):
    ed.sci.setText(SRC)
    ed.refresh(row)


def check(row, key, value, old, new):
    ''' a field writes only its own clause '''
    start(row)
    w = ed.fields[key]
    w.setPlainText(value) if key == '@extend' else w.setText(value)
    assert ed.sci.text() == SRC.replace(old, new, 1), ed.sci.text()


assert SRC.encode() and [b['name'] for b in (start(0), ed.blocks)[1]] == ['origin', 's', 'c']
check(1, '@name', 's2', 'COMPONENT s =', 'COMPONENT s2 =')
check(1, '@split', '', 'SPLIT 10 ', '')
check(1, '@when', 'L > f(2)', 'L > 0', 'L > f(2)')
check(1, '@at', '0, 0, 2', '(0, 0, 1) RELATIVE origin', '(0, 0, 2) RELATIVE origin')
check(1, '@rot', '0, 9, 0', 'RELATIVE origin', 'RELATIVE origin\nROTATED (0, 9, 0) RELATIVE origin')
check(1, '@group', '', '\nGROUP g', '')
check(0, '@extend', 'x = "Å";', 'RELATIVE ABSOLUTE', 'RELATIVE ABSOLUTE\nEXTEND\n%{\nx = "Å";\n%}')
check(1, 'xwidth', '0.5', '0.01', '0.5')
check(1, 'yheight', '', ''', // the "width"\n  yheight=0.02''', '')
check(1, 'xwidth', '', 'xwidth=0.01, ', '')
for bad in ('f(1', '1)+(2', '"a', '1 // x', '1 /* x', '%{'):  # would change the code around them
    check(1, 'xwidth', bad, '', '')
check(1, '@name', 'a b', '', '')

old, SRC = SRC, SRC.replace('COPY(s)()', 'COPY(s)')
start(2)
ed.set_param(ed.blocks[2], 'xwidth', '1')
assert ed.sci.text() == SRC.replace('COPY(s)', 'COPY(s)(xwidth=1)')
SRC = old

ed.comps['Slit'] = object.__new__(ComponentParser)  # known, without a file: no parameters
start(0)
ed.comp = lambda n: None if n != 'Slit' else type('P', (), {'pars': [], 'info': '', 'description': ''})
ed.add('Slit')
assert 'GROUP g\n\nCOMPONENT slit = Slit()\nAT (0, 0, 0) RELATIVE PREVIOUS\nFINALLY' in ed.sci.text()

start(0)
ed.move_block(0, 2)  # into the group: joins it
assert [(b['name'], b['group'] and b['group']['name']) for b in ed.blocks] == [('s', 'g'), ('origin', 'g'), ('c', 'g')]
ed.sci.undo()
assert ed.sci.text() == SRC

start(1)
ed.remove()
assert [b['name'] for b in ed.blocks] == ['origin', 'c'] and '// about s\nCOMPONENT c' in ed.sci.text()
start(0)
ed.remove()
assert '/* Å 😀 */' in ed.sci.text() and 'TRACE\n// about s' in ed.sci.text()
assert richDoc('<b>x</b> <value a> & <li>y <a href="#l">z</a> <A HREF="https://a.b">w</A><script>') == \
    '<b>x</b> &lt;value a&gt; &amp; y z</a> <A HREF="https://a.b">w</A>&lt;script&gt;'
print('edits ok')
