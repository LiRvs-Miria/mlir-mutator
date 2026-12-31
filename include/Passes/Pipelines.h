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

#include "llvm/Support/CommandLine.h"

#include <cstdint>

namespace mlir::mutator {

struct MutationPipelineOptions
    : public PassPipelineOptions<MutationPipelineOptions> {
  PassOptions::Option<int64_t> rngSeed{
      *this, "rng-seed", llvm::cl::desc("Seed for the mutation RNG"),
      llvm::cl::init(0)};
  PassOptions::Option<int64_t> maxSteps{
      *this, "max-steps", llvm::cl::desc("Maximum steps per plan"),
      llvm::cl::init(1)};
};

/// The full mutation pipeline over builtin.module: builds the plan, runs
/// the transform, conversion, and lowering stages on the nested
/// mutate.module, and extracts the resulting module. Registered as
/// `mutate-module`.
void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

/// Transform stage over mutate.module; expects a PlanModuleOp pass manager.
void buildTransformPipeline(OpPassManager &pm);

/// Conversion stage over mutate.module; expects a PlanModuleOp pass manager.
void buildConversionPipeline(OpPassManager &pm);

/// Lowering stage over mutate.module: interprets the plan and executes
/// its scheduled attribute primitives. Expects a PlanModuleOp pass manager.
void buildLoweringPipeline(OpPassManager &pm);

void registerMutatorPipelines();

} // namespace mlir::mutator

#endif // MUTATOR_PIPELINES_H
