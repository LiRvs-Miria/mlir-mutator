//===- RunMutation.h - Mutation flow entry ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_RUNMUTATION_H
#define MUTATOR_RUNMUTATION_H

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/LogicalResult.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Operation.h"
#include "mlir/Pass/PassManager.h"

#include <string>

namespace llvm {
template <typename Fn> class function_ref;
}

namespace mlir::mutator {

/// Options for one mutation run.
struct MutateOptions {
  /// RNG seed driving all mutation passes.
  unsigned rngSeed = 0;
  /// Maximum committed edits per mutation strategy.
  unsigned maxSteps = 1;
};

/// Builds the mutation pass pipeline on the root pass manager. Borrowed,
/// never stored.
using BuildPipelineFn =
    llvm::function_ref<void(mlir::PassManager &, const MutateOptions &)>;

/// Parses the input as `RootOpTy` (with verification), runs the pipeline
/// built by `buildPipeline` on a pass manager anchored on `RootOpTy`, and
/// returns the printed root without a trailing newline. Not safe for
/// concurrent use; see the ownership contract in
/// Mutator/MutationRegistry.h. Returns failure when the input does not
/// parse or the pipeline fails.
template <typename RootOpTy>
llvm::FailureOr<std::string> runMutation(llvm::StringRef input,
                                         const MutateOptions &options,
                                         BuildPipelineFn buildPipeline);

extern template llvm::FailureOr<std::string>
runMutation<mlir::ModuleOp>(llvm::StringRef input, const MutateOptions &options,
                            BuildPipelineFn buildPipeline);

} // namespace mlir::mutator

#endif // MUTATOR_RUNMUTATION_H
