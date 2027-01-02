# Design concepts

Shared vocabulary for mlir-mutator design documents. Design docs use
these terms as defined here and link to this file instead of
redefining them.

## Mutation contract

Every mutation strategy in this repo is held to three properties:

- **Determinism** — the same input module and the same RNG seed
  produce the same sequence of edits (the **trace**) and the same
  output module.
- **Legality** — every output parses again under the target's
  encoding and passes the target's structural checks. Legality is
  target-relative: for MLIR-based targets that is op and module
  verification under the same dialect registry. A consumer's verdict
  is an oracle outcome, not a legality gate: for the `ebpf` target the
  kernel verifier is the **oracle**.
- **Soundness** — every edit preserves the semantics of the input, as
  defined by the ops it touches. How soundness is checked is
  strategy-specific; the usual form is a reference evaluator run
  offline over test-built IR.

## Target vocabulary

- **Target** — a named mutation domain: one input language, its
  encoding, the dialect registry its IR parses under, and the mutation
  strategy set. The shared engine core (entry wrapper, seeded RNG,
  statistics, the mutation contract) is target-agnostic; a target
  lands as one dialect family, one pipeline builder, and one CLI.
  Design: `driver/targets.md`.
- **Fuzz input** — what an adapter carries in and out (text for both
  current targets: MLIR text, bpf assembly). **Executable image** — the
  bytes a consumer loads (e.g. `bpf()` or veristat for `ebpf`),
  produced by the target's codec, never by the adapter.
- **Oracle** — an external judge of a mutated program that is not part
  of the mutation contract. The kernel verifier is the `ebpf` oracle;
  its accept or reject verdict is a campaign outcome, not legality.

## Strategy mechanics

- **Strategy pass** — a pass over mutate IR (or payload IR) that
  performs mutation work. Strategies plug in as normal registered MLIR
  passes: driven standalone through `mutator-mlir-opt --pass-pipeline`
  (or explicit pass flags), composed in a pipeline builder such as
  `buildMutationPipeline`, or invoked from a running pass through
  `Pass::runPipeline`. Library callers run pipelines via
  `runMutation` (`include/Mutator/RunMutation.h`); libFuzzer embeds
  `LLVMFuzzerCustomMutator` (`lib/Target/MLIR/`).
