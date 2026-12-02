//===- Mutate.h - Mutator adapter core -----------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATE_H
#define MUTATOR_MUTATE_H

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/LogicalResult.h"

#include <string>

namespace mlir::mutator {

llvm::FailureOr<std::string> mutate(llvm::StringRef input,
                                    unsigned mutationRngSeed);

} // namespace mlir::mutator

#endif // MUTATOR_MUTATE_H
