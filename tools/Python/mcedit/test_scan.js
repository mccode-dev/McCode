// Self-check of the mcedit scanner: node test_scan.js
const assert = require('assert');
const { scan, instrPars, without, fuzzy } = require('./app.js');

const src = `DEFINE INSTRUMENT t(L=1)
INITIALIZE %{ COMPONENT fake = X() AT (0,0,0) ABSOLUTE %}
TRACE
COMPONENT origin = Progress_bar()
AT (0, 0, 0) RELATIVE ABSOLUTE
// a comment with COMPONENT nope = Y()
SPLIT 10 COMPONENT s = Sample(radius=0.01, file="a,b(.dat")
WHEN (L > 0) AT (0, 0, f(L, 2)) RELATIVE PREVIOUS(1)
ROTATED (0, 90, 0) RELATIVE origin
GROUP g1
EXTEND %{ if (SCATTERED) ABSORB; %}
REMOVABLE COMPONENT c = COPY(s)(radius=0.02)
at (0, 0, 1) relative s GROUP g1
JUMP s WHEN (1)
FINALLY %{ %}
END
`;
const b = scan(src).blocks;
assert.deepStrictEqual(b.map(x => x.name), ['origin', 's', 'c']);
assert.strictEqual(b[0].at.ref, 'ABSOLUTE');
assert.strictEqual(b[1].split, '10');
assert.deepStrictEqual(b[1].params, [['radius', '0.01'], ['file', '"a,b(.dat"']]);
assert.strictEqual(b[1].when.expr, 'L > 0');
assert.strictEqual(b[1].at.vec, '0, 0, f(L, 2)');
assert.strictEqual(b[1].at.ref, 'PREVIOUS(1)');
assert.deepStrictEqual([b[1].rot.vec, b[1].rot.ref], ['0, 90, 0', 'origin']);
assert.strictEqual(b[1].group.name, 'g1');
assert.strictEqual(b[1].extend.code, ' if (SCATTERED) ABSORB; ');
assert.strictEqual(b[0].extend, null);
assert.strictEqual(b[2].removable, true);
assert.strictEqual(b[2].at.ref, 's'); // keywords are case-insensitive
assert.strictEqual(b[2].type, 'Sample');
assert.strictEqual(b[2].when, null);
assert.strictEqual(b[2].group.name, 'g1');
assert.strictEqual(b[2].extend, null); // JUMP follows, no EXTEND
assert.strictEqual(src.slice(b[2].end).trimStart().slice(0, 7), 'FINALLY');

assert.deepStrictEqual(instrPars('/* %P\n * E0: [meV] energy, see docs\n */\nDEFINE INSTRUMENT t(double E0=5, // a, b\n string f="a,b", L/"m"=f(1,2), char *s, int n)').map(p => [p.name, p.unit, p.def, p.doc]),
  [['E0', '', '5', '[meV] energy, see docs'], ['f', '', '"a,b"', ''], ['L', 'm', 'f(1,2)', ''], ['s', '', null, ''], ['n', '', null, '']]);
assert.deepStrictEqual(instrPars('DEFINE INSTRUMENT t()'), []);

// COPY without a parameter list, and as the name
const cp = scan('TRACE COMPONENT a = Arm() AT (0,0,0) ABSOLUTE\nCOMPONENT b = COPY(a)\nAT (0,0,1) RELATIVE a\n' +
  'COMPONENT COPY(a) = COPY(PREVIOUS(2)) WHEN (1) AT (0,0,2) RELATIVE a\nCOMPONENT COPY = COPY(b)(x=1) AT (0,0,3) RELATIVE a\nEND').blocks;
assert.deepStrictEqual(cp.map(x => [x.name, x.copy, x.type, x.bare, x.params.length, x.at.vec]),
  [['a', null, 'Arm', false, 0, '0,0,0'], ['b', 'a', 'Arm', true, 0, '0,0,1'],
   ['COPY(a)', 'PREVIOUS(2)', 'Arm', true, 0, '0,0,2'], ['COPY', 'b', 'Arm', false, 1, '0,0,3']]);
assert.strictEqual(cp[2].when.expr, '1');

// removing a component keeps the comment on the next one, and takes its own EXTEND
const gone = scan(without(src, b[0])).blocks;
assert.deepStrictEqual(gone.map(x => x.name), ['s', 'c']);
assert.ok(without(src, b[0]).includes('TRACE\n// a comment with COMPONENT nope'));
assert.ok(!without(src, b[1]).includes('EXTEND'));

const best = q => ['Monitor_nD', 'PSD_monitor', 'PSDlin_monitor', 'Source_simple', 'Slit'].filter(c => fuzzy(q, c) >= 0)
  .sort((x, y) => fuzzy(q, x) - fuzzy(q, y));
assert.strictEqual(best('psdmon')[0], 'PSD_monitor');
assert.strictEqual(best('srcsim')[0], 'Source_simple');
assert.deepStrictEqual(best('xyz'), []);
console.log('scan ok');
