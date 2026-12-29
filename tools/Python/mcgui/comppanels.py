'''
Component panels for mcgui's code editor: a list of the instrument's components, and the
fields of the selected one. As in mcedit-web, whose instrument scanner (app.js) is used,
the code is the only state: the panels rewrite only the text they show.
'''
import re
from pathlib import Path

from viewclasses import ComponentParser, richDoc, showCompDoc
from qtpy import QtCore, QtGui, QtWidgets
from qtpy.QtQml import QJSEngine
from qtpy.QtWidgets import QMessageBox
Qt = QtCore.Qt


class Scanner:
    ''' the pure functions of app.js, called as methods '''
    def __init__(self):
        self.engine = QJSEngine()
        self.engine.evaluate(r"String.prototype.trimEnd = function () { return this.replace(/\s+$/, ''); }")  # missing there
        # without the page part: QJSEngine has no async functions
        js = next(Path(__file__).resolve().parent.parent.glob('m[cx]edit*/app.js'), None)
        if not js:
            raise ImportError('mcedit-web is not installed')
        r = self.engine.evaluate(js.read_text(encoding='utf-8').split('// ---- page ----')[0])
        if r.isError():
            raise RuntimeError('app.js: ' + r.toString())

    def __getattr__(self, name):
        def call(*args):
            r = self.engine.evaluate(name).call([self.engine.toScriptValue(a) for a in args])
            if r.isError():
                raise RuntimeError(f'app.js, {name}: {r.toString()}')
            return r.toVariant()
        return call


