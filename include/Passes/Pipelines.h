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

/// Pipeline-level options for the mutation pipeline. Currently empty:
/// the plan's execution parameters live in the IR attributes; future
/// pass-specific parameters register here.
struct MutationPipelineOptions
    : public PassPipelineOptions<MutationPipelineOptions> {};

void buildTransformPipeline(OpPassManager &pm);
void buildConversionPipeline(OpPassManager &pm);

/// The lowering stage over mutate.module: interprets the plan and
/// executes the scheduled actions as attribute value changes.
void buildLoweringPipeline(OpPassManager &pm);

/// The one mutation pipeline builder: the plan path over mutate.module;
/// consumed by the `mutate-plan` pipeline and the --mutate entry.
void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options);

void registerMutatorPipelines();

} // namespace mlir::mutator

#endif // MUTATOR_PIPELINES_H
