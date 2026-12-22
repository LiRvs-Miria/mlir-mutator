# Arith law-walk strategy

Design of the `mutator-arith-law-walk` pass: a seeded, sound,
deterministic law-walk strategy over `arith` integer ops.

Status: proposal (2026-12-22).
Vocabulary: contract, strategy-mechanics and law-walk terms are defined
in `../../concepts.md` and used here as defined there.
Provenance: the method and the 18-law instance below were validated in
a standalone prototype (`mlir-mutator-lab`, Haskell: 18 laws, single-
and multi-step walks, a Z/2^n evaluator; 71 assertions and 5 QuickCheck
properties). Reading the prototype is optional; this document stands
on its own.

## 1. What the pass does

The pass runs a law walk over the input module: it collects the
in-scope ops with one deterministic `walk`, draws an op and then a law
under the seed, applies the application behind the restore guard, and
repeats until the step budget is exhausted or no op is in scope. With
the default `max-steps=1`, one run commits at most one edit — the same
shape as the other strategies.

## 2. Contract

Determinism and legality follow the mutation contract as defined in
`../../concepts.md`. Soundness is checked offline: the pass itself does no
evaluation; gtests apply each law to hand-built IR and assert value
preservation with the Z/2^n evaluator.

## 3. Design decisions

| Decision | Choice | Rationale |
|---|---|---|
| Term representation | the real op tree itself | no intermediate typed IR; width rules come from op semantics |
| Operand equality | MLIR `Value` equality | real SSA allows multi-use; cancel-type laws match the same `Value` directly |
| Candidate collection | `ModuleOp::walk`, pre-order | walk order fixes op order — the determinism premise; ops are re-collected each step because `replaceOp` erases ops |
| Selection | two-stage draw from the seeded RNG: an op uniformly, then a law uniformly from the laws that op admits | uniform at the op level: ops admitting more laws do not get extra weight |
| Guard | patterns are legal by construction; `numRestores` stays 0 | the statistic remains as tripwire |
| Rewriting | per-law `RewritePattern` applied by the seeded driver through a `PatternRewriter` | conventional law units; the MLIR canonicalizer itself is still not reused (see non-goals) |

## 4. Scope gates

A candidate enters the pool only if all hold:

- the op is one of `arith.addi`, `arith.subi`, `arith.muli`,
  `arith.extsi`, `arith.trunci`;
- the result type is a **scalar** integer type (vector forms are a
  follow-up; they would keep this design's evaluator scalar-only
  anyway);
- the op carries **no `overflow` flags** (`nsw`/`nuw`): laws are sound
  under wraparound only, flagged ops have different semantics. A later
  revision may instead drop flags while rewriting.

## 5. Law table

18 laws. `a`, `b`, `x`, `y` are `Value`s; `c` is an `IntegerAttr`
constant; "same `Value`" is MLIR value equality. The precedent column
cites the upstream fold/canonicalization that mirrors each law — read
for confidence, not reused (see non-goals). "Shrinks" marks a
shrinking application (`../../concepts.md`).

| Law | Matcher | Rewriter | Precedent | Shrinks |
|---|---|---|---|---|
| add-zero | `addi(x, c=0)` | `x` | `AddIOp::fold` | yes |
| sub-self | `subi(x, x)` (same `Value`) | constant 0 | `SubIOp::fold` | yes |
| sub-zero | `subi(x, c=0)` | `x` | `SubIOp::fold` | yes |
| mul-one | `muli(x, c=1)` | `x` | `MulIOp::fold` | yes |
| mul-zero | `muli(x, c=0)` | constant 0 | `MulIOp::fold` | yes |
| add-comm | `addi(a, b)` | `addi(b, a)` | `Commutative` trait | no |
| mul-comm | `muli(a, b)` | `muli(b, a)` | `Commutative` trait | no |
| add-sub-cancel-l | `addi(subi(a, b), b)` (same `Value` `b`) | `a` | `AddIOp::fold` | yes |
| add-sub-cancel-r | `addi(b, subi(a, b))` | `a` | `AddIOp::fold` | yes |
| sub-add-cancel-l | `subi(addi(a, b), b)` | `a` | `SubIOp::fold` | yes |
| sub-add-cancel-r | `subi(addi(a, b), a)` | `b` | `SubIOp::fold` | yes |
| sub-sub-cancel | `subi(a, subi(a, b))` | `b` | `SubIOp::fold` | yes |
| add-mul-neg-r | `addi(x, muli(c=-1, y))` | `subi(x, y)` | `AddIMulNegativeOneRhs` | yes |
| add-mul-neg-l | `addi(muli(c=-1, y), x)` | `subi(x, y)` | `AddIMulNegativeOneLhs` | yes |
| mul-const-merge | `muli(muli(x, c1), c2)` | `muli(x, c1*c2)` (APInt wraparound) | `MulIMulIConstant` | yes |
| trunc-trunc | `trunci(trunci(x))` | `trunci(x)` down to the final width | `TruncIOp::fold` | yes |
| ext-ext | `extsi(extsi(x))` | `extsi(x)` up to the final width | pure algebra | yes |
| trunc-of-ext | `trunci(extsi(x))`, `bits(dst) <= bits(src)` | `trunci(x)`; if widths equal, `x` | `TruncIOp::fold` / `TruncIExtSIToExtSI` dual | yes |

