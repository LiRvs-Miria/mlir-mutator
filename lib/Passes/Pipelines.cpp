//===- Pipelines.cpp - Mutation pipeline builder ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Pipelines.h"

#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/Passes.h"

namespace mlir::mutator {

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  // Legacy strategy passes still mutate the entry's module directly;
  // they run before the plan chain so their edits are visible to the
  // plan (mixed pipeline until each strategy grows an action op).
  if (options.enableSameSigSwap)
    pm.addNestedPass<::mlir::ModuleOp>(
        createMutatorSameSigSwapPass(options.sameSigSwap));
  if (options.enableArithLawWalk)
    pm.addNestedPass<::mlir::ModuleOp>(
        createMutatorArithLawWalkPass(options.arithLawWalk));

  // Scheduling fills the plan slot (hardcoded bitflip choice); the
  // conversion fills the primitive program; the lowering executes it.
  if (options.enableBitflip) {
    pm.addPass(createMutateImplementPass());
    pm.addPass(createStrategyBitflipConvertPass());
    pm.addPass(createStrategyBitflipPass());
  }
}

} // namespace mlir::mutator
