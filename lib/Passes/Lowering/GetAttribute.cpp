//===- GetAttribute.cpp - Get-attribute primitive lowering ------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Lowering.h"

#include "mlir/IR/Matchers.h"
#include "mlir/IR/Operation.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"

#include <random>

using namespace mlir;
using namespace mlir::mutator;

namespace {

// Element-wise flips materialize one attribute per element.
constexpr int64_t kMaxElementwiseDenseElements = 4096;

/// Whether a seeded flip can apply to `attr` at all.
bool isFlipableAttribute(Attribute attr) {
  if (isa<IntegerAttr, FloatAttr>(attr))
    return true;
  if (auto denseAttr = dyn_cast<DenseTypedElementsAttr>(attr)) {
    int64_t numElements = denseAttr.size();
    if (numElements == 0)
      return false;
    return denseAttr.isSplat() || numElements <= kMaxElementwiseDenseElements;
  }
  return false;
}

} // namespace

namespace mlir::mutator {

bool admitsGetAttribute(Operation *target) {
  Attribute value;
  if (!matchPattern(target, m_Constant(&value)))
    return false;
  if (!isFlipableAttribute(value))
    return false;
  // Constants may store their value under no attribute (e.g. in
  // properties); only ops with a same-valued attribute are drawable.
  return llvm::any_of(target->getAttrs(), [&](NamedAttribute attr) {
    return attr.getValue() == value;
  });
}

llvm::FailureOr<NamedAttribute> executeGetAttribute(Operation *target,
                                                    std::mt19937 &rng) {
  if (!admitsGetAttribute(target))
    return failure();
  Attribute value;
  matchPattern(target, m_Constant(&value));
  SmallVector<NamedAttribute> same = llvm::to_vector(
      llvm::make_filter_range(target->getAttrs(), [&](NamedAttribute attr) {
        return attr.getValue() == value;
      }));
  unsigned idx =
      std::uniform_int_distribution<unsigned>(0, same.size() - 1)(rng);
  return same[idx];
}

} // namespace mlir::mutator
