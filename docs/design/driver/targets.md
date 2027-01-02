# Multi-target integration

How the engine runs mutation for more than one input language: the
shared engine stays target-agnostic, and each language plugs in as a
**target** — one dialect family, one pipeline, one CLI — without
touching the engine or the MLIR target's behavior.

Vocabulary: mutation contract and target terms are defined in
`../concepts.md` and used here as defined there.
Related: the first non-MLIR target is the `ebpf` target, whose dialect
is in `../dialects/bpf.md`.

## 1. Overview

The engine is target-agnostic: the shared library entry `runMutation`,
the process-wide `MLIRContext` ownership contract, the seeded RNG and
plan options (`MutationPipelineOptions`), the attempt/hit/restore
statistics, and the determinism/legality/soundness contract know no
strategy language specifics.

A **target** (vocabulary in `../concepts.md`) is one input language
and what it needs: its dialects, its pipeline builder, and its CLI.
Dialect and pass registration define what is mutable — a tool links
the dialects and passes of the target(s) it supports. Adding a target
means adding its dialect library, pipeline builder, and CLI without
changing `runMutation` itself.

## 2. Shared entry and target pipelines

The shared engine entry is one non-template function in
`include/Mutator/RunMutation.h` (implemented in
`lib/Mutator/RunMutation.cpp`):

```cpp
namespace mlir::mutator {

using BuildPipelineFn = llvm::function_ref<
    void(mlir::PassManager &, const MutationPipelineOptions &)>;

llvm::FailureOr<std::string> runMutation(
    llvm::StringRef input, const MutationPipelineOptions &options,
    BuildPipelineFn buildPipeline, bool *changed = nullptr);

} // namespace mlir::mutator
```

`MutationPipelineOptions` (`include/Passes/Pipelines.h`) derives from
`PassPipelineOptions<MutationPipelineOptions>` and holds `rngSeed`
(option `rng-seed`, default 0), `maxSteps` (option `max-steps`,
default 1), and `strategy` (option `strategy`, enum `SchedulingStrategy`:
`bitflip` default or `arith-law-walk`, selecting the `mutate-implement`
scheduling strategy; unknown names are rejected when parsing options).
`buildMutationPipeline(pm, options)` is both callable in C++ and
registered as pass pipeline `mutate-module` (with `mutate-plan`
for running the plan stages on an existing `mutate.module`).

`runMutation` contract:

1. Parse `input` as `builtin.module` on `mutationContext()` with
   `verifyAfterParse` enabled (bare top-level ops are wrapped in an
   implicit module by the parser).
2. Create a `PassManager` anchored on that module with
   `enableVerifier(true)` and `createMutationStatsInstrumentation()`,
   call `buildPipeline(pm, options)`, and run it. Wrapping the module
   into `mutate.entry` is **not** `runMutation`'s job — it is done by
   `mutate-build-plan`, the first pass of `buildMutationPipeline`.
3. Run `mlir::verify` on the result and print it without a trailing
   newline. Return `failure()` on parse, pass, or verification failure.
   `runMutation` calls `registerMutatorPasses()` before `buildPipeline`
   and pass execution, and when `changed` is non-null sets `*changed` to
   whether the printed module text differs from the parsed input's
   printed module text (so trailing newlines or whitespace in `input`
   alone do not count as a mutation).

Ownership follows `include/Mutator/MutationRegistry.h`:
`mutationContext()` returns one process-wide `MLIRContext` (never
destructed, multithreading disabled, all dialects registered via
`registerAllDialects` plus `MutateDialect` and `StrategyDialect` and
loaded lazily by the parser or on demand). `runMutation` and shared
context state are not safe for concurrent use; callers serialize.

## 3. Current front ends

There is no separate `DriverAdapter` library or shared CLI `main`
helper: the MLIR tools use upstream `MlirOptMain` (or the libFuzzer
hook) directly.

