//===- SameSigSwap.cpp - Same-sig-swap mutation pass skeleton -*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//
//
// Framework skeleton only: runOnOperation is intentionally empty. The
// strategy body lands after the framework is signed off; the transcribed
// implementation and its probes are stashed in
// research-survey/projects/mlir-mutator/work/2026-12-02-same-sig-swap-refill.md
//
//===----------------------------------------------------------------------===//

#include "Strategies/Passes.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORSAMESIGSWAPPASS
#include "Strategies/Passes.h.inc"

struct MutatorSameSigSwapPass
    : impl::MutatorSameSigSwapPassBase<MutatorSameSigSwapPass> {
  std::mt19937 rng;
  MutatorSameSigSwapPass() = default;
  MutatorSameSigSwapPass(MutatorSameSigSwapPassOptions options);
  void runOnOperation() override;
};

MutatorSameSigSwapPass::MutatorSameSigSwapPass(
    MutatorSameSigSwapPassOptions options) {
  rngSeed = options.rngSeed;
  rng.seed(rngSeed);
}

void MutatorSameSigSwapPass::runOnOperation() {
  // Framework skeleton: no strategy logic yet.
}

} // namespace mlir::mutator
