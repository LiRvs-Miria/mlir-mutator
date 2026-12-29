//===- StrategyOps.cpp - Strategy dialect ops ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

#include "mlir/IR/Matchers.h"

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/TypeSwitch.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"

#include <random>

using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Strategy/StrategyOps.cpp.inc"

namespace mlir::mutator {

namespace {

// Element-wise flips materialize one attribute per element.
constexpr int64_t kMaxElementwiseDenseElements = 4096;

/// Whether a seeded flip can apply to `attr` at all; the gate of the
/// get_attribute pre-predicate.
bool isFlipableAttribute(mlir::Attribute attr) {
  if (mlir::isa<mlir::IntegerAttr, mlir::FloatAttr>(attr))
    return true;
  if (auto denseAttr = mlir::dyn_cast<mlir::DenseTypedElementsAttr>(attr)) {
    int64_t numElements = denseAttr.size();
    if (numElements == 0)
      return false;
    return denseAttr.isSplat() || numElements <= kMaxElementwiseDenseElements;
  }
  return false;
}

/// Draw one seeded flip of `attr`; null when the kind admits no flip.
mlir::Attribute flipAttribute(mlir::Attribute attr, std::mt19937 &rng) {
  return TypeSwitch<mlir::Attribute, mlir::Attribute>(attr)
      // Keep BoolAttr first: i1 integer attributes satisfy both isa<BoolAttr>
      // (value-based classof) and isa<IntegerAttr>, so the order decides; the
      // IntegerAttr branch would rebuild them as plain IntegerAttr.
      .Case<mlir::BoolAttr>([](mlir::BoolAttr boolAttr) {
        return mlir::BoolAttr::get(boolAttr.getContext(), !boolAttr.getValue());
      })
      .Case<mlir::IntegerAttr>([&](mlir::IntegerAttr intAttr) {
        llvm::APInt value = intAttr.getValue();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, value.getBitWidth() - 1)(rng);
        return mlir::IntegerAttr::get(
            intAttr.getType(),
            value ^ llvm::APInt::getOneBitSet(value.getBitWidth(), bit));
      })
      .Case<mlir::FloatAttr>([&](mlir::FloatAttr floatAttr) {
        llvm::APFloat value = floatAttr.getValue();
        llvm::APInt bits = value.bitcastToAPInt();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, bits.getBitWidth() - 1)(rng);
        return mlir::FloatAttr::get(
            floatAttr.getType(),
            llvm::APFloat(
                value.getSemantics(),
                bits ^ llvm::APInt::getOneBitSet(bits.getBitWidth(), bit)));
      })
      .Case<mlir::DenseTypedElementsAttr>(
          [&](mlir::DenseTypedElementsAttr denseAttr) -> mlir::Attribute {
            int64_t numElements = denseAttr.size();
            auto flipSplat = [&]() -> mlir::Attribute {
              mlir::Attribute value =
                  denseAttr.getSplatValue<mlir::Attribute>();
              mlir::Attribute flipped = flipAttribute(value, rng);
              if (!flipped)
                return mlir::Attribute();
              return mlir::DenseElementsAttr::get(
                  mlir::cast<mlir::ShapedType>(denseAttr.getType()), flipped);
            };
            switch (numElements) {
            case 0:
              return mlir::Attribute();
            case 1:
              return flipSplat();
            default:
              if (denseAttr.isSplat())
                return flipSplat();
              if (numElements > kMaxElementwiseDenseElements)
                return mlir::Attribute();
              unsigned element = std::uniform_int_distribution<unsigned>(
                  0, numElements - 1)(rng);
              llvm::SmallVector<mlir::Attribute> values =
                  llvm::to_vector(denseAttr.getValues<mlir::Attribute>());
              mlir::Attribute flipped = flipAttribute(values[element], rng);
              if (!flipped)
                return mlir::Attribute();
              values[element] = flipped;
              return mlir::DenseElementsAttr::get(
                  mlir::cast<mlir::ShapedType>(denseAttr.getType()), values);
            }
          })
      .Default([](mlir::Attribute) { return mlir::Attribute(); });
}

/// Post-predicate: set `name` to `flipped`, restoring `original` if the
/// op invariants then fail.
bool applyFlip(mlir::Operation *op, mlir::StringAttr name,
               mlir::Attribute original, mlir::Attribute flipped) {
  op->setAttr(name, flipped);
  if (mlir::succeeded(op->getName().verifyInvariants(op)))
    return true;
  op->setAttr(name, original);
  return false;
}

} // namespace

//===----------------------------------------------------------------------===//
// Primitive execution semantics.
//===----------------------------------------------------------------------===//

bool GetAttributeOp::admits(mlir::Operation *target) {
  mlir::Attribute value;
  if (!mlir::matchPattern(target, mlir::m_Constant(&value)))
    return false;
  if (!isFlipableAttribute(value))
    return false;
  // Constants may store their value under no attribute (e.g. in
  // properties); only ops with a same-valued attribute are drawable.
  return llvm::any_of(target->getAttrs(), [&](mlir::NamedAttribute attr) {
    return attr.getValue() == value;
  });
}

llvm::FailureOr<mlir::NamedAttribute>
GetAttributeOp::execute(mlir::Operation *target, std::mt19937 &rng) {
  if (!admits(target))
    return llvm::failure();
  mlir::Attribute value;
  matchPattern(target, mlir::m_Constant(&value));
  llvm::SmallVector<mlir::NamedAttribute> same;
  for (mlir::NamedAttribute attr : target->getAttrs())
    if (attr.getValue() == value)
      same.push_back(attr);
  unsigned idx =
      std::uniform_int_distribution<unsigned>(0, same.size() - 1)(rng);
  return same[idx];
}

bool ChangeAttributeOp::execute(mlir::Operation *target,
                                mlir::NamedAttribute drawn, std::mt19937 &rng) {
  mlir::Attribute flipped = flipAttribute(drawn.getValue(), rng);
  if (!flipped)
    return false;
  return applyFlip(target, drawn.getName(), drawn.getValue(), flipped);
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
