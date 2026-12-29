# Multi-target integration

How the engine runs mutation for more than one input language: the
shared engine stays target-agnostic, and each language plugs in as a
**target** — one dialect family, one pipeline, one CLI — without
touching the engine or the MLIR target's M1–M4 behavior.

Vocabulary: mutation contract and target terms are defined in
`../concepts.md` and used here as defined there.
Related: the first non-MLIR target is the `ebpf` target, whose dialect
is in `../dialects/bpf.md`.

## 1. Overview

The engine is target-agnostic: the entry wrapper, the seeded RNG
contract, the attempt/hit/restore statistics, the driver adapter, and
the determinism/legality/soundness contract know no input language.

A **target** (vocabulary in `../concepts.md`) is one input language
and what it needs: its dialects, its pipeline builder, and its CLI.
Dialect and pass registration define what is mutable — a tool links
the dialects and passes of exactly one target. Adding a language
(next: eBPF) means adding a target library and a CLI; the engine is
not touched.

## 2. Target entries

The engine is one shared function, parameterized by the two points
that differ per target: the input root op type and the pipeline
builder. Each target library binds them and exports one symbol.

```cpp
// Shared engine (lib/Mutator).
template <typename RootOpTy>
FailureOr<std::string> runMutation(
    StringRef input, const MutateOptions &options,
    llvm::function_ref<void(OpPassManager &, const MutateOptions &)>
        buildPipeline);

// lib/Target/MLIR — the M1–M4 surface.
FailureOr<std::string> mutate(StringRef input, const MutateOptions &options);
// runMutation<ModuleOp>(input, options, buildMLIRMutationPipeline)

// lib/Target/EBPF.
FailureOr<std::string> mutateEbpf(StringRef input, const MutateOptions &options);
// runMutation<LiftOp>(input, options, buildEbpfPipeline)
```

An entry parses the input under its target's dialects (structural
legality on parse), wraps the root in `mutate.entry`, runs the bound
pipeline, and collects the result. Ownership follows
`MutationRegistry.h`: one process-wide context, serialized calls,
per-process counters. The mutation contract applies per target;
legality is target-relative as defined in `../concepts.md`.

The variation points are capped: root type and pipeline builder. Any
further target difference belongs in the shared core, not in a third
parameter.

E1 may replace the template with two plain `function_ref` parameters
(root assertion and pipeline); the shapes are semantically equal.

The front ends are thin: a tool links one target library and hands
its entry to the shared driver main, in the style of upstream's
`MlirTranslateMain`:

```cpp
mutationDriverMain(argc, argv, mutateEbpf);
```

## 3. Decisions

| Decision | Choice | Rationale |
|---|---|---|
| Target boundary | fuzz-input bytes; entry wrapper, RNG and statistics stay in the engine | language specifics stay in the target |
| Fuzz-input encoding | text for both targets: MLIR text, bpf assembly | one CLI/stdin flow and readable seeds; executable images go through the dialect codec (`../dialects/bpf.md`) |
| Strategy binding | per-target pipeline builder; `MutateOptions` keeps seed and step budget | strategies are passes; the target lists the ones it enables |
| Legality | target-relative structural validity | for `ebpf` the kernel verifier is the oracle; a gate on it would leave nothing to test |
| Target selection, CLI | one CLI per target: `mutator-mlir-opt`, `mutator-ebpf-opt`; the binary name is the target selection | no dispatch flag; each tool registers only its own target |
| Driver adapter code | shared `DriverAdapter` library; per-target thin `main()` | narrow tools without duplicated driver logic |
| eBPF primary adapter | single-shot `mutator-ebpf-opt` (lift/emit/mutate) and the batch campaign driver | the verifier oracle is out of process and cross-kernel; see §5 |
| MLIR target code | `lib/Target/MLIR/` | M1–M4 acceptance stays byte-identical |

## 4. Integration

- `lib/Mutator/`: the shared core the entries call (entry wrapper,
  seeded RNG, statistics, `DriverAdapter`) and the shared `runMutation`
  entry;
- `lib/Target/MLIR/`: the MLIR target; exports `mutate()` (parse
  `builtin.module`, verify on parse, entry wrap, `buildMutationPipeline`,
  print);
- `lib/Target/EBPF/`: the eBPF target; exports `mutateEbpf()` (bpf
  dialect registration, assembly decode and encode, initial pipeline);
  details in `../dialects/bpf.md`;
- `include/Dialect/BPF/`, `lib/Dialect/BPF/`: the `bpf` dialect;
- `tools/mutator-mlir-opt/`: the MLIR target's CLI;
- `tools/mutator-ebpf-opt/`: the eBPF front end (`--lift`, `--emit`,
  `--mutate`); a thin `main()` over the shared driver adapter.

## 5. eBPF integration form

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

- The bytes at the boundary are the instruction image itself, the
  kernel's `struct bpf_insn` array. An image the engine emits can go to
  `bpf()` or `veristat` unchanged.
- The mutation loop has no in-process coverage feedback: the kernel
  verifier cannot be instrumented, and the verdict-difference oracle
  spans two kernels. The primary consumer is a campaign driver, so the
  primary form is the driver adapter, called in batch by that driver;
  the single-shot form is the `mutator-ebpf-opt` front end (§4); runners
  that link the target call its entry.
- The fuzz input stays text: the `bpf` dialect assembly carries the
  program and its boundary records (`bpf.lift`, `bpf.emit`). The chain
  is image → lift → text → mutate → emit → image.

## 6. Non-goals

- No strategy redesign and no strategy library shared across targets;
  eBPF starts with the strategies its dialect admits.
- Population/report dialects and campaign tooling stay outside this
  change.
- Upstreaming the bpf dialect to MLIR.

## 7. Acceptance (E1)

- Existing lit and unit tests pass unchanged.
- `mutator-mlir-opt`: on the existing determinism fixtures, `--mutate`
  output is byte-identical to the pre-refactor `mutator-opt` binary
  for the same input and seed.
- `driver/check.py` stays green.
- `mutator-ebpf-opt --mutate` on a bpf seed runs the pipeline and prints a
  well-formed output.

## 8. Open questions

- `mutator-mlir-opt --print-mutation-registry` lists the MLIR target's op
  names. Whether `mutator-ebpf-opt` gets a similar listing is decided when
  the bpf dialect has a strategy that consumes the registry.
- The batch shape of the driver adapter (files in a directory, a
  framed stream, or repeated file arguments) is settled when the
  campaign driver is written; this document fixes only that the driver
  adapter is the primary form.
- The mutate dialect's `mutate.entry` wrapper accepts target-specific
  roots: the `ebpf` input root is a `bpf.lift` document.
