//===- MutationDriverMain.h - Shared driver main ----------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//
//
// The shared driver machinery behind the per-target CLIs.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATIONDRIVERMAIN_H
#define MUTATOR_MUTATIONDRIVERMAIN_H

#include "Mutator/RunMutation.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/CommandLine.h"

#include <optional>

namespace mlir::mutator {

/// A target's mutation entry.
using MutateEntry = llvm::function_ref<llvm::FailureOr<std::string>(
    llvm::StringRef, const MutateOptions &)>;

/// The shared driver option category.
llvm::cl::OptionCategory &mutatorDriverOptions();

/// Declares --mutator-stats in the given category and arranges for the
/// aggregated line to print at process exit when the flag is set.
void enableStatsPrinting(llvm::cl::OptionCategory &cat);

/// Handles --print-mutation-registry. Returns true when the invocation
/// is fully handled by the flag.
bool mutationDriverPrintRegistry();

/// Runs the entry over every input file in --mutate mode. Returns the
/// process exit code, or nullopt when the mode is off and the tool may
/// run its own fallback.
std::optional<int> mutationDriverRunMutate(int argc, char **argv,
                                           llvm::StringRef toolName,
                                           MutateEntry entry);

} // namespace mlir::mutator

#endif // MUTATOR_MUTATIONDRIVERMAIN_H
