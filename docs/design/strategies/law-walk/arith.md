# Arith law-walk strategy

Design of the `arith-law-walk-convert` pass: a seeded, sound,
deterministic law-walk strategy over `arith` integer ops.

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
| Rewriting | per-law `OpRewritePattern` applied one drawn law at a time via `PatternRewriter` | conventional law units with MLIR pattern matching/notifications; the MLIR greedy driver/canonicalizer is not reused (see non-goals) |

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
def ArithLawWalkConvertPass : Pass<"arith-law-walk-convert", "::mlir::ModuleOp"> {
  let summary = "Apply seeded arith law rewrites (law-walk strategy)";
  let statistics =
      [Statistic<"numAttempts", "num-attempts",
                 "Number of law applications tried">,
       Statistic<"numHits", "num-hits",
                 "Number of successful law applications">,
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

Statistics and options follow `include/Passes/Passes.td` conventions.
The 18 laws live in a shared `ArithLawTable` (`lib/Passes/ArithLaws.cpp`,
each an `OpRewritePattern` whose `debugName` identifies it and whose
`matches` predicate drives pool admission); selection itself is driven by
the pass's seeded loop. Per step:

1. **Collect** — deterministic pre-order `ModuleOp::walk` gathering the
   in-scope ops with the subset of laws from `ArithLawTable`
   whose `matches(op)` predicate holds. Collected freshly each step
   (§3): a rewrite erases or replaces ops, so stale entries would
   dangle.
2. **Draw** — two-stage sampling over the dependent pair space
   `(op, law)`: one op drawn uniformly from the pool, then one law
   uniformly from the laws admitted by that op.
3. **Rewrite** — `ArithLawTable::apply` calls the drawn pattern's
   `matchAndRewrite` with a `PatternRewriter` on the drawn op only,
   so IR is modified if and only if that law matches and rewrites it.
   Laws are legal by construction; `numRestores` stays 0 and remains
   the tripwire (incremented only if `matchAndRewrite` unexpectedly
   returns failure).
4. **Count and continue** — `numAttempts++` before each attempt, then
   `numHits++` on success (or `numRestores++` on failure); loop until
   `max-steps` applications or an empty pool (early return).

## 7. Verification obligations

- **lit** (planned `test/Mutator/arith-law-*.mlir`, not yet added) —
  single-candidate fixtures per law (no seed dependence), driven with
  `RUN: mutator-mlir-opt --pass-pipeline
  'builtin.module(arith-law-walk-convert{rng-seed=42})' %s | FileCheck %s`;
  a multi-candidate determinism case running the same command twice
  into `%t.a`/`%t.b` and diffing; a statistics smoke case checked with
  `--mutator-stats` (like `test/Mutator/mutate-stats.mlir`).
- **gtest** (`unittests/ArithLawWalkTest.cpp`, built into
  `MutatorTests`, present today) — hand-built IR covering the laws;
  the Z/2^n evaluator asserts value preservation; round-trip parse
  and verify on outputs; seeded determinism.

## 8. Codebase integration

| What | Where |
|---|---|
| Pass declaration | `include/Passes/Passes.td` (`ArithLawWalkConvertPass`, pass name `arith-law-walk-convert`, anchored on `::mlir::ModuleOp`) |
| Pass implementation | `lib/Passes/Conversion/ArithLawWalkConvert.cpp` (`ArithLawWalkConvertPass` driver); shared `OpRewritePattern` laws and `ArithLawTable` draw/apply helpers in `lib/Passes/ArithLaws.cpp` and `include/Passes/ArithLaws.h` (also used by `strategy.get_law`/`strategy.apply_law` execution in `lib/Passes/Lowering/MutateExecutePlan.cpp`) |
| Registration | generated `registerMutatorPasses()` (`namespace mlir::mutator`), called from `tools/mutator-mlir-opt/mutator-mlir-opt.cpp` |
| CLI invocation | `mutator-mlir-opt --pass-pipeline 'builtin.module(arith-law-walk-convert{rng-seed=...,max-steps=...})' %s` via `MlirOptMain` |
| Pipeline / plan binding | opt-in via `mutate-implement{strategy=arith-law-walk}` or `mutate-module{strategy=arith-law-walk ...}`; not in the default `mutate-module` (`strategy=bitflip`) — `mutate-implement` emits a top-level `mutate.apply_pass "arith-law-walk"` recipe plus `mutate.check_mutated` on the entry; `mutate-recipe-convert` unrolls it into plan `max_steps` pairs of `strategy.get_law`/`strategy.apply_law` on that entry (no `for_each`/`randomize`/`rewrite` scaffold); `mutate-execute-plan` interprets them with the plan RNG and records `chosen` and `outcome` on each pair |
| gtest | `unittests/ArithLawWalkTest.cpp` (part of `MutatorTests`) |
| lit fixtures | `test/Mutator/arith-law-*.mlir` (planned, see §7) |

## 9. Non-goals

- No reuse of the MLIR greedy canonicalizer (`applyPatternsGreedily`)
  for selection: greedy worklist order and repeated folding have no
  seed control and would break the walk's draw sequence. `PatternRewriter`
  is used only to execute the one law pattern the seed already chose.
- No cross-language trace equality with the prototype (different PRNG,
  different candidate order). What must agree is the mutation
  contract; the offline evaluator spot-check is the reconciliation.
- No `mutate.schedule` per-slot lowering and no `LLVMFuzzerCustomMutator`
  default-path inclusion, and no population dialect integration. Plan
  integration is opt-in only (`strategy` is an enum option taking
  `arith-law-walk` or `bitflip`; `arith-law-walk` lowers through its
  `mutate.apply_pass "arith-law-walk"` recipe into flat `max-steps` pairs
  of `strategy.get_law`/`strategy.apply_law` plus `mutate.check_mutated`
  on the entry, with no `for_each` candidate scaffold). The default
  `mutate-module` pipeline (`strategy=bitflip`)
  and the libFuzzer hook keep bitflip scheduling; otherwise
  this pass runs explicitly via `--pass-pipeline` or pass registry lookup.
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
