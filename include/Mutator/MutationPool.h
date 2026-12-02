//===- MutationPool.h - Process-wide mutation pool -------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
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
