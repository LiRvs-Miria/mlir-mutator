//===- Pipelines.cpp - Lowering stage pipeline ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Pipelines.h"
#include "Passes/Passes.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

void buildLoweringPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  // Transition state: legacy strategy passes mutate the entry's module
  // directly and run before the plan's execution so their edits are
  // visible to it; retired once each strategy grows an action op.
  if (options.enableSameSigSwap) {
    MutatorSameSigSwapPassOptions passOptions;
    passOptions.rngSeed = options.sameSigSwapSeed;
    pm.addNestedPass<::mlir::ModuleOp>(
        createMutatorSameSigSwapPass(passOptions));
  }
  if (options.enableArithLawWalk) {
    MutatorArithLawWalkPassOptions passOptions;
    passOptions.rngSeed = options.arithLawWalkSeed;
    passOptions.maxSteps = options.arithLawWalkMaxSteps;
    pm.addNestedPass<::mlir::ModuleOp>(
        createMutatorArithLawWalkPass(passOptions));
  }

  // Execution: apply the primitive programs as attribute value changes.
  pm.addPass(createStrategyBitflipPass());
}

} // namespace mlir::mutator
