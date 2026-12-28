'use strict';
// mcedit-web: the .instr text is the only state. Blocks and the component pane are views of it:
// scan() finds each COMPONENT statement in TRACE as a text span, edits rewrite only that span.

// ---- scanner (pure, also run by test_scan.js) ----

// blank out comments, strings and %{ %} code blocks, keeping every position
function mask(src) {
  return src.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|%\{[\s\S]*?%\}/g, s => s.replace(/[^\n]/g, ' '));
}

// index of the ')' matching the '(' at i, or -1
function closing(m, i) {
  for (let d = 0; i < m.length; i++) {
    if (m[i] === '(') d++;
    else if (m[i] === ')' && --d === 0) return i;
  }
  return -1;
}

// [start, end) ranges of the top-level comma separated items in m[a..b)
function splitTop(m, a, b) {
  const out = [];
  let d = 0, s = a;
  for (let i = a; i < b; i++) {
    if ('([{'.includes(m[i])) d++;
    else if (')]}'.includes(m[i])) d--;
    else if (m[i] === ',' && d === 0) { out.push([s, i]); s = i + 1; }
  }
  out.push([s, b]);
  return out;
}

// keywords are case-insensitive (flex -i); clause order from mccode/src/instrument.y:
// [REMOVABLE] [CPU] [SPLIT [n]] COMPONENT name = Type(..) [WHEN exp] AT (..) ref [ROTATED (..) ref] [GROUP g] [EXTEND] [JUMP] [METADATA]
function scan(src) {
  const m = mask(src);
  const t = /\bTRACE\b/i.exec(m);
  if (!t) return { blocks: [], traceStart: src.length, traceEnd: src.length };
  const traceStart = t.index + 5;
  const endRe = /\b(SAVE|FINALLY|END)\b/gi;
  endRe.lastIndex = traceStart;
  const traceEnd = (endRe.exec(m) || { index: m.length }).index;

  const re = /\b(?:(REMOVABLE)\s+)?(?:(CPU)\s+)?(?:(SPLIT)(?:\s+(?!COMPONENT\b)(\w+))?\s+)?COMPONENT\s+(\w+)\s*=\s*(?:COPY\s*\(\s*(\w+)\s*\)|(\w+))\s*\(/gi;
  re.lastIndex = traceStart;
  const blocks = [];
  let x;
  while ((x = re.exec(m)) && x.index < traceEnd) {
    const open = re.lastIndex - 1, close = closing(m, open);
    if (close < 0) break; // unbalanced while typing
    const kw = x.index + x[0].search(/COMPONENT/i);
    blocks.push({
      start: x.index, kw, nameStart: m.indexOf(x[5], kw + 9),
      removable: !!x[1], cpu: !!x[2], split: x[3] ? (x[4] || '') : null,
      name: x[5], copy: x[6] || null, type: x[7] || null, open, close,
      params: splitTop(m, open + 1, close).map(([a, b]) => src.slice(a, b)).filter(s => s.trim())
        .map(s => { const k = s.indexOf('='); return k < 0 ? [s.trim(), ''] : [s.slice(0, k).trim(), s.slice(k + 1).trim()]; }),
    });
    re.lastIndex = close + 1;
  }
  blocks.forEach((b, i) => {
    b.end = i + 1 < blocks.length ? blocks[i + 1].start : traceEnd;
    if (b.copy) b.type = ((/^PREVIOUS$/i.test(b.copy) ? blocks[i - 1] : blocks.find(c => c.name === b.copy)) || {}).type || null;
    clauses(b, src, m);
  });
  return { blocks, traceStart, traceEnd };
}

// WHEN / AT / ROTATED / GROUP / EXTEND of block b as {s, e, ws, ..}: ws is the whitespace kept on rewrite
function clauses(b, src, m) {
  const sticky = (re, i) => { re.lastIndex = i; const r = re.exec(m); return r && re.lastIndex <= b.end ? r : null; };
  const after = r => r.index + r[0].length;
  const place = (kw, p) => {
    const r = sticky(new RegExp('(\\s*)' + kw + '\\s*', 'iy'), p);
    if (!r || m[after(r)] !== '(') return null;
    const c = closing(m, after(r));
    if (c < 0) return null;
    const rr = sticky(/\s*(?:RELATIVE\s+(PREVIOUS\s*\(\s*\d+\s*\)|\w+)|(ABSOLUTE))/iy, c + 1);
    return { s: p, e: rr ? after(rr) : c + 1, ws: r[1], vec: src.slice(after(r) + 1, c).trim(), ref: rr ? (rr[1] || rr[2]) : '' };
  };
  let p = b.close + 1, r;
  b.when = null;
  if ((r = sticky(/(\s*)WHEN\b\s*/iy, p))) {
    const q = after(r);
    let e = m[q] === '(' ? closing(m, q) + 1 : q + m.slice(q, b.end).search(/\s*\bAT\b|$/i);
    if (e <= 0) e = b.end;
    let expr = src.slice(q, e).trim();
    if (expr[0] === '(' && closing(expr, 0) === expr.length - 1) expr = expr.slice(1, -1).trim();
    b.when = { s: p, e, ws: r[1], expr };
    p = e;
  }
  b.at = place('AT', p);
  if (b.at) p = b.at.e;
  b.rot = place('ROTATED', p);
  if (b.rot) p = b.rot.e;
  b.group = (r = sticky(/(\s*)GROUP\s+(\w+)/iy, p)) ? { s: p, e: after(r), ws: r[1], name: r[2] } : null;
  b.groupAt = p;
  if (b.group) p = b.group.e;
  b.extend = null;
  b.extendAt = p;
  const o = /\s*%\{/y; // the masked %{ %} is blank: find it in the source
  if ((r = sticky(/(\s*)EXTEND\b/iy, p)) && (o.lastIndex = after(r), o.test(src))) {
    const q = o.lastIndex, c = src.indexOf('%}', q);
    if (c >= 0) b.extend = { s: p, e: c + 2, ws: r[1], code: src.slice(q, c).replace(/^[ \t]*\n/, '').replace(/\n[ \t]*$/, '') };
  }
}

const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

// ponytail: recolours the whole text per keystroke, swap in CodeMirror if large instruments lag
function highlight(src, kws, comps) {
  const re = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/)|("(?:\\.|[^"\\\n])*")|(%\{|%\})|([A-Za-z_]\w*)/g;
  let out = '', i = 0, x;
  while ((x = re.exec(src))) {
    const cls = x[1] ? 'cm' : x[2] ? 'st' : x[3] ? 'cb' : kws.has(x[4].toUpperCase()) ? 'kw' : comps.has(x[4]) ? 'cp' : '';
    out += esc(src.slice(i, x.index)) + (cls ? `<span class="${cls}">${esc(x[0])}</span>` : esc(x[0]));
    i = re.lastIndex;
  }
  return out + esc(src.slice(i)) + '\n';
}

