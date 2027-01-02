//===- RunMutation.h - Mutation flow entry ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_RUNMUTATION_H
#define MUTATOR_RUNMUTATION_H

#include "Passes/Pipelines.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/LogicalResult.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/PassManager.h"

#include <string>

namespace llvm {
template <typename Fn> class function_ref;
}

namespace mlir::mutator {

/// Builds the mutation pass pipeline on the root pass manager. Borrowed,
/// never stored.
using BuildPipelineFn = llvm::function_ref<void(
    mlir::PassManager &, const MutationPipelineOptions &)>;

/// Parses `input` as `builtin.module` with verification, runs `buildPipeline`
/// with the pass verifier enabled, verifies the result, and returns the
/// printed module without a trailing newline. If `changed` is non-null, sets
/// it to whether the result differs from `input` after canonical printing
/// (ignoring formatting and trailing newlines). Serialized access only; see
/// Mutator/MutationRegistry.h.
llvm::FailureOr<std::string> runMutation(llvm::StringRef input,
                                         const MutationPipelineOptions &options,
                                         BuildPipelineFn buildPipeline,
                                         bool *changed = nullptr);

} // namespace mlir::mutator

#endif // MUTATOR_RUNMUTATION_H
