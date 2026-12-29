//===- Pipelines.cpp - Mutation pipeline builder ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Pipelines.h"

#include "mlir/Pass/PassRegistry.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

//===----------------------------------------------------------------------===//
// Pipeline builder.
//===----------------------------------------------------------------------===//

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  buildTransformPipeline(pm);
  buildConversionPipeline(pm);
  buildLoweringPipeline(pm, options);
}

//===----------------------------------------------------------------------===//
// Pipeline registration.
//===----------------------------------------------------------------------===//

void registerMutatorPipelines() {
  PassPipelineRegistration<MutationPipelineOptions>(
      "mutate-plan", "Run the mutation plan: scheduling, conversion, lowering.",
      buildMutationPipeline);
}

} // namespace mlir::mutator
