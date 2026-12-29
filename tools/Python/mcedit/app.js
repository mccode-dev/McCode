'use strict';
// mcedit-web: the .instr text is the only state. Blocks and the component pane are views of it:
// scan() finds each COMPONENT statement in TRACE as a text span, edits rewrite only that span.

// ---- scanner (pure, also run by test_scan.js) ----

// blank out comments, strings and %{ %} code blocks, keeping every position
function mask(src) {
  return src.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|%\{[\s\S]*?%\}/g, s => s.replace(/[^\n]/g, ' '));
}

// blank out comments only
function uncomment(src) {
  return src.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|%\{[\s\S]*?%\}/g, s => s[0] === '/' ? s.replace(/[^\n]/g, ' ') : s);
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

  const re = /\b(?:(REMOVABLE)\s+)?(?:(CPU)\s+)?(?:(SPLIT)(?:\s+(?!COMPONENT\b)(\w+))?\s+)?COMPONENT\s+(COPY\s*\(\s*\w+\s*\)|\w+)\s*=\s*(?:COPY\s*\(\s*(\w+(?:\s*\(\s*\d+\s*\))?)\s*\)(\s*\()?|(\w+)\s*\()/gi;
  re.lastIndex = traceStart;
  const blocks = [];
  let x;
  while ((x = re.exec(m)) && x.index < traceEnd) {
    // COPY(c) without a parameter list: open and close are both its ')'
    const bare = !!x[6] && !x[7], open = re.lastIndex - 1, close = bare ? open : closing(m, open);
    if (close < 0) break; // unbalanced while typing
    const kw = x.index + x[0].search(/COMPONENT/i);
    blocks.push({
      start: x.index, kw, nameStart: m.indexOf(x[5], kw + 9),
      removable: !!x[1], cpu: !!x[2], split: x[3] ? (x[4] || '') : null,
      name: x[5], copy: x[6] || null, type: x[8] || null, bare, open, close,
      params: splitTop(m, open + 1, close).map(([a, b]) => src.slice(a, b)).filter(s => s.trim())
        .map(s => { const k = s.indexOf('='); return k < 0 ? [s.trim(), ''] : [s.slice(0, k).trim(), s.slice(k + 1).trim()]; }),
    });
    re.lastIndex = close + 1;
  }
  blocks.forEach((b, i) => {
    b.end = i + 1 < blocks.length ? blocks[i + 1].start : traceEnd;
    const prev = b.copy && /^PREVIOUS\b\D*(\d*)/i.exec(b.copy);
    if (b.copy) b.type = ((prev ? blocks[i - (prev[1] || 1)] : blocks.find(c => c.name === b.copy)) || {}).type || null;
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

// parameters of DEFINE INSTRUMENT name(..) as {name, unit, def, doc}: def is null when required
function instrPars(src) {
  const m = mask(src), d = /\bDEFINE\s+INSTRUMENT\s+\w+\s*\(/i.exec(m);
  if (!d) return [];
  const open = d.index + d[0].length - 1, close = closing(m, open), code = uncomment(src);
  return (close < 0 ? [] : splitTop(m, open + 1, close)).map(([a, b]) => {
    const x = /^\s*(?:\w+\s*\*\s*|\w+\s+)?(\w+)\s*(?:\/\s*"([^"]*)"\s*)?(?:=\s*([\s\S]*?))?\s*$/.exec(code.slice(a, b));
    if (!x) return null;
    const doc = new RegExp('^[\\s*]*' + x[1] + '\\s*:\\s*(.*)', 'm').exec(src.slice(0, d.index)); // %P of the header
    return { name: x[1], unit: x[2] || '', def: x[3] === undefined ? null : x[3], doc: doc ? doc[1].trim() : '' };
  }).filter(Boolean);
}

// source without component i; comments that follow it stay, as they belong to the next one
function without(src, b) {
  let e = b.start + uncomment(src).slice(b.start, b.end).trimEnd().length;
  e += /^[ \t]*(?:\/\/[^\n]*)?\s*/.exec(src.slice(e, b.end))[0].length;
  return src.slice(0, b.start) + src.slice(e);
}

// how well q matches name, lower is better, -1 for no match: its letters in order, case and _ ignored
function fuzzy(q, name) {
  const plain = s => s.toLowerCase().replace(/[\W_]/g, ''), n = plain(name);
  q = plain(q);
  const at = n.indexOf(q);
  if (at >= 0) return at + n.length / 100;
  let best = -1;
  for (let s = n.indexOf(q[0]); s >= 0; s = n.indexOf(q[0], s + 1)) {
    let i = s;
    for (let k = 1; k < q.length && i >= 0; k++) i = n.indexOf(q[k], i + 1);
    if (i < 0) break;
    const score = 100 + i - s + n.length / 100; // the tighter the letters, the better
    if (best < 0 || score < best) best = score;
  }
  return best;
}

if (typeof module !== 'undefined') module.exports = { mask, scan, highlight, instrPars, without, fuzzy };

// ---- page ----

if (typeof document !== 'undefined') (async () => {
  const $ = id => document.getElementById(id);
  const ta = $('src'), hl = $('hl'), nav = $('blocks'), info = $('info');
  const init = await (await fetch('api/init')).json();
  const kws = new Set(init.keywords), comps = new Set(Object.keys(init.comps)), compInfo = {};
  let doc = scan(''), docLen = 0, sel = 0, saved = init.saved, timer, entered = null;
  const fileName = init.name;

  $('logo').alt = init.flavour === 'mcxtrace' ? 'McXtrace' : 'McStas';
  $('file').textContent = fileName;
  const where = init.remote || init.file;
  $('file').title = where + '\n(click to copy)';
  $('file').addEventListener('click', async () => {
    await navigator.clipboard.writeText(where);
    $('file').textContent = 'copied';
    setTimeout(() => { $('file').textContent = fileName; }, 1000);
  });
  const order = ['local', 'sources', 'optics', 'samples', 'monitors', 'misc', 'contrib', 'union', 'sasmodels', 'astrox', 'obsolete'];
  ta.value = init.text;

  const post = (url, body) => fetch(url, { method: 'POST', headers: { 'X-McEdit': '1' }, body });

  function paint() {
    hl.innerHTML = highlight(bracketMarks(ta.value), kws, comps)
      .replace(/\uE000/g, '<span class="bm">').replace(/\uE001/g, '<span class="bx">').replace(/\uE002/g, '</span>');
    light();
    hl.scrollTop = ta.scrollTop; hl.scrollLeft = ta.scrollLeft;
    document.title = (ta.value === saved ? '' : '• ') + fileName + (init.flavour === 'mcxtrace' ? ' - mxedit-web' : ' - mcedit-web');
  }

  // height of a line as drawn: the browser rounds the one in the style, which adds up over many lines
  function lineHeight() {
    const p = hl.appendChild(document.createElement('div'));
    p.style.position = 'absolute';
    p.textContent = '\n'.repeat(100);
    const h = p.getBoundingClientRect().height / 100;
    p.remove();
    return h;
  }

  // tint the lines of the selected component; text typed since the last scan moves its end
  function light() {
    const b = doc.blocks[sel];
    if (!b) return;
    const d = ta.value.length - docLen, c = ta.selectionStart, from = b.start + (c - d < b.start ? d : 0);
    const text = uncomment(ta.value).slice(0, b.end + (c - d <= b.end ? d : 0)).trimEnd();
    const lh = lineHeight(), line = i => text.slice(0, i).split('\n').length - 1;
    const el = hl.appendChild(document.createElement('div'));
    el.id = 'lit';
    el.style.top = parseFloat(getComputedStyle(ta).paddingTop) + line(from) * lh + 'px';
    el.style.height = (line(text.length) - line(from) + 1) * lh + 'px';
    el.style.width = hl.scrollWidth + 'px';
  }

  // rescan after a change; typing: from a field, which is then left alone
  function refresh(typing) {
    post('api/text', ta.value); // what the diagram draws
    const next = scan(ta.value);
    docLen = ta.value.length;
    // a half-typed value, as an open bracket, can hide components: keep the list until it is complete
    if (typing && next.blocks.length !== doc.blocks.length) return paint();
    doc = next;
    sel = Math.min(sel, Math.max(doc.blocks.length - 1, 0));
    paint();
    renderBlocks();
    if (!typing) renderInfo();
  }

  // rewrite src[s..e), to be followed by refresh()
  const edit = (s, e, text) => ta.setRangeText(text, s, e);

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
      html += `<div class="${cls}" draggable="true" data-i="${i}"><button class="del" title="Remove ${esc(b.name)}" aria-label="Remove ${esc(b.name)}">✕</button>${badges}<div class="type">${esc(b.copy ? `COPY(${b.copy})` : b.type)}</div>${esc(b.name)}</div>`;
    });
    nav.innerHTML = html;
  }

  function select(i, scroll) {
    sel = i;
    renderBlocks();
    renderInfo();
    if (scroll && doc.blocks[i]) {
      const line = ta.value.slice(0, doc.blocks[i].start).split('\n').length - 1;
      ta.scrollTop = line * lineHeight() - 40;
    }
    paint();
  }

  async function renderInfo() {
    entered = null;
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
    $('reflist').innerHTML = ['PREVIOUS', 'ABSOLUTE', ...doc.blocks.slice(0, sel).map(c => c.name).filter(n => /^\w+$/.test(n))].map(n => `<option value="${esc(n)}">`).join('');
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
    if (b.bare) return one && edit(b.close + 1, b.close + 1, `(${one})`);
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
    if (want !== own) { setClause(b.group, b.groupAt, '\n', want && `GROUP ${want}`); refresh(); }
  }

  // a new component after the last one
  function add(type) {
    const bs = doc.blocks, names = new Set(bs.map(b => b.name)), base = type.toLowerCase();
    let name = base, k = 1;
    while (names.has(name)) name = `${base}_${k++}`;
    const last = bs[bs.length - 1];
    const at = last ? last.start + ta.value.slice(last.start, last.end).trimEnd().length : doc.traceStart;
    sel = bs.length;
    edit(at, at, `\n\nCOMPONENT ${name} = ${type}()\nAT (0, 0, 0) RELATIVE PREVIOUS`);
    refresh();
    select(sel, true);
    nav.querySelector('.sel').scrollIntoView({ block: 'nearest' });
  }

  function remove(i) {
    const b = doc.blocks[i];
    const users = doc.blocks.filter((c, k) => k !== i && [c.at && c.at.ref, c.rot && c.rot.ref, c.copy]
      .some(r => r === b.name || (k === i + 1 && /^PREVIOUS$/i.test(r || '')))).map(c => c.name);
    if (!confirm(`Remove ${b.name}?` + (users.length ? `\n\nPlaced relative to it or copied from it: ${users.join(', ')}` : ''))) return;
    ta.value = without(ta.value, b);
    if (sel > i) sel--;
    refresh();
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
    const cs = getComputedStyle(ta), lh = lineHeight(), before = ta.value.slice(0, c);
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
  nav.addEventListener('click', e => {
    const b = e.target.closest('.block');
    if (b) e.target.closest('.del') ? remove(+b.dataset.i) : select(+b.dataset.i, true);
  });
  nav.addEventListener('dragstart', e => e.dataTransfer.setData('text/plain', e.target.dataset.i));
  nav.addEventListener('dragover', e => e.preventDefault());
  nav.addEventListener('drop', e => {
    e.preventDefault();
    const from = +e.dataTransfer.getData('text/plain'), t = e.target.closest('.block');
    if (!t) return move(from, doc.blocks.length);
    const r = t.getBoundingClientRect();
    move(from, +t.dataset.i + (e.clientY > r.top + r.height / 2 ? 1 : 0));
  });

  // add a component: the library by category, or the best matches of the search
  const found = $('found'), addBox = $('add');
  let pickAt = 0;
  function search() {
    const q = addBox.value.replace(/[\W_]/g, ''), rank = {};
    for (const c of comps) rank[c] = q ? fuzzy(q, c) : order.indexOf(init.comps[c]) + 1 || order.length + 1;
    const hits = [...comps].filter(c => rank[c] >= 0).sort((a, b) => rank[a] - rank[b] || a.localeCompare(b));
    found.innerHTML = hits.map(c => `<li data-c="${esc(c)}"><small>${esc(init.comps[c])}</small>${esc(c)}</li>`).join('') || '<li>no match</li>';
    found.hidden = false;
    mark(0);
  }
  function mark(i) {
    pickAt = (i + found.children.length) % found.children.length;
    [...found.children].forEach((li, k) => li.classList.toggle('on', k === pickAt));
    found.children[pickAt].scrollIntoView({ block: 'nearest' });
  }
  function addPicked(li) {
    if (!li || !li.dataset.c) return;
    addBox.value = ''; found.hidden = true;
    add(li.dataset.c);
  }
  addBox.addEventListener('focus', search);
  addBox.addEventListener('input', search);
  addBox.addEventListener('blur', () => { found.hidden = true; });
  addBox.addEventListener('keydown', e => {
    if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); if (found.hidden) search(); else mark(pickAt + (e.key === 'ArrowDown' ? 1 : -1)); }
    else if (e.key === 'Enter' && !found.hidden) { addPicked(found.children[pickAt]); addBox.blur(); }
    else if (e.key === 'Escape') { addBox.value = ''; addBox.blur(); }
  });
  found.addEventListener('mousedown', e => { e.preventDefault(); const li = e.target.closest('li'); if (li) { addPicked(li); addBox.blur(); } });

  // drag bars: width of the block pane, height of the component pane
  function bar(id, size) {
    $(id).addEventListener('pointerdown', e => $(id).setPointerCapture(e.pointerId));
    $(id).addEventListener('pointermove', e => { if ($(id).hasPointerCapture(e.pointerId)) size(e); });
  }
  const within = (v, max) => Math.min(Math.max(v, 80), max - 80) + 'px';
  bar('sidebar', e => document.body.style.setProperty('--left', within(e.clientX, innerWidth)));
  bar('belowbar', e => $('right').style.setProperty('--below', within(innerHeight - e.clientY, $('right').clientHeight)));

  // component pane
  // each key rewrites the code as it was when the field was entered, so half-typed values do no harm
  info.addEventListener('input', ({ target: el }) => {
    if (!el.dataset.k) return;
    clearTimeout(timer);
    if (!entered || entered.el !== el) entered = { el, text: ta.value, doc: scan(ta.value) };
    edit(0, ta.value.length, entered.text);
    doc = entered.doc;
    applyField(el.dataset.k, el);
    refresh(true);
  });
  info.addEventListener('change', ({ target: el }) => {
    if (el.dataset.k === '@name' && !el.value.trim()) el.value = doc.blocks[sel].name; // can not be empty
    if (!entered || doc !== entered.doc) return;
    edit(0, ta.value.length, entered.text); // left half-typed, which would hide components
    refresh(true);
    alert(`Not written to the code, a bracket or quote is missing: ${el.value}`);
  });

  // ---- save / export: the server writes the file ----
  const failed = async r => { alert((await r.json()).error); return false; };
  // write to a chosen path, asking before a file is replaced; true when written
  async function write(url, path, text) {
    let r = await post(`${url}?to=${encodeURIComponent(path)}`, text);
    if (r.status === 409) {
      if (!confirm(`${(await r.json()).exists} exists. Replace it?`)) return false;
      r = await post(`${url}?replace=1&to=${encodeURIComponent(path)}`, text);
    }
    return r.ok || failed(r);
  }
  let onPath;
  function choose(title, ok, path, done) {
    $('filetitle').textContent = title;
    $('fileok').textContent = ok;
    $('path').value = path;
    onPath = done;
    $('filedlg').showModal();
    listFolder();
  }
  const split = path => { const i = Math.max(path.lastIndexOf('/'), path.lastIndexOf('\\')) + 1; return [path.slice(0, i), path.slice(i)]; };
  async function listFolder() {
    const r = await post('api/ls', $('path').value);
    if (!r.ok) { $('ls').innerHTML = '<li>no such folder</li>'; return; }
    const j = await r.json();
    $('ls').innerHTML = ['..', ...j.dirs].map(d => `<li data-d="${esc(j.dir + d)}/">📁 ${esc(d)}</li>`).join('') +
      j.files.map(f => `<li data-f="${esc(j.dir + f)}">${esc(f)}</li>`).join('');
    return j.dir;
  }
  $('path').addEventListener('input', listFolder);
  $('ls').addEventListener('click', async e => {
    const li = e.target.closest('li');
    if (li && li.dataset.f) $('path').value = li.dataset.f;
    if (!li || !li.dataset.d) return;
    const name = split($('path').value)[1];
    $('path').value = li.dataset.d;
    const dir = await listFolder(); // without the ..
    $('path').value = (dir || li.dataset.d) + name;
  });
  $('filedlg').addEventListener('submit', async e => {
    e.preventDefault();
    if (await onPath($('path').value)) $('filedlg').close();
  });
  for (const b of document.querySelectorAll('dialog .close')) b.addEventListener('click', () => b.closest('dialog').close());

  function saveAs() {
    choose('Save instrument as', 'Save', init.file, async path => {
      if (!await write('api/save', path, ta.value)) return false;
      location.reload(); // the new file, with the local components of its folder
      return true;
    });
  }
  $('open').addEventListener('click', () => choose('Open an instrument, or name a new one', 'Open', split(init.file)[0], async path => {
    const r = await post('api/open', path);
    return r.ok || failed(r);
  }));
  async function save() {
    if (init.remote) return saveAs();
    const text = ta.value, r = await post('api/save', text);
    if (!r.ok) return failed(r);
    saved = text;
    paint();
  }
  $('save').addEventListener('click', save);
  $('saveas').addEventListener('click', saveAs);
  $('export').addEventListener('click', () => choose('Export McStasScript as', 'Export', init.file.replace(/\.instr$/, '') + '.py',
    path => write('api/export', path, ta.value)));
  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key === 's') { e.preventDefault(); save(); }
  });
  $('mcdoc').addEventListener('click', () => post('api/mcdoc', ''));
  // the tools run the saved file: false when it is not saved
  async function saveFirst() {
    if (ta.value === saved) return true;
    if (!confirm('Save the instrument first?')) return false;
    await save();
    return ta.value === saved; // a failed save is already reported
  }
  $('jupylab').addEventListener('click', async () => {
    if (!await saveFirst()) return;
    const r = await post('api/jupylab', '');
    if (!r.ok) failed(r);
  });

  // ---- run dialogue: parameters and settings for mcrun, then what to do with the result ----
  const mcrun = init.flavour === 'mcxtrace' ? 'mxrun' : 'mcrun';
  const settings = [ // option, label, input attributes, help
    ['-n', 'ncount', 'type="number" min="1" step="any" value="1e6" required', 'Number of rays'],
    ['--mpi', 'MPI processes', 'value="auto"', 'A number, "auto" for one per core, empty for no MPI'],
    ['-s', 'seed', 'type="number" placeholder="random"', 'Random seed, not 0'],
    ['-N', 'scan points', 'placeholder="no scan"', 'Steps of a scan: give the scanned parameters above as min,max'],
    ['-d', 'output folder', 'placeholder="name and time"', 'New folder for the results, in the folder of the instrument'],
    ['--format', 'format', ['McCode', 'NeXus'], 'Format of the data files'],
    init.flavour === 'mcstas' && ['-g', 'gravitation', 'type="checkbox"', 'Gravitation for all trajectories'],
    ['--openacc', 'OpenACC', 'type="checkbox"', 'Parallelise with OpenACC, for GPUs'],
    ['-c', 'force compile', 'type="checkbox"', 'Compile also when the instrument has not changed'],
    ['', 'other options', '', `Further ${mcrun} options, as on the command line`],
  ].filter(Boolean);
  let result = null; // { dir, pars } of the last run
  $('runopen').addEventListener('click', () => {
    const old = {}; // what was filled in last time
    for (const f of $('runfields').querySelectorAll('[data-k]')) old[f.dataset.k] = f.type === 'checkbox' ? f.checked : f.value;
    const row = (k, label, help, attrs) => `<label title="${esc(help)}">${label}` + (Array.isArray(attrs)
      ? `<select data-k="${k}">${attrs.map(o => `<option>${o}</option>`).join('')}</select>`
      : `<input data-k="${esc(k)}" ${attrs}>`) + '</label>';
    const pars = instrPars(ta.value);
    $('runtitle').textContent = `Run ${fileName} with ${mcrun}`;
    $('runfields').innerHTML = (pars.length ? '<h4>Instrument parameters</h4>' : '') +
      pars.map(p => row('=' + p.name, esc(p.name + (p.unit ? ` [${p.unit}]` : '')), p.doc,
        p.def === null ? 'required' : `placeholder="${esc(p.def)}"`)).join('') +
      '<h4>Settings</h4>' + settings.map(([k, label, attrs, help]) => row(k, label, help, attrs)).join('');
    for (const f of $('runfields').querySelectorAll('[data-k]'))
      if (f.dataset.k in old) f.type === 'checkbox' ? f.checked = old[f.dataset.k] : f.value = old[f.dataset.k];
    $('rundlg').showModal();
  });
  const log = t => { $('runlog').textContent = t; $('runlog').hidden = false; $('runlog').scrollTop = $('runlog').scrollHeight; };
  function results() { // what can be shown now
    const no = $('run').disabled ? 'Available after the run' : result ? '' : 'Available after a run';
    const no3d = no || (result.scan ? 'Not available for a scan' : '');
    $('plot').disabled = no; $('display').disabled = no3d;
    $('plot').title = no || 'Monitors of this run in a new browser tab';
    $('display').title = no3d || 'The instrument in 3D with rays and the monitors of this run, in a new browser tab';
  }
  results();
  function busy(on) {
    $('run').disabled = on; $('stop').hidden = !on;
    results();
    $('runopen').textContent = on ? 'running…' : 'Run…';
  }
  $('rundlg').addEventListener('submit', async e => {
    e.preventDefault();
    if (!await saveFirst()) return;
    const args = [], pars = [];
    let dir = '';
    for (const f of $('runfields').querySelectorAll('[data-k]')) {
      const k = f.dataset.k, v = f.value.trim();
      if (f.type === 'checkbox') { if (f.checked) args.push(k); }
      else if (k === '-d') dir = v;
      else if (!v) continue;
      else if (k[0] === '=') pars.push(`${k.slice(1)}=${v}`);
      else if (!k) args.push(...(v.match(/(?:[^\s"]|"[^"]*")+/g) || []).map(o => o.replace(/"/g, '')));
      else if (k[1] === '-') args.push(`${k}=${v}`);
      else args.push(k, v);
    }
    const t = new Date(), two = n => String(n).padStart(2, '0');
    dir = dir || `${fileName.replace(/\.instr$/, '')}_${t.getFullYear()}${two(t.getMonth() + 1)}${two(t.getDate())}_${two(t.getHours())}${two(t.getMinutes())}${two(t.getSeconds())}`;
    args.push('-d', dir, ...pars);
    result = null;
    busy(true);
    const command = `${mcrun} ${fileName} -y ${args.map(a => /[\s"]/.test(a) ? `"${a}"` : a).join(' ')}\n\n`;
    log(command + 'running …');
    try {
      const r = await post('api/mcrun', JSON.stringify(args)), j = await r.json();
      if (r.ok) result = { dir, pars, scan: args.includes('-N') };
      log(command + (r.ok ? `${j.out}\n\nResults in ${dir}` : j.error));
    } finally { busy(false); }
  });
  $('stop').addEventListener('click', () => post('api/stop', ''));
  for (const id of ['plot', 'display']) $(id).addEventListener('click', async () => {
    $(id).disabled = true;
    try {
      const r = await post('api/' + id, JSON.stringify(result));
      if (!r.ok) failed(r);
    } finally { results(); }
  });

  if (init.flavour === 'mcxtrace') $('webgl').textContent = 'mxdisplay-webgl-classic';
  $('webgl').addEventListener('click', async e => {
    e.preventDefault();
    const label = $('views').querySelector('summary');
    if (label.textContent !== 'Views' || !await saveFirst()) return;
    label.textContent = 'compiling…';
    try {
      const r = await post('api/display', JSON.stringify({ dir: '', pars: [] }));
      if (!r.ok) failed(r);
    } finally { label.textContent = 'Views'; }
  });

  // send text typed within the rescan delay before the diagram opens its tab
  $('views').addEventListener('pointerdown', () => post('api/text', ta.value));
  document.addEventListener('click', e => { if (!e.target.closest('summary')) $('views').open = false; });

  refresh();
})();
