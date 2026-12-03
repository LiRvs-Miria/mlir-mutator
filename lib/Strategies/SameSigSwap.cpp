//===- SameSigSwap.cpp - Same-sig-swap mutation pass skeleton -*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/Passes.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORSAMESIGSWAPPASS
#include "Strategies/Passes.h.inc"

struct MutatorSameSigSwapPass
    : impl::MutatorSameSigSwapPassBase<MutatorSameSigSwapPass> {
  using impl::MutatorSameSigSwapPassBase<
      MutatorSameSigSwapPass>::MutatorSameSigSwapPassBase;

  void runOnOperation() override;
};

void MutatorSameSigSwapPass::runOnOperation() {
  // Framework skeleton: no strategy logic yet.
}

} // namespace mlir::mutator
