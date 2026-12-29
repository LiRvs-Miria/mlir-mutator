//===- FlipUtils.h - Flip helpers ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_FLIPUTILS_H
#define MUTATOR_FLIPUTILS_H

#include "mlir/IR/Attributes.h"

#include <random>

namespace mlir::mutator {

/// Whether flipAttribute can mutate this attribute at all.
bool isFlipableAttribute(Attribute attr);

/// Draw one seeded flip of `attr`; null when the kind admits no flip.
Attribute flipAttribute(Attribute attr, std::mt19937 &rng);

} // namespace mlir::mutator

#endif // MUTATOR_FLIPUTILS_H
