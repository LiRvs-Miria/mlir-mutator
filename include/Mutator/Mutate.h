//===- Mutate.h - MLIR target mutation entry --------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATE_H
#define MUTATOR_MUTATE_H

#include "Mutator/RunMutation.h"

namespace mlir::mutator {

/// Mutates one fuzzing input and returns the result as plain MLIR text.
/// Not safe for concurrent use; see the ownership contract in
/// Mutator/MutationRegistry.h. Returns failure when the input does not parse.
llvm::FailureOr<std::string> mutate(llvm::StringRef input,
                                    const MutateOptions &options);

} // namespace mlir::mutator

#endif // MUTATOR_MUTATE_H
