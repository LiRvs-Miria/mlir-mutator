//===- Pipelines.cpp - Mutation pipeline builder ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/Pipelines.h"

#include "Strategies/Passes.h"

namespace mlir::mutator {

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  if (options.enableBitflip)
    pm.addPass(createMutatorBitflipPass(options.bitflip));
  if (options.enableSameSigSwap)
    pm.addPass(createMutatorSameSigSwapPass(options.sameSigSwap));
  if (options.enableArithLawWalk)
    pm.addPass(createMutatorArithLawWalkPass(options.arithLawWalk));
}

} // namespace mlir::mutator
