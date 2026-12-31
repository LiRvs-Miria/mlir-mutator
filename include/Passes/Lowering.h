//===- Lowering.h - Attribute primitive lowering ----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_PASSES_LOWERING_H
#define MUTATOR_PASSES_LOWERING_H

#include "mlir/IR/Attributes.h"

#include "llvm/Support/LogicalResult.h"

#include <random>

namespace mlir {
class Operation;
} // namespace mlir

namespace mlir::mutator {

/// Whether a seeded flip can draw a value attribute from `target`.
bool admitsGetAttribute(Operation *target);

/// Pre-predicate plus seeded draw; failure when `target` does not admit.
llvm::FailureOr<NamedAttribute> executeGetAttribute(Operation *target,
                                                    std::mt19937 &rng);

/// Seeded flip plus invariant check and restore; false when not committed.
bool executeChangeAttribute(Operation *target, NamedAttribute drawn,
                            std::mt19937 &rng);

} // namespace mlir::mutator

#endif // MUTATOR_PASSES_LOWERING_H
