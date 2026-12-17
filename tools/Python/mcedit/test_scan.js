// Self-check of the mcedit scanner: node test_scan.js
const assert = require('assert');
const { scan } = require('./app.js');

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
console.log('scan ok');
