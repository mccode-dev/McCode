# FUNNEL: exact SPLIT N and atomic compaction

## Status

Proposed

## Context

At a SPLIT, FUNNEL filled its ray buffer with copies of the live rays instead of
making `SPLIT N` copies. The number of copies depended on the buffer size and the
absorbed fraction, so FUNNEL gave other statistics than the default loop, and the
reported errors underestimated the real scatter.

The compaction at a SPLIT, `sort_absorb_last()`, used 1024 threads, each
working through about 1000 rays one at a time. On GH200 it took about 90 % of
FUNNEL's time on BNL_H8 and 80 % on PSI_DMC.

Both were measured in
[Helmholtz2025/report-2026](https://github.com/mccode-dev/Helmholtz2025/tree/main/report-2026)
(step 0, modes c to g).

## Decision

At each SPLIT, the generated `raytrace_all_funnel()`:
- compacts the live rays into a buffer of that SPLIT (`funnel_compact()`, one
  thread per ray, `acc atomic capture`);
- evaluates the SPLIT expression once per ray, as in the default loop, at the end
  of the kernel before the SPLIT, and keeps it in the ray (`_split`);
- runs the rest of the instrument in rounds, each with as many copies as fit
  in the ray buffer (`funnel_split_expand()`), until all N copies of every ray
  are traced.

Copies have weight `p/N`. Copy 0 keeps its random state; copy j > 0 is reseeded
from that state and j. A ray's copies are therefore independent of the buffer
size and of the order that atomic compaction leaves.

Each FUNNEL kernel holds its ray in a thread-local copy, as the default loop
does, and writes it back to the buffer at the end. Before, every access went
through the buffer in global memory.

`-DFUNNEL_KBREAK=N` starts a new kernel after every N-th GPU component. It is
off by default.

`sort_absorb_last()` and `sort_absorb_last_serial()` are removed.

## Consequences

- FUNNEL gives the default loop's statistics with SPLIT. **Numerical change:**
  FUNNEL results for instruments with SPLIT, GROUP or JUMP change. Without any
  of these they are unchanged.
- GROUP in FUNNEL now follows the default loop: rays that skip a member still
  get its coordinate transform, and rays that a member did not scatter are
  restored. Before, both were missing and results could be wrong (RTP_DIF 3.9×
  too high).
- SPLIT on the first component is still not handled in FUNNEL.
- Memory: one ray buffer per SPLIT, of `--gpu_innerloop` rays, instead of one
  compaction buffer.
- JUMP works in FUNNEL, as in the default loop; before, it was ignored with a
  warning. Components that a JUMP back can reach are in a `do ... while` loop
  inside the kernel. A JUMP back over a SPLIT, or between CPU and GPU, gives an
  `#error`.
- mccode-antlr is affected: its `translators/c_raytrace.py` generates FUNNEL
  code that calls `sort_absorb_last()`. Issue:
  [mccode-antlr#438](https://github.com/mccode-dev/mccode-antlr/issues/438),
  port: [mccode-antlr#439](https://github.com/mccode-dev/mccode-antlr/pull/439)
  (draft, gated on the McCode release that ships this change).

## Behaviour

Checked on macOS arm64 CPU (`-DFUNNEL -DCPUFUNNEL`), seed 1000: BNL_H8, PSI_DMC,
Test_SX and ILL_H22 give results identical to the step-0 prototype, with and
without `-DFUNNEL_KBREAK=1`. The prototype agreed with the default loop over
seed scans (BNL_H8 64 seeds +0.75σ, PSI_DMC 16 seeds −0.3σ) and on GH200 (event
counts to four digits, intensities within 1.2σ). There, with atomic compaction,
FUNNEL was 6.8× faster than the default loop on BNL_H8 and 2.7× on PSI_DMC, for
the same statistics. The thread-local copy gave identical results there and
raised this to 8.9× and 3.05×; it was nowhere slower.

Not yet run on GPU from this branch.
