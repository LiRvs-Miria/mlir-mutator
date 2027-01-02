# mlir-mutator

[![CI](https://github.com/LiRvs-Miria/mlir-mutator/actions/workflows/build-ci.yml/badge.svg)](https://github.com/LiRvs-Miria/mlir-mutator/actions/workflows/build-ci.yml)

Grammar-guided fuzzing infrastructure for MLIR, standalone and
out-of-tree: you feed it MLIR, it prints mutated MLIR.

Its goal is stability, not novelty: a stable, extensible entry point for
mutation strategies, so compiler fuzzers, academic projects and security
researchers can plug strategies in instead of rebuilding mutation
machinery from scratch.

This project is an MLIR mutation infrastructure in the early stages of
development. As an infrastructure, this is a long-term project. See
ROADMAP.md for the plan and the GitHub milestones for progress.

## Design direction

The working direction was announced in the
[Fuzzing MLIR Infrastructure thread](https://discourse.llvm.org/t/fuzzing-mlir-infrastructure/84855/15):

- **Everything is IR.** Three product dialects:
  - `mutate` — inputs as IR; mutation is pass work over typed structure, not
    byte shoveling
  - `population` — population state and selection metadata as IR
  - `report` — campaign results as IR
- **Five pass families** on top of them:
  - mutation transforms — bitflip / arith / splice / havoc over mutate IR
  - strategy analysis — picks the next round's strategy from feedback, as an
    MLIR analysis with caching and invalidation
  - coverage analysis — bitmap/graph annotation, novelty signals
  - result analysis — findings and crash classification
  - report transforms — dedup, aggregation, output shapes
- **Strategies plug in as passes.**

## Usage

You can use `mlir-mutator` from the command line or as a library.

**From the command line:**
```mlir
// test/Mutator/mutate-float.mlir
module {
  func.func @f() {
    %0 = arith.constant 1.0 : f32
    return
  }
}
```

```sh
./build/bin/mutator-mlir-opt --mutation-rng-seed=2 test/Mutator/mutate-float.mlir
```
By default `mutator-mlir-opt` runs the built-in mutation pipeline
(`mutate-module`, configured by `--mutation-rng-seed` and
`--mutation-max-steps`). Passing `--pass-pipeline` or explicit pass
flags runs that MLIR pipeline instead. It prints the resulting MLIR
to stdout.
```mlir
module {
  func.func @f() {
    %cst = arith.constant 1.00000381 : f32
    return
  }
}
```
You can change the `--mutation-rng-seed` argument to inspect various
mutation results.

**As a library:**
Call `mlir::mutator::runMutation(input, options, buildPipeline)`
(`include/Mutator/RunMutation.h`) with `MutationPipelineOptions` and a
pipeline builder (typically `mlir::mutator::buildMutationPipeline`).
libFuzzer consumers link `LLVMFuzzerCustomMutator`
(`lib/Target/MLIR/libFuzzerCustomMutator.cpp`); see the
[in-tree fuzz target](https://github.com/LiRvs-Miria/llvm-project/tree/mlir-opt-fuzzer/mlir/tools/mlir-opt-fuzzer)
for a working external consumer, or use the standalone
`mutator-mlir-fuzzer` harness (`tools/mutator-mlir-fuzzer/`) to drive
that hook over corpus files.

## Consumers

- The in-tree MLIR fuzz target
  ([llvm-project PR #239171](https://github.com/llvm/llvm-project/pull/239171)):
  `mlir-mutator` provides its out-of-tree mutation infrastructure; the
  in-tree piece stays deliberately thin.
- Further consumers (e.g. dbgfuzz) integrate via dedicated adapters.

## Campaign reporting

Templates for the upstream reporting workflow that consumes campaign
output (the `fuzzing-campaign` ledger model):

- `docs/templates/campaign-meta-issue.md` — the campaign thread skeleton
  (adopted from the
  [reporting-advice thread](https://discourse.llvm.org/t/seeking-advice-on-reporting-100-mlir-bugs-found-by-an-automated-testing-tool/92920/18))

## Building

Requires an LLVM/MLIR build (or install) with MLIR enabled, built with
the same compiler and flags: the linked build here uses clang with
`-fsanitize=address,fuzzer-no-link`, and the corresponding sanitizer
runtimes must be available at link time. Flag mismatches surface as
undefined `__asan_*` symbols when linking executables.

```sh
cmake -S . -B build -DMLIR_BUILD_DIR=$HOME/mlir-fuzz-build \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_FLAGS="-fsanitize=address,fuzzer-no-link" \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,fuzzer-no-link"
cmake --build build
```

## Testing

Lit + FileCheck based, following MLIR conventions. The test suite
requires the tools (`mlir-opt`, `FileCheck`, ...) of the linked
LLVM/MLIR build:

```sh
cmake --build build --target check-mlir-mutator
```

Currently the suite runs the in-tree mlir-opt-fuzzer cases, the
designated consumer of this project. gtest unit tests (`MutatorTests`)
run as part of `check-mlir-mutator` and can also be run separately via
`check-mlir-mutator-unit`.

## Concurrency model

The mutator keeps one process-wide MLIR context: built on first use,
lives until process exit, never destructed. The ownership contract lives
in `include/Mutator/MutationRegistry.h`.

Mutation is single-threaded per process and is not safe for concurrent
use within one process. Parallel campaigns scale through libFuzzer's
multi-process modes (`-jobs=N -workers=M`, `-fork=N`): every process
holds its own context and mutator state, processes share nothing, and
there is no cross-process locking.

## Reporting issues

Open a new issue on the
[issue tracker](https://github.com/LiRvs-Miria/mlir-mutator/issues).

An issue description should include:
- minimal seed `*.mlir`
- full `mutator-mlir-opt` invocation
- LLVM/MLIR version or commit

## License

Apache License 2.0 with LLVM Exceptions — see [LICENSE](LICENSE).
