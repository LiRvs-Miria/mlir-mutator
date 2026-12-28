//===- SameSigSwap.cpp - Same-sig-swap mutation pass skeleton -*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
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