| Front end | Where | What it links and runs today |
|---|---|---|
| `mutator-mlir-opt` | `tools/mutator-mlir-opt/mutator-mlir-opt.cpp` | Built on `mlir::MlirOptMain` (`registerCLIOptions` / `parseCLIOptions`). Registers upstream + mutator passes/pipelines and all dialects (`registerAllDialects`, `MutateDialect`, `StrategyDialect`). With no pass flags or `--pass-pipeline`, runs `buildMutationPipeline` with `--mutation-rng-seed` and `--mutation-max-steps`. Also supports `--print-mutation-registry` and `--mutator-stats`. |
| `LLVMFuzzerCustomMutator` | `lib/Target/MLIR/libFuzzerCustomMutator.cpp` | libFuzzer custom-mutator C entry point. Calls `runMutation` with `buildMutationPipeline`, `options.rngSeed = mutationRngSeed` (`maxSteps` default 1, `strategy` default `bitflip`), and `&changed`. Uses a local `ScopedDiagnosticHandler` to silence diagnostics of rejected corpus inputs, skips empty and bytecode (`ML\xefR`) inputs, and returns 0 without writing on failure or when `changed` is false (canonical module text unchanged, so inputs with a trailing newline are also rejected; leaves the buffer unchanged and returns `Size` when the result exceeds `MaxSize`). Optional `--mutator-stats` prints stats at process exit. |
| `mutator-mlir-fuzzer` | `tools/mutator-mlir-fuzzer/mutator-mlir-fuzzer.cpp` | Standalone harness driving `LLVMFuzzerCustomMutator` over corpus files (`llvm::runFuzzerOnInputs`), with `--mutation-rng-seed` and `--mutation-max-size`. |
| `mutator-ebpf-opt` | `tools/mutator-ebpf-opt/mutator-ebpf-opt.cpp` | Thin `MlirOptMain` binary linking `MutatorBPFDialect` only and registering `BPFDialect`. Parses/prints `bpf` textual IR and runs user-requested MLIR passes. Does **not** link the mutator passes yet and has no `--lift`/`--emit`/`--mutate` flags. |

When the hook produces a mutation, `mutator-mlir-opt` output and the
raw `LLVMFuzzerCustomMutator` buffer carry the same module text for the
same seed; they differ only in trailing newline convention
(`MlirOptMain` ends output with `mlir-opt`'s standard trailing newline,
`runMutation` strips its own). When the payload is unchanged, the hook
returns 0 instead.

## 4. Decisions

| Decision | Choice | Rationale |
|---|---|---|
| Target boundary | target pipeline + dialects + CLI; `runMutation` stays target-agnostic | language specifics live in passes and dialects |
| Library entry | non-template `runMutation(input, options, buildPipeline)` on `builtin.module` | MLIR and libFuzzer share one tested entry; no template instantiation per root op |
| Plan options | `MutationPipelineOptions` (`rng-seed`, `max-steps`, `strategy`), also a `PassPipelineOptions` struct | one struct works for both C++ builders and `mutate-module{...}` pipeline syntax |
| Fuzz-input encoding for MLIR | MLIR text in, MLIR text out | one CLI/stdin flow and readable seeds; bytecode inputs skipped by the hook until supported |
| Strategy binding | per-target pipeline builder; `buildMutationPipeline` for MLIR | strategies plug in as passes; a target lists the stages it enables |
| Legality | target-relative structural validity (parse verifier, per-pass verifier, final `mlir::verify`) | for `ebpf` the kernel verifier remains the external oracle (`../concepts.md`), not a legality gate |
| Target selection, CLI | one CLI per target (`mutator-mlir-opt`, `mutator-ebpf-opt`); binary name selects the target | standard `MlirOptMain` CLI conventions (`--pass-pipeline`, pass flags); no `--mutate` dispatch boolean |
| CLI implementation | `mlir::MlirOptMain` + `registerCLIOptions` / `parseCLIOptions` directly in each tool | no bespoke driver parser to keep in sync with upstream `mlir-opt` |

## 5. Integration layout

- `lib/Mutator/` (`RunMutation.cpp`, `MutationRegistry.cpp`): shared
  entry `runMutation`, shared context/registry ownership, and
  `MutationStatsCollector` + `createMutationStatsInstrumentation`.
- `lib/Target/MLIR/`: the MLIR target's libFuzzer integration
  (`LLVMFuzzerCustomMutator`). There is no separate `mutate()` C++
  wrapper symbol; library callers call `runMutation` directly.
- `include/Passes/Pipelines.h`, `lib/Passes/Pipelines.cpp`:
  `MutationPipelineOptions`, `buildMutationPipeline`, stage builders,
  and `mutate-module` / `mutate-plan` pipeline registration.
- `include/Dialect/BPF/`, `lib/Dialect/BPF/`: the `bpf` dialect and its
  codec (`decodeImage`, `encodeImage`, `liftImage`, `emitModule`,
  `liftObject` — see `../dialects/bpf.md`).
- `tools/mutator-mlir-opt/`, `tools/mutator-mlir-fuzzer/`: MLIR target
  CLI and standalone libFuzzer-hook harness.
- `tools/mutator-ebpf-opt/`: the eBPF `MlirOptMain` front end.

## 6. eBPF integration form

