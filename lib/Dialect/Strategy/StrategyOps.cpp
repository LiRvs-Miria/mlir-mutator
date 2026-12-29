//===- StrategyOps.cpp - Strategy dialect ops ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

#include "Dialect/Mutate/MutateOps.h"

#include "mlir/IR/Matchers.h"

#include "llvm/ADT/SmallVector.h"

using namespace mlir;
using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Strategy/StrategyOps.cpp.inc"

namespace mlir::mutator {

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

//===----------------------------------------------------------------------===//
// Bitflip verification and admission.
//===----------------------------------------------------------------------===//

LogicalResult BitflipOp::verify() {
  // Target selection happens at execution time; the verifier can only
  // check the handle chain shape.
  auto front = dyn_cast_or_null<FrontOp>(getOp().getDefiningOp());
  if (!front)
    return emitOpError("requires a mutate.front handle");
  auto randomize =
      dyn_cast_or_null<RandomizeOp>(front.getList().getDefiningOp());
  if (!randomize)
    return front.emitOpError("requires a mutate.randomize list");
  if (!isa_and_nonnull<EntryOp>(randomize.getEntry().getDefiningOp()))
    return randomize.emitOpError("requires a mutate.entry value");
  return success();
}

bool BitflipOp::admits(Operation *target) {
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

//===----------------------------------------------------------------------===//
// Memory effects: reads and writes on the handles, an unassociated write
// for the payload (after the transform dialect).
//===----------------------------------------------------------------------===//

void BitflipOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
  effects.emplace_back(MemoryEffects::Write::get());
}

void GetAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
}

void ChangeAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Read::get(), &getAttrMutable());
  effects.emplace_back(MemoryEffects::Write::get());
}

} // namespace mlir::mutator
