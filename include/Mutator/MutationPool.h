//===- MutationPool.h - Process-wide mutation pool -------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//
//
// Ownership contract for the mutator's process-wide state:
//
// - One MLIRContext per process, built by mutationContext() on first use.
//   It lives until process exit and is never destructed, so its address is
//   stable for the lifetime of the process. It must not be called during
//   the static initialization of other globals.
// - Multithreading is disabled on it. mutate() and everything in this
//   header are not safe for concurrent use; callers must serialize.
// - mutationContext() returns a non-const reference because MLIR building
//   and parsing APIs require one; do not treat mutability as permission to
//   reconfigure the shared context.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATIONPOOL_H
#define MUTATOR_MUTATIONPOOL_H

#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"

#include <string>
#include <vector>

namespace mlir::mutator {

MLIRContext &mutationContext();

const std::vector<std::string> &mutationPool();

} // namespace mlir::mutator

#endif // MUTATOR_MUTATIONPOOL_H
