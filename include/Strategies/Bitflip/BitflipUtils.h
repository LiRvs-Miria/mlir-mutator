//===- BitflipUtils.h - Bitflip strategy flip helpers ---------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_STRATEGIES_BITFLIPUTILS_H
#define MUTATOR_STRATEGIES_BITFLIPUTILS_H

#include "mlir/IR/Attributes.h"

#include <random>

namespace mlir::mutator {

/// Whether flipAttribute can mutate this attribute; drives the pool gate.
bool isFlipableAttribute(Attribute attr);

Attribute flipAttribute(Attribute attr, std::mt19937 &rng);

} // namespace mlir::mutator

#endif // MUTATOR_STRATEGIES_BITFLIPUTILS_H