if (typeof module !== 'undefined') module.exports = { mask, scan, highlight };

// ---- page ----

if (typeof document !== 'undefined') (async () => {
  const $ = id => document.getElementById(id);
  const ta = $('src'), hl = $('hl'), nav = $('blocks'), info = $('info');
  const init = await (await fetch('api/init')).json();
  const kws = new Set(init.keywords), comps = new Set(Object.keys(init.comps)), compInfo = {};
  let doc = scan(''), sel = 0, saved = init.text, timer;
  const fileName = init.name;

  $('logo').alt = init.flavour === 'mcxtrace' ? 'McXtrace' : 'McStas';
  $('file').textContent = init.file;
  if (init.remote) $('save').textContent = 'Export .instr';
  $('mcdoc').textContent = init.flavour === 'mcxtrace' ? 'mxdoc' : 'mcdoc';
  if (init.flavour === 'mcxtrace') $('mcrun').innerHTML = 'mxrun<br>+ mxdisplay';
  // add-component menu, one group per category
  const groups = {}, order = ['local', 'sources', 'optics', 'samples', 'monitors', 'misc', 'contrib', 'union', 'sasmodels', 'astrox', 'obsolete'];
  const rank = g => { const i = order.indexOf(g); return i < 0 ? order.length : i; }; // unknown categories last
  for (const c of comps) (groups[init.comps[c]] = groups[init.comps[c]] || []).push(c);
  const addMenu = '<select id="add" aria-label="Add component"><option value="" selected disabled>+ add component</option>' +
    Object.keys(groups).sort((a, b) => rank(a) - rank(b) || a.localeCompare(b)).map(g => `<optgroup label="${esc(g)}">` +
      groups[g].map(c => `<option>${esc(c)}</option>`).join('') + '</optgroup>').join('') + '</select>';
  ta.value = init.text;

  const post = (url, body) => fetch(url, { method: 'POST', headers: { 'X-McEdit': '1' }, body });

  function paint() {
    hl.innerHTML = highlight(bracketMarks(ta.value), kws, comps)
      .replace(/\uE000/g, '<span class="bm">').replace(/\uE001/g, '<span class="bx">').replace(/\uE002/g, '</span>');
    hl.scrollTop = ta.scrollTop; hl.scrollLeft = ta.scrollLeft;
    document.title = (ta.value === saved ? '' : '• ') + fileName + (init.flavour === 'mcxtrace' ? ' - mxedit-web' : ' - mcedit-web');
  }

  function refresh() {
    paint();
    post('api/text', ta.value); // what the sketch views draw
    doc = scan(ta.value);
    sel = Math.min(sel, Math.max(doc.blocks.length - 1, 0));
    renderBlocks();
    renderInfo();
  }

  // rewrite src[s..e) and rescan
  function edit(s, e, text) {
    ta.setRangeText(text, s, e);
    refresh();
  }

  // replace an existing clause, insert a missing one at `at`, or drop it when text is empty
  function setClause(cl, at, sep, text) {
    if (cl) edit(cl.s, cl.e, text ? cl.ws + text : '');
    else if (text) edit(at, at, sep + text);
  }

  function renderBlocks() {
    const seen = new Set();
    let split = false, html = '';
    doc.blocks.forEach((b, i) => {
      const g = b.group && b.group.name, prev = i ? doc.blocks[i - 1].group : null;
      if (g && g !== (prev && prev.name)) {
        const gap = seen.has(g);
        html += `<div class="grouphead${gap ? ' split' : ''}"${gap ? ' title="GROUP members are not consecutive"' : ''}>GROUP ${esc(g)}</div>`;
        seen.add(g);
      }
      split = split || b.split !== null;
      const cls = ['block', i === sel && 'sel', b.when && 'when', split && 'split-rail', g && 'ingroup'].filter(Boolean).join(' ');
      const badges = (b.split !== null ? `<span class="badge" title="SPLIT">×${esc(b.split || '10')}</span>` : '') +
        (b.when ? `<span class="badge" title="WHEN ${esc(b.when.expr)}">?</span>` : '');
      html += `<div class="${cls}" draggable="true" data-i="${i}">${badges}<div class="type">${esc(b.copy ? `COPY(${b.copy})` : b.type)}</div>${esc(b.name)}</div>`;
    });
    nav.innerHTML = html + addMenu;
    drawPlan();
  }

  function select(i, scroll) {
    sel = i;
    renderBlocks();
    renderInfo();
    if (scroll && doc.blocks[i]) {
      const line = ta.value.slice(0, doc.blocks[i].start).split('\n').length - 1;
      ta.scrollTop = line * parseFloat(getComputedStyle(ta).lineHeight) - 40;
      paint();
    }
  }

  async function renderInfo() {
    const b = doc.blocks[sel];
    if (!b) { info.innerHTML = ''; return; }
    const type = b.type;
    if (type && comps.has(type) && !compInfo[type]) {
      compInfo[type] = await (await fetch('api/comp?name=' + encodeURIComponent(type))).json();
      if (doc.blocks[sel] !== b) return; // rescanned meanwhile
    }
    const ci = compInfo[type] || { pars: [], info: '', description: '' };
    const vals = Object.fromEntries(b.params);
    const known = new Set(ci.pars.map(p => p.name));
    const extra = b.params.filter(([k]) => !known.has(k));
    const focus = document.activeElement && document.activeElement.dataset.k;
    const field = (k, v, ph = '') => `<input type="text" data-k="${esc(k)}" value="${esc(v)}" placeholder="${esc(ph)}">`;
    $('reflist').innerHTML = ['PREVIOUS', 'ABSOLUTE', ...doc.blocks.slice(0, sel).map(c => c.name)].map(n => `<option value="${esc(n)}">`).join('');
    $('grouplist').innerHTML = [...new Set(doc.blocks.map(c => c.group && c.group.name).filter(Boolean))].map(n => `<option value="${esc(n)}">`).join('');
    info.innerHTML = `
      <h3>${esc(b.copy ? `COPY(${b.copy})` : type)}</h3>
      <table>
        <tr><td>name</td><td>${field('@name', b.name)}</td></tr>
        <tr><td>SPLIT</td><td><input type="checkbox" data-k="@split"${b.split !== null ? ' checked' : ''}>
          <input type="text" data-k="@splitn" value="${esc(b.split || '')}" placeholder="10" size="6"></td></tr>
        <tr><td>WHEN</td><td>${field('@when', b.when ? b.when.expr : '', 'always')}</td></tr>
        <tr><td>AT</td><td>${field('@at', b.at ? b.at.vec : '', '0, 0, 0')}</td></tr>
        <tr><td>RELATIVE</td><td><input type="text" list="reflist" data-k="@atref" value="${esc(b.at ? b.at.ref : '')}"></td></tr>
        <tr><td>ROTATED</td><td>${field('@rot', b.rot ? b.rot.vec : '', '0, 0, 0')}</td></tr>
        <tr><td>RELATIVE</td><td><input type="text" list="reflist" data-k="@rotref" value="${esc(b.rot ? b.rot.ref : '')}"></td></tr>
        <tr><td>GROUP</td><td><input type="text" list="grouplist" data-k="@group" value="${esc(b.group ? b.group.name : '')}"></td></tr>
        <tr><td>EXTEND</td><td><textarea data-k="@extend" rows="${b.extend ? Math.min(10, b.extend.code.split('\n').length + 1) : 2}"
          placeholder="C code run after the component's TRACE, e.g.\n  if (!SCATTERED) ABSORB;">${esc(b.extend ? b.extend.code : '')}</textarea></td></tr>
      </table>
      <h4>Parameters</h4>
      <table>
        ${ci.pars.map(p => `<tr><td class="${p.default ? '' : 'req'}">${esc(p.name)}</td>
          <td>${field(p.name, vals[p.name] || '', p.default)}<div class="doc">${esc(p.doc)}</div></td></tr>`).join('')}
        ${extra.map(([k, v]) => `<tr><td>${esc(k)}</td><td>${field(k, v)}<div class="doc">not a parameter of ${esc(type)}</div></td></tr>`).join('')}
      </table>
      <pre class="desc">${esc(ci.info)}\n${esc(ci.description)}</pre>`;
    if (focus) { const f = info.querySelector(`[data-k="${CSS.escape(focus)}"]`); if (f) f.focus(); }
  }

  function applyField(k, el) {
    const b = doc.blocks[sel], v = el.value.trim();
    if (k === '@name') return v && edit(b.nameStart, b.nameStart + b.name.length, v);
    if (k === '@split' || k === '@splitn') {
      const on = info.querySelector('[data-k="@split"]').checked, n = info.querySelector('[data-k="@splitn"]').value.trim();
      return edit(b.start, b.kw, (b.removable ? 'REMOVABLE ' : '') + (b.cpu ? 'CPU ' : '') + (on ? 'SPLIT ' + (n ? n + ' ' : '') : ''));
    }
    if (k === '@when') return setClause(b.when, b.close + 1, ' ', v && `WHEN (${v})`);
    if (k === '@at' || k === '@atref') {
      const vec = info.querySelector('[data-k="@at"]').value.trim() || '0, 0, 0';
      const ref = info.querySelector('[data-k="@atref"]').value.trim() || 'ABSOLUTE';
      return setClause(b.at, b.close + 1, '\n', `AT (${vec}) RELATIVE ${ref}`);
    }
    if (k === '@rot' || k === '@rotref') {
      const vec = info.querySelector('[data-k="@rot"]').value.trim();
      const ref = info.querySelector('[data-k="@rotref"]').value.trim() || (b.at ? b.at.ref : 'ABSOLUTE');
      return setClause(b.rot, b.at ? b.at.e : b.close + 1, '\n', vec && `ROTATED (${vec}) RELATIVE ${ref}`);
    }
    if (k === '@group') return setClause(b.group, b.groupAt, '\n', v && `GROUP ${v}`);
    if (k === '@extend') return setClause(b.extend, b.extendAt, '\n', v && `EXTEND\n%{\n${el.value.replace(/^\s*\n|\s+$/g, '')}\n%}`);
    // parameters: definition order first, then unknown ones as found
    const list = [...info.querySelectorAll('input[type=text]:not([data-k^="@"])')]
      .map(f => [f.dataset.k, f.value.trim()]).filter(([, val]) => val).map(([n, val]) => `${n}=${val}`);
    const one = list.join(', ');
    edit(b.open + 1, b.close, one.length > 60 ? '\n    ' + list.join(',\n    ') + '\n' : one);
  }

  // move block i before position j (j = blocks.length: to the end), then fix its GROUP
  function move(i, j) {
    const bs = doc.blocks, src = ta.value;
    if (j === i || j === i + 1) return;
    const parts = bs.map(b => src.slice(b.start, b.end));
    const tail = parts[parts.length - 1].match(/\s*$/)[0] || '\n\n';
    const order = bs.map((_, k) => k).filter(k => k !== i);
    order.splice(j > i ? j - 1 : j, 0, i);
    ta.setRangeText(order.map(k => parts[k].trimEnd()).join('\n\n') + tail, bs[0].start, bs[bs.length - 1].end);
    sel = order.indexOf(i);
    refresh();
    // GROUP follows the neighbours: joins a run it lands inside, leaves one it was dragged out of
    const nb = doc.blocks, b = nb[sel], g = c => (c && c.group ? c.group.name : '');
    const own = g(b), p = g(nb[sel - 1]), n = g(nb[sel + 1]);
    const want = p && p === n ? p : own && (own === p || own === n) ? own : '';
    if (want !== own) setClause(b.group, b.groupAt, '\n', want && `GROUP ${want}`);
  }

  // a new component after block i (default: the last), placed by clause `place`
  function add(type, i = doc.blocks.length - 1, place = 'AT (0, 0, 0) RELATIVE PREVIOUS') {
    const bs = doc.blocks, names = new Set(bs.map(b => b.name)), base = type.toLowerCase();
    let name = base, k = 1;
    while (names.has(name)) name = `${base}_${k++}`;
    const prev = bs[i], next = bs[i + 1];
    // the next component keeps its place: its PREVIOUS becomes the name of the one before the new one
    // ponytail: PREVIOUS(n) of later components is not adjusted
    if (next) for (const cl of [next.rot, next.at]) // ROTATED first: it comes later in the text
      if (cl && /^PREVIOUS$/i.test(cl.ref)) edit(cl.e - cl.ref.length, cl.e, prev ? prev.name : 'ABSOLUTE');
    const at = prev ? prev.start + ta.value.slice(prev.start, prev.end).trimEnd().length : doc.traceStart;
    sel = i + 1;
    edit(at, at, `\n\nCOMPONENT ${name} = ${type}()\n${place}`);
    select(sel, true);
  }

  // code pane
  ta.addEventListener('input', e => {
    paint(); clearTimeout(timer); timer = setTimeout(refresh, 250);
    if (e.inputType === 'insertText' || e.inputType === 'insertLineBreak' || (list && e.inputType === 'deleteContentBackward')) assist();
    else close();
  });
  ta.addEventListener('scroll', () => { hl.scrollTop = ta.scrollTop; hl.scrollLeft = ta.scrollLeft; });
  const caretSelect = () => {
    const i = doc.blocks.findIndex(b => ta.selectionStart >= b.start && ta.selectionStart < b.end);
    if (i >= 0 && i !== sel) select(i);
  };
  ta.addEventListener('click', caretSelect);

  // ---- code assist, as mcgui's editor: lists at the caret, and the bracket matching the one at the caret ----
  const pop = $('pop');
  const blank = s => s.replace(/[^\n]/g, ' ');
  const plain = src => src.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|%\{|%\}/g, blank); // C code kept
  let list = null; // { items: [[label, text to insert]], from, i }

  // what to offer at caret c: parameters inside "= Type(", components after RELATIVE, else keywords and components
  async function choices(c) {
    const m = mask(ta.value).slice(0, c); // comments, strings and C code blanked: no lists there
    let x, y;
    if ((x = /\bRELATIVE\s+(\w*)$/i.exec(m))) {
      const names = [...m.matchAll(/\bCOMPONENT\s+(\w+)\s*=/gi)].map(z => z[1]).slice(0, -1).reverse(); // not the current one
      return { word: x[1], items: [...new Set(names), 'PREVIOUS', 'ABSOLUTE'].map(n => [n, n]) };
    }
    let o = -1; // innermost unclosed bracket
    for (let i = c - 1, d = 0; i >= 0 && o < 0; i--) {
      if (')]}'.includes(m[i])) d++;
      else if ('([{'.includes(m[i]) && !d--) o = i;
    }
    // ponytail: like mcgui, a comma in a nested call counts as a parameter separator
    if (o >= 0 && m[o] === '(' && (x = /\bCOMPONENT\s+\w+\s*=\s*(\w+)\s*$/i.exec(m.slice(0, o))) &&
        comps.has(x[1]) && (y = /(?:^|,)\s*(\w*)$/.exec(m.slice(o + 1)))) {
      if (!compInfo[x[1]]) compInfo[x[1]] = await (await fetch('api/comp?name=' + encodeURIComponent(x[1]))).json();
      const given = new Set([...m.slice(o + 1).matchAll(/(\w+)\s*=/g)].map(z => z[1]));
      return { word: y[1], items: compInfo[x[1]].pars.filter(p => !given.has(p.name))
        .map(p => [p.name + (p.default ? '=' + p.default : ''), p.name + '=']) };
    }
    if ((x = /(?:^|[^\w.])([A-Za-z_]\w*)$/.exec(m)))
      return { word: x[1], items: [...init.keywords, ...comps].map(n => [n, n]) };
    return null;
  }

  async function assist() {
    const c = ta.selectionStart, r = ta.selectionEnd === c && await choices(c);
    if (!r || ta.selectionStart !== c) return close(); // none, or typed on meanwhile
    const w = r.word.toLowerCase(), items = r.items.filter(([l]) => l.toLowerCase().startsWith(w) && l !== r.word);
    if (!items.length) return close();
    list = { items, from: c - r.word.length, i: 0 };
    pop.innerHTML = items.map(([l], i) => `<li${i ? '' : ' class="on"'}>${esc(l)}</li>`).join('');
    pop.hidden = false;
    // below the caret, above it near the bottom; monospace and no wrapping, so line and column give the place
    const cs = getComputedStyle(ta), lh = parseFloat(cs.lineHeight), before = ta.value.slice(0, c);
    let col = 0;
    for (const ch of before.slice(before.lastIndexOf('\n') + 1)) col = ch === '\t' ? col + 4 - col % 4 : col + 1;
    const probe = hl.appendChild(document.createElement('span')); // character width in the code's own font
    probe.textContent = '0'.repeat(100);
    const cw = probe.getBoundingClientRect().width / 100, top = parseFloat(cs.paddingTop) + before.split('\n').length * lh - ta.scrollTop;
    probe.remove();
    pop.style.left = parseFloat(cs.paddingLeft) + col * cw - ta.scrollLeft + 'px';
    pop.style.top = (top + pop.offsetHeight > ta.clientHeight ? top - lh - pop.offsetHeight : top) + 'px';
  }

  function close() { list = null; pop.hidden = true; }

  function accept() {
    const [, text] = list.items[list.i], from = list.from;
    close();
    ta.setRangeText(text, from, ta.selectionStart, 'end');
    ta.dispatchEvent(new Event('input')); // repaint and rescan, no new list
  }

  ta.addEventListener('keydown', e => {
    if (!list) return;
    const n = list.items.length;
    if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
      e.preventDefault();
      list.i = (list.i + (e.key === 'ArrowDown' ? 1 : n - 1)) % n;
      [...pop.children].forEach((li, i) => li.classList.toggle('on', i === list.i));
      pop.children[list.i].scrollIntoView({ block: 'nearest' });
    } else if (e.key === 'Enter' || e.key === 'Tab') { e.preventDefault(); accept(); }
    else if (['Escape', 'ArrowLeft', 'ArrowRight', 'Home', 'End', 'PageUp', 'PageDown'].includes(e.key)) close();
  });
  pop.addEventListener('mousedown', e => { // keep the focus in the code
    e.preventDefault();
    const li = e.target.closest('li');
    if (li) { list.i = [...pop.children].indexOf(li); accept(); }
  });
  for (const ev of ['blur', 'click']) ta.addEventListener(ev, close);
  ta.addEventListener('scroll', () => list && assist()); // follow the caret

  // sentinels around the bracket at the caret and its partner, made spans by paint()
  function bracketMarks(src) {
    const c = ta.selectionStart, p = plain(src), br = '([{)]}';
    const a = br.includes(p[c - 1]) ? c - 1 : br.includes(p[c]) ? c : -1;
    if (a < 0 || ta.selectionEnd !== c || document.activeElement !== ta) return src;
    const k = br.indexOf(p[a]) % 3, open = br.indexOf(p[a]) < 3, step = open ? 1 : -1;
    let b = -1;
    for (let i = a, d = 0; i >= 0 && i < p.length; i += step) {
      d += p[i] === br[k] ? step : p[i] === br[k + 3] ? -step : 0;
      if (d === 0) { b = i; break; }
    }
    const wrap = (s, i, mark) => s.slice(0, i) + mark + s[i] + '\uE002' + s.slice(i + 1);
    if (b < 0) return wrap(src, a, '\uE001');
    return wrap(wrap(src, Math.max(a, b), '\uE000'), Math.min(a, b), '\uE000');
  }
  document.addEventListener('selectionchange', () => document.activeElement === ta && paint());
  ta.addEventListener('blur', paint);
  ta.addEventListener('keyup', e => e.key.startsWith('Arrow') && caretSelect());

  // block pane
  nav.addEventListener('click', e => { const b = e.target.closest('.block'); if (b) select(+b.dataset.i, true); });
  nav.addEventListener('dragstart', e => e.dataTransfer.setData('text/plain', e.target.dataset.i));
  nav.addEventListener('dragover', e => e.preventDefault());
  nav.addEventListener('drop', e => {
    e.preventDefault();
    const from = +e.dataTransfer.getData('text/plain'), t = e.target.closest('.block');
    if (!t) return move(from, doc.blocks.length);
    const r = t.getBoundingClientRect();
    move(from, +t.dataset.i + (e.clientY > r.top + r.height / 2 ? 1 : 0));
  });
  nav.addEventListener('change', e => { if (e.target.id === 'add' && comps.has(e.target.value)) add(e.target.value); });

  // component pane
  info.addEventListener('change', e => e.target.dataset.k && applyField(e.target.dataset.k, e.target));

  // ---- 2D view: top view of what mcdisplay draws, z along the beam and x up; edited with the mouse ----
  const cv = $('plan'), bar = $('planbar'), planAdd = $('planadd');
  let geo = null, geoNote = '', view = null, shift = {}, parts = [], drag = null, addAt = null;

  // shapes of one mcdisplay draw call, as polylines of local [x, y, z] points
  const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const unit = a => { const n = Math.hypot(...a) || 1; return a.map(v => v / n); };
  const ring = (c, u, v, r, n = 24) => Array.from({ length: n + 1 }, (_, k) =>
    [0, 1, 2].map(i => c[i] + r * (Math.cos(2 * Math.PI * k / n) * u[i] + Math.sin(2 * Math.PI * k / n) * v[i])));
  const across = axis => { const w = unit(axis), u = unit(cross(w, Math.abs(w[0]) < .9 ? [1, 0, 0] : [0, 1, 0])); return [u, cross(w, u), w]; };
  const planes = { xy: [[1, 0, 0], [0, 1, 0]], xz: [[1, 0, 0], [0, 0, 1]], yz: [[0, 1, 0], [0, 0, 1]] };
  const add3 = (c, w, s) => c.map((v, i) => v + s * w[i]);
  function shapes({ key, args: a }) {
    const P = i => a.slice(i, i + 3);
    switch (key) {
      case 'line': case 'dashed_line': return [[P(0), P(3)]];
      case 'multiline': return [Array.from({ length: Math.floor(a.length / 3) }, (_, k) => P(3 * k))];
      case 'circle': { const [u, v] = planes[a[0]] || planes.xy; return [ring(a.slice(1, 4), u, v, a[4])]; }
      case 'rectangle': {
        const [u, v] = planes[a[0]] || planes.xy, c = a.slice(1, 4), w = a[4] / 2, h = a[5] / 2;
        return [[[-w, -h], [w, -h], [w, h], [-w, h], [-w, -h]].map(([s, t]) => [0, 1, 2].map(i => c[i] + s * u[i] + t * v[i]))];
      }
      case 'box': { // ponytail: ignores the optional axis vector of rotated boxes
        const c = P(0), d = [a[3] / 2, a[4] / 2, a[5] / 2], q = k => c.map((v, i) => v + (k >> i & 1 ? d[i] : -d[i])), out = [];
        for (let k = 0; k < 8; k++) for (const bit of [1, 2, 4]) if (!(k & bit)) out.push([q(k), q(k | bit)]);
        return out;
      }
      case 'sphere': return Object.values(planes).map(([u, v]) => ring(P(0), u, v, a[3]));
      case 'new_circle': case 'disc': { const [u, v] = across(P(4)); return [ring(P(0), u, v, a[3])]; }
      case 'annulus': { const [u, v] = across(P(5)); return [ring(P(0), u, v, a[3]), ring(P(0), u, v, a[4])]; }
      case 'cylinder': case 'cone': {
        const [u, v, w] = across(key === 'cone' ? P(5) : P(6)), h = a[4] / 2, c = P(0);
        const ends = key === 'cone' ? [ring(c, u, v, a[3])] : [ring(add3(c, w, -h), u, v, a[3]), ring(add3(c, w, h), u, v, a[3])];
        const tip = add3(c, w, key === 'cone' ? a[4] : h);
        return [...ends, ...[u, v].flatMap(e => [-1, 1].map(s => [add3(add3(c, w, key === 'cone' ? 0 : -h), e, s * a[3]),
          key === 'cone' ? tip : add3(add3(c, w, h), e, s * a[3])]))];
      }
      default: return []; // polygon, polyhedron, magnify: not drawn yet
    }
  }

  // global frame {t, R} of each block: from the geometry, else from a numeric AT chain (ROTATED ignored)
  function layout() {
    const byName = Object.fromEntries((geo ? geo.components : []).map(c => [c.name, c]));
    const frames = [];
    const refFrame = (b, i) => {
      const r = b.at ? b.at.ref : '', n = /^PREVIOUS\s*(?:\(\s*(\d+)\s*\))?$/i.exec(r);
      if (!r || /^ABSOLUTE$/i.test(r)) return { t: [0, 0, 0], R: [[1, 0, 0], [0, 1, 0], [0, 0, 1]] };
      if (n) return frames[i - (+n[1] || 1)] || (i - (+n[1] || 1) < 0 ? refFrame({}, 0) : null);
      const j = doc.blocks.findIndex(c => c.name === r);
      return j >= 0 && j < i ? frames[j] : null;
    };
    parts = doc.blocks.map((b, i) => {
      const g = byName[b.name], ref = refFrame(b, i);
      let f = null;
      if (g) { const m = g.m4; f = { t: [m[3], m[7], m[11]], R: [m.slice(0, 3), m.slice(4, 7), m.slice(8, 11)] }; }
      else if (ref && b.at) {
        const v = b.at.vec.split(',').map(Number);
        if (v.length === 3 && v.every(Number.isFinite)) f = { t: ref.t.map((t, k) => t + ref.R[k][0] * v[0] + ref.R[k][1] * v[1] + ref.R[k][2] * v[2]), R: ref.R };
      }
      frames[i] = f;
      const glob = p => f.t.map((t, k) => t + f.R[k][0] * p[0] + f.R[k][1] * p[1] + f.R[k][2] * p[2]);
      return { i, name: b.name, f, ref, guess: !g, lines: g ? g.drawcalls.flatMap(shapes).map(l => l.map(glob)) : [] };
    });
  }

  const toScreen = ([x, , z]) => [view.ox + z * view.s, view.oy - x * view.s];
  const toWorld = (sx, sy) => [(view.oy - sy) / view.s, (sx - view.ox) / view.s]; // [x, z]
  // a point p of part q as shown: turned about its origin (z towards x) and moved, after a drag
  const tf = (p, q) => {
    const m = shift[q.name];
    if (!m) return p;
    const o = q.f.t, c = Math.cos(m.a), s = Math.sin(m.a), z = p[2] - o[2], x = p[0] - o[0];
    return [o[0] + z * s + x * c + m.d[0], p[1] + m.d[1], o[2] + z * c - x * s + m.d[2]];
  };

  function fit() {
    const pts = parts.flatMap(q => q.f ? [q.f.t, ...q.lines.flat()] : []);
    const W = cv.clientWidth, H = cv.clientHeight;
    if (!pts.length || !W) return void (view = { s: 50, ox: 40, oy: H / 2 });
    const zs = pts.map(p => p[2]), xs = pts.map(p => p[0]), z0 = Math.min(...zs), z1 = Math.max(...zs), x0 = Math.min(...xs), x1 = Math.max(...xs);
    const s = Math.min((W - 80) / Math.max(z1 - z0, .1), (H - 80) / Math.max(x1 - x0, .1));
    view = { s, ox: 40 - z0 * s + (W - 80 - (z1 - z0) * s) / 2, oy: H / 2 + (x0 + x1) / 2 * s };
  }

  function drawPlan() {
    if (cv.hidden) return;
    const dpr = devicePixelRatio || 1, W = cv.clientWidth, H = cv.clientHeight;
    if (cv.width !== W * dpr || cv.height !== H * dpr) { cv.width = W * dpr; cv.height = H * dpr; }
    layout();
    if (!view) fit();
    const g = cv.getContext('2d');
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, W, H);
    const css = getComputedStyle(document.documentElement), color = n => css.getPropertyValue('--' + n).trim();
    g.strokeStyle = color('line'); g.beginPath(); g.moveTo(0, view.oy); g.lineTo(W, view.oy); g.stroke(); // z axis
    g.font = '11px system-ui, sans-serif';
    const hidden = [], labels = [];
    parts.forEach((q, n) => {
      if (!q.f) return hidden.push(q.name);
      const on = q.i === sel;
      g.strokeStyle = color(on ? 'accent' : q.guess ? 'edge' : 'fg');
      g.lineWidth = on ? 2 : 1;
      g.setLineDash(q.guess ? [4, 3] : []);
      for (const l of q.lines) { g.beginPath(); l.forEach((p, k) => g[k ? 'lineTo' : 'moveTo'](...toScreen(tf(p, q)))); g.stroke(); }
      const [sx, sy] = toScreen(tf(q.f.t, q));
      if (q.guess) g.strokeRect(sx - 5, sy - 5, 10, 10); // not in the compiled geometry (yet)
      g.setLineDash([]);
      g.fillStyle = color(on ? 'accent' : 'dim');
      const ly = sy + (n % 2 ? 16 + (n % 4 > 1 ? 12 : 0) : -10 - (n % 4 > 1 ? 12 : 0)); // stagger labels
      const w = g.measureText(q.name).width; // skip a label that would cover another, except the selected one
      if (!on && labels.some(([x, y, lw]) => sx + 2 < x + lw && x < sx + 2 + w && Math.abs(y - ly) < 12)) return;
      labels.push([sx + 2, ly, w]);
      g.beginPath(); g.moveTo(sx, sy); g.lineTo(sx, ly + (n % 2 ? -10 : 2)); g.strokeStyle = color('line'); g.lineWidth = 1; g.stroke();
      g.fillText(q.name, sx + 2, ly);
    });
    // scale bar
    const m = 10 ** Math.floor(Math.log10(120 / view.s)), len = m * view.s;
    g.fillStyle = color('fg'); g.fillRect(12, H - 14, len, 2); g.fillText(`${m} m`, 12, H - 18);
    bar.textContent = (geo ? 'Top view of the saved instrument, as mcdisplay draws it.' : 'Top view: positions from the code, where they are plain numbers.') +
      ' Click: select · drag the selected: move · Ctrl/Alt-drag: turn · right-click: add here · wheel: zoom · drag: pan · double-click: fit' +
      (geoNote ? '\n' + geoNote : '') + (ta.value !== saved ? '\nUnsaved edits: Save (Ctrl+S) to redraw from the code.' : '') +
      (hidden.length ? '\nNot placed: ' + hidden.join(', ') : '');
  }

  async function loadPlan() {
    if (cv.hidden) return;
    geoNote = 'Compiling for the geometry …';
    drawPlan();
    const r = await fetch('api/geometry'), j = await r.json();
    geo = r.ok ? j : null;
    const lines = r.ok ? [] : j.error.trim().split('\n'), errors = lines.filter(l => /error/i.test(l)).slice(0, 2);
    geoNote = r.ok ? '' : 'mcdisplay failed, dashed boxes are guessed from the code: ' + (errors.length ? errors : lines.slice(-1)).join(' ');
    shift = {}; view = null;
    drawPlan();
  }

  $('mode').addEventListener('click', () => {
    const plan = cv.hidden;
    cv.hidden = bar.hidden = !plan; ta.hidden = hl.hidden = plan; planAdd.hidden = true;
    $('mode').textContent = plan ? 'Code' : '2D';
    if (plan) { if (!geo) loadPlan(); else drawPlan(); }
    else paint();
  });
  new ResizeObserver(() => drawPlan()).observe(cv);
  matchMedia('(prefers-color-scheme: dark)').addEventListener('change', drawPlan);

  // the component under the mouse, within 8 px of a line or its origin
  function pick(mx, my) {
    let best = null, bd = 8;
    const seg = (a, b) => { const [ax, ay] = a, [bx, by] = b, dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
      const t = l ? Math.max(0, Math.min(1, ((mx - ax) * dx + (my - ay) * dy) / l)) : 0; return Math.hypot(ax + t * dx - mx, ay + t * dy - my); };
    for (const q of parts) {
      if (!q.f) continue;
      const o = toScreen(tf(q.f.t, q));
      let dist = Math.hypot(o[0] - mx, o[1] - my);
      for (const l of q.lines) for (let k = 1; k < l.length; k++) dist = Math.min(dist, seg(toScreen(tf(l[k - 1], q)), toScreen(tf(l[k], q))));
      if (dist < bd) { bd = dist; best = q; }
    }
    return best;
  }

  // the parts of the (x, y, z) of clause cl as {s, e, v}: v is the value when it is a plain number, else NaN
  function vecParts(cl) {
    if (!cl) return null;
    const src = ta.value, open = src.indexOf('(', cl.s), items = splitTop(src, open + 1, closing(src, open));
    return items.length !== 3 ? null : items.map(([s, e]) => {
      const raw = src.slice(s, e);
      return { s: s + raw.search(/\S|$/), e: s + raw.trimEnd().length, v: /^\s*[-+]?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?\s*$/i.test(raw) ? +raw : NaN };
    });
  }
  const num = v => String(+v.toFixed(3));
  const col = (R, k) => [R[0][k], R[1][k], R[2][k]]; // axis k of a frame, in global coordinates
  const angle = (mx, my, q) => { const [ox, oy] = toScreen(tf(q.f.t, q)); return Math.atan2(oy - my, mx - ox); }; // from z towards x

  const mouse = e => { const r = cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; };
  cv.addEventListener('mousedown', e => {
    if (e.button !== 0) return;
    planAdd.hidden = true;
    const [mx, my] = mouse(e), q = pick(mx, my), b = q && doc.blocks[q.i];
    if (q && q.i !== sel) return select(q.i);
    const m = (q && shift[q.name]) || { d: [0, 0, 0], a: 0 };
    drag = null;
    if (q && (e.ctrlKey || e.altKey)) { // rotate about y: the y angle of ROTATED, or a new ROTATED
      const r = vecParts(b.rot);
      if (r ? !isNaN(r[1].v) : b.at) drag = { rot: true, q, r, m, mx, my, start: null, d: 0 };
    } else if (q && q.ref) { // move: the x and z of AT that are plain numbers, along the axes of its reference
      const p = vecParts(b.at);
      if (p && (!isNaN(p[0].v) || !isNaN(p[2].v))) drag = { q, p, m, mx, my, d: [0, 0] };
    }
    drag = drag || { pan: true, mx, my, ox: view.ox, oy: view.oy };
  });
  addEventListener('mousemove', e => {
    if (!drag) return;
    const [mx, my] = mouse(e);
    if (drag.pan) { view.ox = drag.ox + mx - drag.mx; view.oy = drag.oy + my - drag.my; return drawPlan(); }
    const { q, m } = drag;
    let note;
    if (drag.rot) {
      const [ox, oy] = toScreen(tf(q.f.t, q));
      if (drag.start === null) { // the angle counts from where the mouse is clear of the origin
        if (Math.hypot(mx - ox, my - oy) > 10) drag.start = angle(mx, my, q);
        return;
      }
      drag.d = Math.round(((angle(mx, my, q) - drag.start) * 180 / Math.PI + 540) % 360 - 180); // whole degrees
      shift[q.name] = { d: m.d, a: m.a + drag.d * Math.PI / 180 };
      note = `rotation about y: ${drag.d > 0 ? '+' : ''}${drag.d}°`;
    } else {
      // mouse move (X up, Z right, in m) as a*ex + b*ez of the reference's x and z axes, seen from above
      const X = -(my - drag.my) / view.s, Z = (mx - drag.mx) / view.s, ex = col(q.ref.R, 0), ez = col(q.ref.R, 2);
      const fx = !isNaN(drag.p[0].v), fz = !isNaN(drag.p[2].v), det = ex[0] * ez[2] - ez[0] * ex[2];
      const along = (w) => { const n = w[0] * w[0] + w[2] * w[2]; return n > 1e-6 ? (X * w[0] + Z * w[2]) / n : 0; };
      let [a, b] = fx && fz && Math.abs(det) > 1e-6 ? [(X * ez[2] - ez[0] * Z) / det, (ex[0] * Z - X * ex[2]) / det]
        : [fx && !fz ? along(ex) : 0, fz && !fx ? along(ez) : 0];
      if (fx && fz && Math.abs(det) <= 1e-6) b = along(ez); // reference tilted: z only
      drag.d = [a, b].map(v => Math.round(v * 1000) / 1000); // in m, to 1 mm
      shift[q.name] = { d: m.d.map((v, k) => v + drag.d[0] * ex[k] + drag.d[1] * ez[k]), a: m.a };
      note = ['x', , 'z'].map((n, k) => n && !isNaN(drag.p[k].v) ? `${n} = ${num(drag.p[k].v + drag.d[k / 2])} m` : '').filter(Boolean).join(', ');
    }
    drawPlan();
    bar.textContent += '\n' + note;
  });
  addEventListener('mouseup', () => {
    const d = drag;
    drag = null;
    if (!d || d.pan) return;
    const b = doc.blocks[d.q.i];
    if (d.rot) {
      if (!d.d) return;
      if (d.r) edit(d.r[1].s, d.r[1].e, num(d.r[1].v + d.d));
      else { const ref = b.at.ref && !/^ABSOLUTE$/i.test(b.at.ref) ? 'RELATIVE ' + b.at.ref : 'ABSOLUTE';
        setClause(null, b.at.e, '\n', `ROTATED (0, ${d.d}, 0) ${ref}`); }
    } else { // z first: it comes later in the text
      if (d.d[1]) edit(d.p[2].s, d.p[2].e, num(d.p[2].v + d.d[1]));
      if (d.d[0]) edit(d.p[0].s, d.p[0].e, num(d.p[0].v + d.d[0]));
    }
    select(d.q.i);
  });
  cv.addEventListener('dblclick', () => { view = null; drawPlan(); });
  cv.addEventListener('wheel', e => {
    e.preventDefault();
    const [mx, my] = mouse(e), k = Math.exp(-e.deltaY / 500);
    view.ox = mx - (mx - view.ox) * k; view.oy = my - (my - view.oy) * k; view.s *= k;
    drawPlan();
  }, { passive: false });

  // right-click: add a component at that point, after the last placed component before it along z
  cv.addEventListener('contextmenu', e => {
    e.preventDefault();
    if (drag && drag.rot) return; // macOS: Ctrl-click is a right-click
    const [mx, my] = mouse(e), [x, z] = toWorld(mx, my);
    const at = q => tf(q.f.t, q); // as shown, also after a drag
    const before = parts.filter(q => q.f && at(q)[2] <= z).sort((p, q) => at(p)[2] - at(q)[2] || p.i - q.i).pop();
    let place = `AT (0, 0, ${+z.toFixed(3)}) ABSOLUTE`;
    if (before) { // along the beam of the component before: its own z axis
      const f = before.f, t = at(before), dz = (x - t[0]) * f.R[0][2] + (z - t[2]) * f.R[2][2];
      place = `AT (0, 0, ${+dz.toFixed(3)}) RELATIVE ${before.name}`;
    }
    addAt = { i: before ? before.i : -1, place };
    planAdd.innerHTML = `<option disabled>add after ${esc(before ? before.name : 'the start of TRACE')}:</option>` + addMenu.replace(/^<select[^>]*><option[^>]*>[^<]*<\/option>|<\/select>$/g, '');
    planAdd.style.left = Math.min(mx, cv.clientWidth - 200) + 'px';
    planAdd.style.top = Math.min(my, cv.clientHeight - 240) + 'px';
    planAdd.hidden = false;
    planAdd.focus();
  });
  planAdd.addEventListener('change', () => {
    planAdd.hidden = true;
    if (comps.has(planAdd.value) && addAt) add(planAdd.value, addAt.i, addAt.place);
  });
  planAdd.addEventListener('keydown', e => { if (e.key === 'Escape') planAdd.hidden = true; });
  planAdd.addEventListener('blur', () => { planAdd.hidden = true; });

  // save / export
  function download(blob, name) {
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = name;
    a.click();
  }
  // a remote instrument is downloaded, a local one written in place
  async function save() {
    const text = ta.value;
    if (init.remote) { download(new Blob([text], { type: 'text/plain' }), fileName); saved = text; loadPlan(); return paint(); }
    const r = await post('api/save', text);
    if (r.ok) { saved = text; paint(); loadPlan(); } else alert((await r.json()).error);
  }
  $('save').addEventListener('click', save);
  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key === 's') { e.preventDefault(); save(); }
  });
  $('mcdoc').addEventListener('click', () => post('api/mcdoc', ''));
  // the tools run the saved file: false when it is not saved
  async function saveFirst() {
    if (init.remote || ta.value === saved) return true;
    if (!confirm('Save the instrument first?')) return false;
    await save();
    return ta.value === saved; // a failed save is already reported
  }
  $('jupylab').addEventListener('click', async () => {
    if (!await saveFirst()) return;
    const r = await post('api/jupylab', ta.value);
    if (!r.ok) alert((await r.json()).error);
  });
  $('mcrun').addEventListener('click', async () => {
    const b = $('mcrun'), label = b.innerHTML;
    if (!await saveFirst()) return;
    b.disabled = true; b.textContent = 'running …';
    try {
      const r = await post('api/mcrun?n=' + encodeURIComponent($('ncount').value), ta.value);
      if (!r.ok) alert((await r.json()).error);
    } finally { b.disabled = false; b.innerHTML = label; }
  });
  // send text typed within the rescan delay before the link opens its tab
  for (const id of ['diagram', 'sketch3d', 'guess3d']) $(id).addEventListener('pointerdown', () => post('api/text', ta.value));
  $('export').addEventListener('click', async () => {
    const r = await post('api/export', ta.value);
    if (!r.ok) return alert((await r.json()).error);
    download(await r.blob(), fileName.replace(/\.instr$/, '') + '.py');
  });

  refresh();
})();
