//===- Mutate.cpp - MLIR target mutation entry ----------------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/Mutate.h"
#include "Passes/Pipelines.h"

#include "mlir/Pass/PassManager.h"

namespace mlir::mutator {

llvm::FailureOr<std::string> mutate(llvm::StringRef input,
                                    const MutateOptions &options) {
  return runMutation<::mlir::ModuleOp>(
      input, options, [](mlir::OpPassManager &pm, const MutateOptions &) {
        buildMutationPipeline(pm, MutationPipelineOptions{});
      });
}

} // namespace mlir::mutator