Implementation form: one file, `lib/Strategies/LawWalk/ArithLawWalk.cpp`;
each law is a conventional `RewritePattern` (`matchAndRewrite`), with a
static predicate serving the seeded sampler — the driver applies them
one at a time and never invokes the greedy canonicalizer (§8). Laws
are grouped by their root op kind, so `Laws(op)` is a registry lookup
plus an instance-level predicate filter. No changes under
`include/mlir/`, no new dialect.

## 6. Pass interface

```tablegen
def MutatorArithLawWalkPass : Pass<"mutator-arith-law-walk", "ModuleOp"> {
  let summary = "Apply seeded arith law rewrites (law-walk strategy)";
  let statistics =
      [Statistic<"numAttempts", "num-attempts", "Number of law applications tried">,
       Statistic<"numHits", "num-hits", "Number of successful law applications">,
       Statistic<"numRestores", "num-restores",
                 "Number of applications reverted">];
  let options = [
    Option<"rngSeed", "rng-seed", "unsigned", /*default*/ "0",
           "Seed for the mutation RNG">,
    Option<"maxSteps", "max-steps", "unsigned", /*default*/ "1",
           "Maximum law applications per run">,
  ];
}
```

Statistics and options follow the existing `Passes.td` conventions.
Per step:

1. **Collect** — deterministic `ModuleOp::walk` gathering the in-scope
   ops that admit at least one law, together with their admitted law
   sets. Collected freshly each step (§3): a rewrite erases the op it
   replaces, so stale entries would dangle.
2. **Draw** — two-stage sampling over the dependent pair space
   `(op, law)`: one op drawn uniformly from the pool, then one law
   drawn uniformly from the laws that op admits.
3. **Rewrite** — the drawn pattern's `matchAndRewrite` applies against
   a `PatternRewriter`, re-checking its predicate so IR is modified if
   and only if it returns success. Laws are legal by construction;
   `numRestores` stays 0 and remains the tripwire.
4. **Count and continue** — `numAttempts++`/`numHits++`; loop until
   `max-steps` applications or an empty pool.

## 7. Verification obligations

- **lit** (`test/Mutator/arith-law-*.mlir`) — one single-candidate
  fixture per law (18 total; no seed dependence), driven with
  `RUN: mutator-opt --pass-pipeline
  'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s`;
  one multi-candidate determinism case running the same command twice
  into `%t.a`/`%t.b` and diffing (the `mutate-transform.mlir` pattern);
  a statistics smoke case (`num-attempts >= num-hits`,
  `num-restores == 0`, `REQUIRES: statistics`, like
  `mutate-stats.mlir`).
- **gtest** (`unittests/ArithLawWalkTest.cpp`, linked into the existing
  `MutatorTests` target) — hand-built IR covering every law's hit
  shape; the Z/2^n evaluator asserts each application is
  value-preserving; round-trip parse and verify on outputs.

## 8. Codebase integration

| What | Where |
|---|---|
| Pass declaration | `include/Strategies/Passes.td` (new `MutatorArithLawWalkPass`) |
| Pass implementation | `lib/Strategies/LawWalk/ArithLawWalk.cpp` (new; the `LawWalk/` directory hosts the engine loop and per-dialect law tables) |
| Build wiring | `lib/Strategies/CMakeLists.txt` (`target_sources(MutatorCore ...)`) |
| CLI registration | `tools/mutator-opt/mutator-opt.cpp` (`registerMutatorArithLawWalkPass()` beside the existing two) |
| `--mutate` adapter | `include/Strategies/Pipelines.h`, `lib/Strategies/Pipelines.cpp`: options struct plus an enable flag, **default off** — the adapter keeps its current behavior; the pass runs standalone via `-p`/`--pass-pipeline` through `MlirOptMain` |
| lit fixtures | `test/Mutator/arith-law-*.mlir` |
| gtest | `unittests/ArithLawWalkTest.cpp` + `unittests/CMakeLists.txt` |

## 9. Non-goals

- No reuse of the MLIR canonicalizer (`applyPatternsGreedily`): no
  seed control, and its rewrite set is a superset of ours — both break
  determinism. The precedents in §5 are cited as soundness evidence
  only.
- No cross-language trace equality with the prototype (different PRNG,
  different candidate order). What must agree is the mutation
  contract; the offline evaluator spot-check is the reconciliation.
- No FuzzerAdapter / seed dialect / population integration. The
  `--mutate` pipeline stays untouched (flag defaults off).
- No `nsw`/`nuw` ops (skipped, §4); no vector forms; no other
  dialects.

## 10. Open questions

- Fixture shapes mirror the prototype's tree-shaped inputs so the two
  sides stay cross-readable, but pass behavior is `Value` equality: on
  real SSA (multi-use operands) the cancel laws hit strictly more
  often than in the prototype.
- When vector forms arrive, the width gates of trunc-of-ext become
  per-element gates on the vector type — no matcher restructuring
  expected.
- Dropping `overflow` flags while rewriting (instead of skipping
  flagged ops) is the designated follow-up; it widens the candidate
  pool without adding laws.
