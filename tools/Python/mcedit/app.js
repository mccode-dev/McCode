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

// WHEN / AT / ROTATED / GROUP of block b as {s, e, ws, ..}: ws is the whitespace kept on rewrite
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
  if (init.flavour === 'mcxtrace') $('mcdisplay').innerHTML = 'mxdisplay<br>(webgl-classic)';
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

  function add(type) {
    const bs = doc.blocks, names = new Set(bs.map(b => b.name)), base = type.toLowerCase();
    let name = base, k = 1;
    while (names.has(name)) name = `${base}_${k++}`;
    const last = bs[bs.length - 1];
    const at = last ? last.start + ta.value.slice(last.start, last.end).trimEnd().length : doc.traceStart;
    sel = bs.length;
    edit(at, at, `\n\nCOMPONENT ${name} = ${type}()\nAT (0, 0, 0) RELATIVE PREVIOUS`);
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
    if (init.remote) { download(new Blob([text], { type: 'text/plain' }), fileName); saved = text; return paint(); }
    const r = await post('api/save', text);
    if (r.ok) { saved = text; paint(); } else alert((await r.json()).error);
  }
  $('save').addEventListener('click', save);
  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key === 's') { e.preventDefault(); save(); }
  });
  $('mcdoc').addEventListener('click', () => post('api/mcdoc', ''));
  $('mcdisplay').addEventListener('click', async () => {
    const b = $('mcdisplay'), label = b.innerHTML;
    if (!init.remote && ta.value !== saved) {
      if (!confirm('Save the instrument first?')) return;
      await save();
      if (ta.value !== saved) return; // save failed, already reported
    }
    b.disabled = true; b.textContent = 'compiling …';
    try {
      const r = await post('api/mcdisplay', ta.value);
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
