//===- BitflipUtils.h - Bitflip strategy flip helpers ---------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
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
