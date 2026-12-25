//===- Mutate.cpp - MLIR target mutation entry ----------------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/Mutate.h"
#include "Strategies/Pipelines.h"

#include "mlir/Pass/PassManager.h"

namespace mlir::mutator {

llvm::FailureOr<std::string> mutate(llvm::StringRef input,
                                    const MutateOptions &options) {
  return runMutation<::mlir::ModuleOp>(
      input, options, [](mlir::OpPassManager &pm, const MutateOptions &opts) {
        MutationPipelineOptions pipelineOptions;
        pipelineOptions.bitflip.rngSeed = opts.rngSeed;
        pipelineOptions.bitflip.maxSteps = opts.maxSteps;
        pipelineOptions.sameSigSwap.rngSeed = opts.rngSeed;
        pipelineOptions.arithLawWalk.rngSeed = opts.rngSeed;
        pipelineOptions.arithLawWalk.maxSteps = opts.maxSteps;
        buildMutationPipeline(pm, pipelineOptions);
      });
}

} // namespace mlir::mutator
