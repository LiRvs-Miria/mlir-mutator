//===- Pipelines.cpp - Mutation pipeline builder ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Transforms/Pipelines.h"

#include "Transforms/Passes.h"

namespace mlir::mutator {

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  if (options.enableBitflip) {
    MutatorBitflipPassOptions bitflipOptions;
    bitflipOptions.rngSeed = options.rngSeed;
    pm.addPass(createMutatorBitflipPass(bitflipOptions));
  }
  if (options.enableSameSigSwap) {
    MutatorSameSigSwapPassOptions swapOptions;
    swapOptions.rngSeed = options.rngSeed;
    pm.addPass(createMutatorSameSigSwapPass(swapOptions));
  }
}

} // namespace mlir::mutator