- **Plan execution** — `mutate-build-plan` wraps the input into one
  `mutate.entry` of a `mutate.module`; `mutate-implement` then emits one
  plan-level `mutate.apply_pass` recipe (`"bitflip"` or `"arith-law-walk"`,
  without `options`) plus `mutate.check_mutated` on that entry, drawing
  `max_steps` and `rng_seed` from the enclosing `mutate.module` (hand-written
  slot-based `bitflip` plans keep their body with `schedule` slots rewritten
  to `strategy.bitflip`). Conversion
  (`mutate-recipe-convert`, then `strategy-bitflip-convert`) expands
  recipes into primitives: `"bitflip"` becomes
  `randomize`/`max_steps`/`for_each` over attribute primitives without
  `rewrite`, while `"arith-law-walk"` becomes `max_steps` pairs of
  `strategy.get_law`/`strategy.apply_law` directly on the entry with no
  `for_each`. `mutate-execute-plan` interprets `mutate.module` bookkeeping
  and primitives (`strategy.get_attribute`, `strategy.change_attribute`,
  `strategy.get_law`, `strategy.apply_law`) in one per-plan state with a
  single plan RNG; each `get_law`/`apply_law` pair records the drawn law
  in `chosen` and its outcome (`hit`/`restored`/`exhausted`/`stale`) in
  `outcome` on the plan ops, so the post-execution plan shows which law
  each step selected. `get_law` draws from ops currently matching at
  least one law (each step sees the latest IR), while `for_each` spends
  one budget unit per visited live candidate (skipping dead candidates
  without spending budget; a reverted edit in the body ends that
  candidate's body early without refunding budget). `mutate.rewrite`
  binds a fresh entry handle with the current working-module digest;
  `mutate.check_mutated` compares the current content digest of its
  `mutated` entry's working module against the digest recorded on
  `original` (so passing the same entry handle for both compares current
  content against initial content) and sets its `committed` flag on a
  mismatch (`false` is an empty result). `mutate-extract-result` then
  extracts the `check_mutated` `mutated` entry module when `committed`
  and its `original` entry module otherwise (its first entry when no
  `check_mutated` is present). Unlowered `mutate`/`strategy` plan ops and
  unexpanded recipe `mutate.apply_pass` names fail execution; remaining
  `mutate.apply_pass` operations naming registered passes/pipelines run
  via `Pass::runPipeline` on payload targets and restore the entry
  snapshot on failure (pass registration happens at tool/pipeline
  initialization, never inside plan handlers).
- **Candidate pool** — the set of edits a strategy could apply to the
  current module at one point, each identified by a site (where) and
  an edit (what). Collected per run from the input module; pool order
  is part of a strategy's determinism contract.
- **Mutation registry** — the process-wide, sorted list of registered
  `ZeroRegions` op names that do not also have `IsTerminator`, built
  once on first call by `mutationRegistry()`
  (`lib/Mutator/MutationRegistry.cpp`). Building that list loads all
  available dialects into the shared context; `mutationContext()`
  itself only registers dialects (plus `mutate` and `strategy`) for
  lazy loading by the parser or on-demand `loadDialect`, so normal
  runs do not preload every dialect. Today the registry backs
  `--print-mutation-registry` and registry tests, not rewriting
  strategies. Distinct from the candidate pool above.
- **Attempt / hit / restore** — the statistics triple every strategy
  reports: `num-attempts` (edits tried), `num-hits` (edits committed),
  `num-restores` (edits reverted by the guard). Expected invariant:
  `attempts >= hits` and, for a sound strategy, `restores == 0`.
- **Restore guard** — after applying an edit, verify the invariants of
  the edited op; on failure, revert the edit. The guard protects
  against UB from structurally invalid edits; a sound strategy drives
  restores to zero, and the statistic stays as the tripwire.
- **Seeded RNG** — `std::mt19937` seeded from the run's seed
  (`MutationPipelineOptions::rngSeed` / CLI `--mutation-rng-seed` and
  plan `rng_seed` for `mutate.module`, or a standalone strategy pass's
  `rng-seed` option). Schedule-level stochastic choices draw from this
  single plan generator, which is what makes the trace reproducible.
  Stochastic leaf passes invoked via `mutate.apply_pass` seed their own
  generator from their pass options (`options` in `apply_pass`), not
  from the plan's generator instance.

## Law-walk vocabulary

The **law walk** is a mutation method for integer arithmetic: it
applies **laws** — semantics-preserving rewrite rules — one at a time
under seed control.

- **Law** — a rewrite rule `matcher → rewriter` over the ops of one
  dialect that preserves the dialect's arithmetic semantics. For
  integer ops, semantics is two's complement arithmetic modulo 2^n
  (wraparound). Laws are sound under wraparound; ops carrying
  defined-overflow flags (`nsw`/`nuw`) have different semantics and
  are out of scope.
- **Law application** — one concrete match of a law at one op.
- **Law walk** — the method's loop: collect the candidate pool of law
  applications with a deterministic walk, draw one application under
  the seed, apply it behind the restore guard, and repeat until the
  step budget is exhausted or the pool is empty.
- **Step budget** — the `max-steps` bound on committed applications
  per run. The default is 1: one committed edit per run, matching the
  other strategies' semantics.
- **Z/2^n evaluator** — a reference evaluator that computes n-bit
  integer operations as arithmetic modulo 2^n. It is the soundness
  oracle of the law walk: for a law application on test-built IR,
  evaluator-before must equal evaluator-after. `APInt` implements
  exactly this arithmetic, so C++ tests use it directly.
- **Shrinking application** — a law application whose result contains
  fewer ops than the input it replaces; a simplification step.
