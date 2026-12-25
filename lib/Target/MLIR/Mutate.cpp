//===- Mutate.cpp - MLIR target mutation entry ----------------------------===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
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