class CompPanels(QtCore.QObject):
    ''' adds the panels to the editor window ew, with code editor sci; comps: {name: ComponentParser} '''
    def __init__(self, ew, sci, comps):
        super().__init__(ew)
        self.ew, self.sci, self.comps = ew, sci, comps
        self.js, self.blocks, self.fields = Scanner(), [], {}
        self.sci.markerDefine(self.sci.MarkerSymbol.Background, 0)
        tint, base = (ew.palette().color(r) for r in (QtGui.QPalette.ColorRole.Highlight, QtGui.QPalette.ColorRole.Base))
        self.sci.setMarkerBackgroundColor(QtGui.QColor(*((t + 4 * b) // 5 for t, b in zip(tint.getRgb()[:3], base.getRgb()))), 0)

        self.list = QtWidgets.QListWidget()
        self.list.setDragDropMode(self.list.DragDropMode.InternalMove)
        self.list.setStyleSheet('QListWidget::item { border: 1px solid palette(mid); border-radius: 4px; padding: 3px; margin: 2px; }'
                                'QListWidget::item:selected { background: palette(highlight); color: palette(highlighted-text); }')
        self.list.currentRowChanged.connect(self.show_block)
        self.list.itemClicked.connect(self.reveal)
        self.list.currentRowChanged.connect(lambda: self.list.hasFocus() and self.reveal())  # by keyboard
        # after the drop is done, as this fills the list anew
        self.list.model().rowsMoved.connect(lambda p, i, e, q, j: QtCore.QTimer.singleShot(0, lambda: self.move_block(i, j)))
        remove = QtGui.QAction('Remove', self.list, shortcutContext=Qt.ShortcutContext.WidgetShortcut, triggered=self.remove)
        remove.setShortcuts([QtGui.QKeySequence(k) for k in (Qt.Key.Key_Delete, Qt.Key.Key_Backspace)])  # a Mac has the latter
        self.list.addAction(remove)
        self.list.setContextMenuPolicy(Qt.ContextMenuPolicy.ActionsContextMenu)

        self.adder = QtWidgets.QLineEdit(placeholderText='+ add component')
        self.adder.setMinimumHeight(self.adder.fontMetrics().height() + 14)
        self.adder.returnPressed.connect(lambda: self.add(self.adder.text()))
        left = QtWidgets.QWidget()
        box = QtWidgets.QVBoxLayout(left)
        box.setContentsMargins(0, 0, 0, 0)
        box.addWidget(self.list)
        box.addWidget(self.adder)
        self.pane = QtWidgets.QScrollArea(widgetResizable=True)

        ew.setCorner(Qt.Corner.BottomLeftCorner, Qt.DockWidgetArea.LeftDockWidgetArea)
        self.docks = [self.dock('Components', left, Qt.DockWidgetArea.LeftDockWidgetArea),
                      self.dock('Component', self.pane, Qt.DockWidgetArea.BottomDockWidgetArea)]
        ew.resizeDocks(self.docks[1:], [ew.height() * 2 // 5], Qt.Orientation.Vertical)

        self.timer = QtCore.QTimer(self, singleShot=True, interval=250, timeout=self.refresh)
        self.on = False
        # sizes are not final before the pane is shown
        self.docks[1].visibilityChanged.connect(lambda on: on and QtCore.QTimer.singleShot(0, self.refresh))
        self.sci.textChanged.connect(lambda: self.on and self.timer.start())
        self.sci.cursorPositionChanged.connect(self.follow)

    def dock(self, title, widget, area):
        d = QtWidgets.QDockWidget(title, self.ew)
        d.setFeatures(d.DockWidgetFeature.DockWidgetMovable)
        d.setWidget(widget)
        self.ew.addDockWidget(area, d)
        return d

    def show(self, on):
        self.on = on
        for d in self.docks:
            d.setVisible(on)
        if on:
            self.load()
        else:
            self.timer.stop()
            self.sci.markerDeleteAll(0)

    def load(self):
        ''' another instrument in the editor '''
        if not self.on:
            return
        # mcgui works in the instrument's folder: its components come first
        names = sorted(p.stem for p in Path().glob('*.comp')) + sorted(self.comps, key=str.lower)
        self.adder.setCompleter(QtWidgets.QCompleter(list(dict.fromkeys(names)), self.adder, filterMode=Qt.MatchFlag.MatchContains,
                                                     caseSensitivity=Qt.CaseSensitivity.CaseInsensitive))
        self.refresh()

    def comp(self, name):
        ''' parsed component, or None '''
        local = Path(f'{name}.comp')
        p = ComponentParser(str(local)) if name and local.is_file() else self.comps.get(name)
        try:
            if p:
                p.parse()
            return p
        except Exception:  # shown without parameters
            return None

    # ---- text ----
    def scan(self):
        self.timer.stop()
        self.text = self.sci.text()
        # JavaScript counts UTF-16 units: one for each character makes its positions valid here
        self.src = re.sub('[^\0-\uffff]', '\ufffd', self.text)
        self.found = self.js.scan(self.src)
        self.blocks = self.found['blocks']

    def edit(self, s, e, new):
        ''' replace text[s:e], keeping undo '''
        a, b = (len(self.text[:i].encode()) for i in (int(s), int(e)))
        new = new.encode()
        self.sci.SendScintilla(self.sci.SCI_SETTARGETRANGE, a, b)
        self.sci.SendScintilla(self.sci.SCI_REPLACETARGET, len(new), new)
        self.scan()

    def set_clause(self, cl, at, sep, new):
        if cl:
            self.edit(cl['s'], cl['e'], cl['ws'] + new if new else '')
        elif new:
            self.edit(at, at, sep + new)

    def params(self, b):
        ''' (name, value start, value end) of each parameter given, comments not counted '''
        code, out = self.js.uncomment(self.src), []
        if b['bare']:
            return out
        for s, e in self.js.splitTop(self.js.mask(self.src), b['open'] + 1, b['close']):
            m = re.compile(r'\s*(\w+)\s*=\s*(.*?)\s*$', re.S).match(code[:int(e)], int(s))
            if m:
                out.append((m[1], *m.span(2)))
        return out

    # ---- views of the text ----
    def block(self):
        i = self.list.currentRow()
        return self.blocks[i] if 0 <= i < len(self.blocks) else None

    def lines(self, b):
        ''' first and last line of block b, without the comments after it '''
        if not b:
            return 0, -1
        end = len(self.js.uncomment(self.src)[:int(b['end'])].rstrip())
        return self.text.count('\n', 0, int(b['start'])), self.text.count('\n', 0, end)

    def reveal(self, *_):
        self.sci.setFirstVisibleLine(max(0, self.lines(self.block())[0] - 2))

    def refresh(self, row=None, pane=True):
        self.scan()
        row = self.list.currentRow() if row is None else row
        self.list.blockSignals(True)
        self.list.clear()
        group, seen, split = None, set(), False
        for b in self.blocks:
            g = b['group'] and b['group']['name']
            split = split or b['split'] is not None
            item = QtWidgets.QListWidgetItem(
                ('    ' if g else '') + b['name'] + (f"  ×{b['split'] or 10}" if b['split'] is not None else '') + ('  ?' if b['when'] else '') +
                '\n' + ('    ' if g else '') + (f"COPY({b['copy']})" if b['copy'] else b['type']) + (f'  · GROUP {g}' if g else ''))
            tips = [f"WHEN {b['when']['expr']}"] if b['when'] else []
            if split:
                tips.append('repeated by SPLIT')
            if g and g != group and g in seen:
                tips.append('GROUP members are not consecutive')
                item.setForeground(QtGui.QColor('red'))
            item.setToolTip('\n'.join(tips))
            group = g
            seen.add(g)
            self.list.addItem(item)
        self.list.setCurrentRow(min(max(row, 0), len(self.blocks) - 1))
        self.list.blockSignals(False)
        self.follow()
        self.show_block(pane=pane)

    def follow(self, *_):
        ''' select the block at the caret '''
        if not self.on or not self.sci.hasFocus() or self.timer.isActive():
            return
        c = len(self.text.encode()[:self.sci.SendScintilla(self.sci.SCI_GETCURRENTPOS)].decode(errors='ignore'))
        for i, b in enumerate(self.blocks):
            if b['start'] <= c < b['end']:
                self.list.setCurrentRow(i)

    def show_block(self, _=None, pane=True):
        b = self.block()
        self.sci.markerDeleteAll(0)
        first, last = self.lines(b)
        for i in range(first, last + 1):
            self.sci.markerAdd(i, 0)
        if not pane:
            return
        self.fields = {}
        body = QtWidgets.QWidget()
        if b:
            self.fill(body, b)
        old = self.pane.takeWidget()
        self.pane.setWidget(body)  # when filled: text added later may get too little height
        if old:
            old.deleteLater()  # may be the sender

    def fill(self, body, b):
        ''' the fields of block b '''
        form = QtWidgets.QFormLayout(body, fieldGrowthPolicy=QtWidgets.QFormLayout.FieldGrowthPolicy.AllNonFixedFieldsGrow)
        form.setVerticalSpacing(10)

        def label(text):
            w = QtWidgets.QLabel(f'<div style="line-height: 120%">{richDoc(text)}</div>', wordWrap=True)
            w.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
            return w

        def field(key, name, value, hint='', choices=(), doc=''):
            if key == '@extend':
                w = QtWidgets.QPlainTextEdit(value, placeholderText=hint, tabChangesFocus=True)
                w.setFixedHeight(w.fontMetrics().lineSpacing() * min(10, value.count('\n') + 3))
            else:
                w = QtWidgets.QLineEdit(value, placeholderText=hint)
                w.setMinimumHeight(w.fontMetrics().height() + 14)  # the macOS style ignores vertical text margins
                w.setTextMargins(3, 0, 3, 0)
                if choices:
                    w.setCompleter(QtWidgets.QCompleter(choices, w, caseSensitivity=Qt.CaseSensitivity.CaseInsensitive))
            w.textChanged.connect(lambda *_: self.apply(key))
            self.fields[key] = w
            if not doc:
                return form.addRow(name, w)
            both = QtWidgets.QVBoxLayout(spacing=5)  # the doc close to its field
            both.setContentsMargins(0, 0, 0, 10)
            both.addWidget(w)
            both.addWidget(label(doc))
            form.addRow(name, both)

        i = self.list.currentRow()
        refs = ['PREVIOUS', 'ABSOLUTE'] + [c['name'] for c in self.blocks[:i] if c['name'].isidentifier()]
        at, rot = b['at'] or {}, b['rot'] or {}
        form.addRow(label(f"COPY({b['copy']})" if b['copy'] else b['type']))
        field('@name', 'name', b['name'])
        field('@split', 'SPLIT', '' if b['split'] is None else b['split'] or '10', 'no')
        field('@when', 'WHEN', b['when']['expr'] if b['when'] else '', 'always')
        field('@at', 'AT', at.get('vec', ''), '0, 0, 0')
        field('@atref', 'RELATIVE', at.get('ref', ''), choices=refs)
        field('@rot', 'ROTATED', rot.get('vec', ''), '0, 0, 0')
        field('@rotref', 'RELATIVE', rot.get('ref', ''), choices=refs)
        field('@group', 'GROUP', b['group']['name'] if b['group'] else '',
              choices=sorted({c['group']['name'] for c in self.blocks if c['group']}))
        field('@extend', 'EXTEND', b['extend']['code'] if b['extend'] else '',
              "C code run after the component's TRACE, e.g.\n  if (!SCATTERED) ABSORB;")
        given = {k: self.text[s:e] for k, s, e in self.params(b)}
        comp = self.comp(b['type'])
        for p in comp.pars if comp else []:
            name = p.par_name.split()[-1]  # may come with its type
            field(name, name + ('' if p.default_value else ' *'), given.pop(name, ''), p.default_value or 'required', doc=p.doc_and_unit)
        for k, v in given.items():
            field(k, k, v, doc=f"not a parameter of {b['type']}")
        if comp:
            doc = label('')
            showCompDoc(doc, comp)
            form.addRow(doc)

    # ---- edits ----
    def valid(self, key, v):
        ''' whether v can be written without breaking the code around it '''
        if key == '@extend':
            return '%}' not in v
        if key in ('@name', '@split', '@group'):
            return bool(re.fullmatch(r'[A-Za-z_]\w*|(?i:COPY)\s*\(\s*\w+\s*\)' if key == '@name' else r'\w*', v))
        if key in ('@atref', '@rotref'):
            return bool(re.fullmatch(r'\w*|PREVIOUS\s*\(\s*\d+\s*\)', v, re.I))
        m = self.js.mask(v)
        return (self.js.uncomment(v) == v and not re.search(r'"|/\*|%\{|%\}', m)
                and self.js.closing(f'({m})', 0) == len(m) + 1
                and all(m.count(a) == m.count(b) for a, b in ('[]', '{}')))

    def value(self, key):
        w = self.fields[key]
        return w.toPlainText().strip('\n').rstrip() if key == '@extend' else w.text().strip()

    def apply(self, key):
        ''' write a field to the code; one that is not valid yet is marked, and the code left alone '''
        self.scan()
        b, v = self.block(), self.value(key)
        ok = b is not None and self.valid(key, v)
        self.fields[key].setStyleSheet('' if ok else 'border: 1px solid red;')
        if not ok:
            return
        if key == '@name':
            self.edit(b['nameStart'], b['nameStart'] + len(b['name']), v)
        elif key == '@split':
            self.edit(b['start'], b['kw'], 'REMOVABLE ' * b['removable'] + 'CPU ' * b['cpu'] + (f'SPLIT {v} ' if v else ''))
        elif key == '@when':
            self.set_clause(b['when'], b['close'] + 1, ' ', v and f'WHEN ({v})')
        elif key in ('@at', '@atref', '@rot', '@rotref'):
            k = key[:-3] if key.endswith('ref') else key
            vec, ref = self.value(k), self.value(k + 'ref')
            if not (self.valid(k, vec) and self.valid(k + 'ref', ref)):
                return
            if k == '@at':
                after = b['when']['e'] if b['when'] else b['close'] + 1
                self.set_clause(b['at'], after, '\n', f"AT ({vec or '0, 0, 0'}) RELATIVE {ref or 'ABSOLUTE'}")
            else:
                ref = ref or (b['at'] or {}).get('ref') or 'ABSOLUTE'
                self.set_clause(b['rot'], b['at']['e'] if b['at'] else b['close'] + 1, '\n', vec and f'ROTATED ({vec}) RELATIVE {ref}')
        elif key == '@group':
            self.set_clause(b['group'], b['groupAt'], '\n', v and f'GROUP {v}')
        elif key == '@extend':
            self.set_clause(b['extend'], b['extendAt'], '\n', v and f'EXTEND\n%{{\n{v}\n%}}')
        else:
            self.set_param(b, key, v)
        self.refresh(pane=False)

    def set_param(self, b, key, v):
        ''' only this parameter is rewritten: the layout and comments of the others stay '''
        ps = self.params(b)
        i = next((i for i, p in enumerate(ps) if p[0] == key), None)
        if i is not None and v:
            self.edit(*ps[i][1:], v)
        elif i is not None:
            # with the comma before it, or for the first one the comma after it
            m, name = self.js.mask(self.src), self.src.rindex(key, 0, ps[i][1])
            if i:
                s, e = m.rindex(',', 0, name), ps[i][2]
            else:
                comma = m.find(',', ps[i][2], int(b['close']))
                s, e = name, ps[i][2] if comma < 0 else comma + 1 + (m[comma + 1] == ' ')
            self.edit(s, e, '')
        elif v and ps:
            self.edit(ps[-1][2], ps[-1][2], f', {key}={v}')
        elif v:
            new = f'{key}={v}'
            self.edit(b['open'] + 1, b['open'] + 1, f'({new})' if b['bare'] else new)

    def move_block(self, i, j):
        ''' move block i before position j, then fix its GROUP: it joins a run it lands inside, leaves one it was dragged out of '''
        self.scan()
        bs = self.blocks
        if j not in (i, i + 1):
            parts = [self.text[int(b['start']):int(b['end'])] for b in bs]
            tail = re.search(r'\s*$', parts[-1])[0] or '\n\n'
            order = [k for k in range(len(bs)) if k != i]
            at = j - 1 if j > i else j
            order.insert(at, i)
            self.sci.beginUndoAction()
            self.edit(bs[0]['start'], bs[-1]['end'], '\n\n'.join(parts[k].rstrip() for k in order) + tail)
            own, before, after = (self.blocks[k]['group']['name'] if 0 <= k < len(bs) and self.blocks[k]['group'] else ''
                                  for k in (at, at - 1, at + 1))
            want = before if before and before == after else own if own in (before, after) else ''
            if want != own:
                b = self.blocks[at]
                self.set_clause(b['group'], b['groupAt'], '\n', want and f'GROUP {want}')
            self.sci.endUndoAction()
            i = at
        self.refresh(i)

    def add(self, kind):
        ''' a new component after the last one '''
        if not self.comp(kind):
            return
        self.adder.clear()
        self.scan()
        if not self.blocks and self.found['traceStart'] == len(self.src):
            QMessageBox.warning(self.ew, 'No TRACE', 'The instrument has no TRACE section to add a component to.')
            return
        names, name, k = {b['name'] for b in self.blocks}, kind.lower(), 1
        while name in names:
            name, k = f'{kind.lower()}_{k}', k + 1
        at = self.found['traceStart']
        if self.blocks:
            at = len(self.text[:int(self.blocks[-1]['end'])].rstrip())
        ref = 'PREVIOUS' if self.blocks else 'ABSOLUTE'
        self.edit(at, at, f'\n\nCOMPONENT {name} = {kind}()\nAT (0, 0, 0) RELATIVE {ref}')
        self.refresh(len(self.blocks) - 1)
        self.sci.ensureLineVisible(self.lines(self.block())[1])

    def remove(self):
        self.scan()
        b, i = self.block(), self.list.currentRow()
        if not b:
            return
        users = [c['name'] for k, c in enumerate(self.blocks) if k != i and any(
            r and (r == b['name'] or k == i + 1 and r.upper() == 'PREVIOUS')
            for r in ((c['at'] or {}).get('ref'), (c['rot'] or {}).get('ref'), c['copy']))]
        text = f"Remove {b['name']}?" + (f"\n\nPlaced relative to it or copied from it: {', '.join(users)}" if users else '')
        if QMessageBox.question(self.ew, 'Remove component', text) == QMessageBox.StandardButton.Yes:
            self.edit(b['start'], b['start'] + len(self.src) - len(self.js.without(self.src, b)), '')
            self.refresh(i)
