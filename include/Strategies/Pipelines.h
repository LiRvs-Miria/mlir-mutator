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

/// Knobs for the mutation pipeline: which strategies run this round, and the
/// RNG seed they share. Strategy selection (picking the next round's strategy
/// set from feedback) plugs in here.
struct MutationPipelineOptions {
  unsigned rngSeed = 0;
  bool enableBitflip = true;
  bool enableSameSigSwap = true;
};

/// Add the mutation strategies as passes over the anchored module, in fixed
/// order. Each pass applies at most one mutation per run; a pass that finds
/// no legal mutation leaves the module untouched.
void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

} // namespace mlir::mutator

#endif // MUTATOR_STRATEGIES_PIPELINES_H
