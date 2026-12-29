//===- Pipelines.h - Mutation pipeline builder -----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_PIPELINES_H
#define MUTATOR_PIPELINES_H

#include "mlir/Pass/PassManager.h"
#include "mlir/Pass/PassOptions.h"

namespace mlir::mutator {

/// Knobs of the mutation pipeline, shared by the registered `mutate-plan`
/// pipeline and the --mutate entry.
struct MutationPipelineOptions
    : public PassPipelineOptions<MutationPipelineOptions> {
  PassOptions::Option<bool> enableBitflip{
      *this, "enable-bitflip", llvm::cl::desc("Run the plan pipeline"),
      llvm::cl::init(true)};
  PassOptions::Option<bool> enableSameSigSwap{
      *this, "enable-same-sig-swap",
      llvm::cl::desc("Run the legacy same-signature-swap strategy"),
      llvm::cl::init(true)};
  PassOptions::Option<unsigned> sameSigSwapSeed{
      *this, "same-sig-swap-seed",
      llvm::cl::desc("Seed for the same-signature-swap strategy"),
      llvm::cl::init(0)};
  PassOptions::Option<bool> enableArithLawWalk{
      *this, "enable-arith-law-walk",
      llvm::cl::desc("Run the legacy arith law-walk strategy"),
      llvm::cl::init(false)};
  PassOptions::Option<unsigned> arithLawWalkSeed{
      *this, "arith-law-walk-seed", llvm::cl::desc("Seed for the law walk"),
      llvm::cl::init(0)};
  PassOptions::Option<unsigned> arithLawWalkMaxSteps{
      *this, "arith-law-walk-max-steps",
      llvm::cl::desc("Maximum law applications per run"), llvm::cl::init(1)};
};

void buildTransformPipeline(OpPassManager &pm);
void buildConversionPipeline(OpPassManager &pm);

/// The lowering stage over mutate.module: the legacy mixed-pipeline
/// strategies (transition state, mutating the entry's module directly
/// before the plan's execution) plus the action lowering.
void buildLoweringPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

/// The one mutation pipeline builder: the plan path over mutate.module;
/// consumed by the `mutate-plan` pipeline and the --mutate entry.
void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

void registerMutatorPipelines();

} // namespace mlir::mutator

#endif // MUTATOR_PIPELINES_H