The standard fuzzer for the Linux kernel is syzkaller and its public
service syzbot. Three facts of that ecosystem shape the eBPF side:

- a BPF program reaches `BPF_PROG_LOAD` as `array[bpf_insn]`, the
  8-byte instruction image the kernel verifier consumes; syzkaller's
  `bpf_prog.txt` descriptions pass the image through as well;
- syzkaller's mutation loop lives in Go over syzlang-typed programs
  (`prog.Prog.Mutate`); there is no external custom-mutator hook, and
  its oracle is crash and warning reports, not verifier verdicts;
- cross-kernel comparison is a separate syzkaller tool, `syz-verifier`,
  which replays corpus programs on several kernels and compares the
  results.

What follows for the `ebpf` target:

- At the consumer boundary the artifact is the instruction image
  (`struct bpf_insn` array) that `bpf()` or `veristat` loads; in
  schedule IR the boundary records are `bpf.lift` and `bpf.emit`
  (`../dialects/bpf.md`). The chain is
  image → lift → mutate (over `bpf.module` inside `bpf.lift`) → emit →
  image.
- The kernel verifier cannot be instrumented in process, and
  cross-kernel comparison spans two kernels. Consumers that run a
  campaign loop call into the eBPF target from a campaign driver (in
  batch, over images); single-shot debugging and pass composition go
  through `mutator-ebpf-opt` and `MlirOptMain` pass pipelines. The
  batch campaign driver itself is not implemented yet.
- Planned eBPF additions (not in the tree today):
  - eBPF scheduling/mutation passes registered in the pass registry
    and linked into `mutator-ebpf-opt`, with an eBPF pipeline builder
    (and optionally a registered `mutate-*` pipeline);
  - `mutator-ebpf-opt` flags or passes exposing `liftImage` and
    `emitModule` so `--lift` / `--emit` (or equivalent pass pipelines)
    round-trip images, and a default mutation pipeline analogous to
    `mutator-mlir-opt` (§7 Open questions on `runMutation` root type);
  - a batch entry for campaign drivers (plain C++ function over image
    buffers or file batch) reusing the target pipeline builder and
    `mutationContext()` ownership rules, without reviving a generic
    `DriverAdapter` class hierarchy.

## 7. Non-goals

- No strategy redesign and no strategy library forced across targets;
  eBPF starts with the strategies its dialect admits.
- Population/report dialects and campaign tooling stay outside this
  document.
- Upstreaming the bpf dialect to MLIR.

## 8. Verification (current contract)

- `cmake --build build --target check-mlir-mutator` passes (gtest
  `MutatorTests` plus lit suites under `test/`).
- `mutator-mlir-opt --mutation-rng-seed=0` on an MLIR seed runs
  `buildMutationPipeline` by default and produces deterministic
  output; passing `--pass-pipeline` overrides the default pipeline.
- `mutator-mlir-opt --print-mutation-registry` lists sorted
  non-terminator `ZeroRegions` op names.
- For the same `--mutation-rng-seed` and input, `mutator-mlir-fuzzer`
  output matches `mutator-mlir-opt` modulo trailing blank lines when a
  mutation is produced, and yields no mutation when the output is
  unchanged (`test/Mutator/fuzzer-harness.mlir`).
- Malformed corpus inputs to `LLVMFuzzerCustomMutator` produce no
  diagnostics on stderr from the hook itself and yield no mutated
  buffer (`test/Mutator/fuzzer-harness*.mlir`).

## 9. Open questions

- **Root type of `runMutation` for non-`ModuleOp` targets.** Today
  `runMutation` parses `ModuleOp` (`builtin.module`). A `bpf.lift`
  document can be carried inside a `builtin.module` (and
  `mutate-build-plan` already places a `builtin.module` inside
  `mutate.entry`), or `runMutation` can be generalized to take a parse
  root / root-wrapping hook when the eBPF target needs a bare
  `bpf.lift` root. Decide when implementing the eBPF pipeline rather
  than reintroducing a root-op template parameter now.
- **eBPF lift/emit CLI surface.** Whether `--lift`/`--emit` become
  standalone flags on `mutator-ebpf-opt` or ordinary passes driven via
  `--pass-pipeline` is settled when `mutator-ebpf-opt` links the codec
  passes; E4 acceptance in `../dialects/bpf.md` tracks it.
- **Batch campaign entry shape.** Directory input, framed stream, or
  repeated file arguments for the eBPF campaign driver is decided when
  that driver is written; it calls the target's C++ pipeline entry,
  not a `mutationDriverMain` wrapper.
