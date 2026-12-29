//===- MutationDriverMain.h - Shared driver main ----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The shared driver machinery behind the per-target CLIs. The cl flags are
// owned by each tool (they are that tool's dedicated options); the values
// flow into the machinery as arguments.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATIONDRIVERMAIN_H
#define MUTATOR_MUTATIONDRIVERMAIN_H

#include "Mutator/RunMutation.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/CommandLine.h"

namespace mlir::mutator {

/// A target's mutation entry.
using MutateEntry = llvm::function_ref<llvm::FailureOr<std::string>(
    llvm::StringRef, const MutateOptions &)>;

/// The shared driver option category.
llvm::cl::OptionCategory &mutatorDriverOptions();

/// Declares --mutator-stats in the given category and arranges for the
/// aggregated line to print at process exit when the flag is set.
void enableStatsPrinting(llvm::cl::OptionCategory &cat);

/// Prints the mutation registry, one operation name per line.
void mutationDriverPrintRegistry();

/// Runs the entry over every input file. Returns the process exit code.
/// The options carry the tool's flag values for the entry.
int mutationDriverRunMutate(int argc, char **argv, llvm::StringRef toolName,
                            MutateEntry entry, const MutateOptions &options);

} // namespace mlir::mutator

#endif // MUTATOR_MUTATIONDRIVERMAIN_H
