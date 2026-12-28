//===- Pipelines.h - Mutation pipeline builder -----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_STRATEGIES_PIPELINES_H
#define MUTATOR_STRATEGIES_PIPELINES_H

#include "Strategies/Passes.h"

#include "mlir/Pass/PassManager.h"

namespace mlir::mutator {

struct MutationPipelineOptions {
  MutatorBitflipPassOptions bitflip;
  bool enableBitflip = true;
  MutatorSameSigSwapPassOptions sameSigSwap;
  bool enableSameSigSwap = true;
  MutatorArithLawWalkPassOptions arithLawWalk;
  bool enableArithLawWalk = false;
};

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

} // namespace mlir::mutator

#endif // MUTATOR_STRATEGIES_PIPELINES_H
