//===- Pipelines.h - Mutation pipeline builder -----------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_STRATEGIES_PIPELINES_H
#define MUTATOR_STRATEGIES_PIPELINES_H

#include "mlir/Pass/PassManager.h"

namespace mlir::mutator {

struct MutationPipelineOptions {
  unsigned rngSeed = 0;
  bool enableBitflip = true;
  bool enableSameSigSwap = true;
};

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

} // namespace mlir::mutator

#endif // MUTATOR_STRATEGIES_PIPELINES_H
