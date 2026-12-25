//===- Pipelines.cpp - Mutation pipeline builder ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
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
