//===- Transform.h - Mutation transform pass ------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_TRANSFORM_H
#define MUTATOR_TRANSFORM_H

#include "mlir/Pass/Pass.h"

#include <memory>

namespace mlir::mutator {

class TransformPass;

std::unique_ptr<Pass> createTransformPass(unsigned mutationRngSeed);

} // namespace mlir::mutator

#endif // MUTATOR_TRANSFORM_H
