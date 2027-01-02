//===- Pipelines.cpp - Mutation pipelines -----------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Pipelines.h"
#include "Dialect/Mutate/MutateOps.h"
#include "Passes/Passes.h"

#include "mlir/Pass/PassRegistry.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

void buildMutationPipeline(OpPassManager &pm,
                           const MutationPipelineOptions &options) {
  registerMutatorPasses();

  MutateBuildPlanPassOptions buildOptions;
  buildOptions.rngSeed = options.rngSeed;
  buildOptions.maxSteps = options.maxSteps;
  pm.addPass(createMutateBuildPlanPass(buildOptions));

  // Share one nested manager so all plan stages run before extraction.
  OpPassManager &planPM = pm.nest<PlanModuleOp>();
  MutateImplementPassOptions implementOptions;
  implementOptions.strategy = options.strategy.getValue();
  buildTransformPipeline(planPM, implementOptions);
  buildConversionPipeline(planPM);
  buildLoweringPipeline(planPM);

  pm.addPass(createMutateExtractResultPass());
}

void registerMutatorPipelines() {
  PassPipelineRegistration<MutationPipelineOptions>(
      "mutate-module",
      "Build a mutation plan over a module, run the mutation stages, and "
      "extract the resulting module.",
      buildMutationPipeline);
  PassPipelineRegistration<>(
      "mutate-plan",
      "Run the plan stages on mutate.module: scheduling, conversion, lowering.",
      [](OpPassManager &pm) {
        buildTransformPipeline(pm);
        buildConversionPipeline(pm);
        buildLoweringPipeline(pm);
      });
}

} // namespace mlir::mutator
