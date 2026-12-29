//===- Bitflip.cpp - Bitflip action lowering pass ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/FlipUtils.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/Passes.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Matchers.h"

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/TypeSwitch.h"

#include <random>
#include <utility>

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_STRATEGYBITFLIPPASS
#include "Passes/Passes.h.inc"

namespace {

// Element-wise flips materialize one attribute per element.
constexpr int64_t kMaxElementwiseDenseElements = 4096;

} // namespace

//===----------------------------------------------------------------------===//
// Flip helpers
//===----------------------------------------------------------------------===//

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

Attribute flipAttribute(Attribute attr, std::mt19937 &rng) {
  return TypeSwitch<Attribute, Attribute>(attr)
      // Keep BoolAttr first: i1 integer attributes satisfy both isa<BoolAttr>
      // (value-based classof) and isa<IntegerAttr>, so the order decides; the
      // IntegerAttr branch would rebuild them as plain IntegerAttr.
      .Case<BoolAttr>([](BoolAttr boolAttr) {
        return BoolAttr::get(boolAttr.getContext(), !boolAttr.getValue());
      })
      .Case<IntegerAttr>([&](IntegerAttr intAttr) {
        APInt value = intAttr.getValue();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, value.getBitWidth() - 1)(rng);
        return IntegerAttr::get(
            intAttr.getType(),
            value ^ APInt::getOneBitSet(value.getBitWidth(), bit));
      })
      .Case<FloatAttr>([&](FloatAttr floatAttr) {
        APFloat value = floatAttr.getValue();
        APInt bits = value.bitcastToAPInt();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, bits.getBitWidth() - 1)(rng);
        return FloatAttr::get(
            floatAttr.getType(),
            APFloat(value.getSemantics(),
                    bits ^ APInt::getOneBitSet(bits.getBitWidth(), bit)));
      })
      .Case<DenseTypedElementsAttr>(
          [&](DenseTypedElementsAttr denseAttr) -> Attribute {
            int64_t numElements = denseAttr.size();
            auto flipSplat = [&]() -> Attribute {
              Attribute value = denseAttr.getSplatValue<Attribute>();
              Attribute flipped = flipAttribute(value, rng);
              if (!flipped)
                return Attribute();
              return DenseElementsAttr::get(
                  cast<ShapedType>(denseAttr.getType()), flipped);
            };
            switch (numElements) {
            case 0:
              return Attribute();
            case 1:
              return flipSplat();
            default:
              if (denseAttr.isSplat())
                return flipSplat();
              if (numElements > kMaxElementwiseDenseElements)
                return Attribute();
              unsigned element = std::uniform_int_distribution<unsigned>(
                  0, numElements - 1)(rng);
              SmallVector<Attribute> values =
                  llvm::to_vector(denseAttr.getValues<Attribute>());
              Attribute flipped = flipAttribute(values[element], rng);
              if (!flipped)
                return Attribute();
              values[element] = flipped;
              return DenseElementsAttr::get(
                  cast<ShapedType>(denseAttr.getType()), values);
            }
          })
      .Default([](Attribute) { return Attribute(); });
}

//===----------------------------------------------------------------------===//
// Action execution.
//===----------------------------------------------------------------------===//

namespace {

/// Post-predicate: set `name` to `flipped`, restoring `original` if the
/// op invariants then fail.
bool applyFlip(Operation *op, StringAttr name, Attribute original,
               Attribute flipped) {
  op->setAttr(name, flipped);
  if (succeeded(op->getName().verifyInvariants(op)))
    return true;
  op->setAttr(name, original);
  return false;
}

/// Candidate admission for the get_attribute primitive.
bool admits(Operation *op) {
  Attribute value;
  if (!matchPattern(op, m_Constant(&value)))
    return false;
  if (!isFlipableAttribute(value))
    return false;
  // Constants may store their value under no attribute (e.g. in
  // properties); only ops with a same-valued attribute are drawable.
  return llvm::any_of(op->getAttrs(), [&](NamedAttribute attr) {
    return attr.getValue() == value;
  });
}

/// Draw one same-valued attribute of the target uniformly under the
/// plan seed; the target admits the action, so at least one exists.
NamedAttribute drawAttribute(Operation *target, std::mt19937 &rng) {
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

/// The change_attribute primitive: one seeded flip + verify + restore;
/// false when the flip does not commit.
bool changeCommitted(Operation *target, NamedAttribute drawn,
                     std::mt19937 &rng) {
  Attribute flipped = flipAttribute(drawn.getValue(), rng);
  if (!flipped)
    return false;
  return applyFlip(target, drawn.getName(), drawn.getValue(), flipped);
}

/// Resolve the action's target module from its handle chain:
/// front -> randomize -> entry.
FailureOr<ModuleOp> resolveEntryModule(BitflipOp action) {
  auto front = dyn_cast_or_null<FrontOp>(action.getOp().getDefiningOp());
  if (!front) {
    action->emitOpError("cannot resolve the target: expected a "
                        "mutate.front handle");
    return failure();
  }
  auto randomize =
      dyn_cast_or_null<RandomizeOp>(front.getList().getDefiningOp());
  if (!randomize) {
    front->emitOpError("cannot resolve the candidates: expected a "
                       "mutate.randomize list");
    return failure();
  }
  auto entry = dyn_cast_or_null<EntryOp>(randomize.getEntry().getDefiningOp());
  if (!entry) {
    randomize->emitOpError("cannot resolve the entry: expected a "
                           "mutate.entry value");
    return failure();
  }
  return cast<ModuleOp>(entry.getBody().front().front());
}

} // namespace

struct StrategyBitflipPass
    : impl::StrategyBitflipPassBase<StrategyBitflipPass> {
  using impl::StrategyBitflipPassBase<
      StrategyBitflipPass>::StrategyBitflipPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    std::mt19937 rng(static_cast<unsigned>(plan.getRngSeed()));

    SmallVector<BitflipOp> actions;
    plan.getBody().front().walk(
        [&](BitflipOp action) { actions.push_back(action); });

    for (BitflipOp action : actions) {
      FailureOr<ModuleOp> resolved = resolveEntryModule(action);
      if (mlir::failed(resolved))
        return signalPassFailure();
      ModuleOp module = *resolved;

      // The seeded shuffle that randomize declares; front takes the head.
      SmallVector<Operation *> candidates;
      module->walk([&](Operation *candidate) {
        if (candidate == module.getOperation())
          return WalkResult::advance();
        if (admits(candidate))
          candidates.push_back(candidate);
        return WalkResult::advance();
      });
      if (candidates.empty())
        continue; // Nothing to flip.
      std::shuffle(candidates.begin(), candidates.end(), rng);
      Operation *target = candidates.front();

      // Execute the action's primitive program; failure short-circuits it.
      DenseMap<Value, NamedAttribute> bindings;
      for (Operation &prim : action.getBody().front().getOperations()) {
        if (auto get = dyn_cast<GetAttributeOp>(prim)) {
          bindings.insert({get.getAttr(), drawAttribute(target, rng)});
        } else if (auto change = dyn_cast<ChangeAttributeOp>(prim)) {
          auto it = bindings.find(change.getAttr());
          if (it == bindings.end()) {
            change->emitOpError("drawn attribute is not bound by any "
                                "get_attribute");
            return signalPassFailure();
          }
          if (!changeCommitted(target, it->getSecond(), rng))
            break;
        }
      }
    }
  }
};

} // namespace mlir::mutator
