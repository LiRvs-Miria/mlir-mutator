//===- Bitflip.cpp - Bitflip action lowering pass ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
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

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_STRATEGYBITFLIPPASS
#include "Passes/Passes.h.inc"

namespace {

/// Draw one seeded flip of `attr`; null when the kind admits no flip.
/// The drawn attribute is admitted, so the dense bounds hold.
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
            if (denseAttr.isSplat()) {
              Attribute flipped =
                  flipAttribute(denseAttr.getSplatValue<Attribute>(), rng);
              if (!flipped)
                return Attribute();
              return DenseElementsAttr::get(
                  cast<ShapedType>(denseAttr.getType()), flipped);
            }
            unsigned element = std::uniform_int_distribution<unsigned>(
                0, denseAttr.size() - 1)(rng);
            SmallVector<Attribute> values =
                llvm::to_vector(denseAttr.getValues<Attribute>());
            Attribute flipped = flipAttribute(values[element], rng);
            if (!flipped)
              return Attribute();
            values[element] = flipped;
            return DenseElementsAttr::get(cast<ShapedType>(denseAttr.getType()),
                                          values);
          })
      .Default([](Attribute) { return Attribute(); });
}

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

/// Runtime bindings of the plan's SSA values while the interpreter walks
/// the plan block.
struct Interpreter {
  explicit Interpreter(std::mt19937 &rng) : rng(rng) {}

  std::mt19937 &getRng() { return rng; }

  DenseMap<Value, ModuleOp> entries;
  DenseMap<Value, SmallVector<Operation *>> lists;
  DenseMap<Value, uint64_t> steps;
  DenseMap<Value, Operation *> opHandles;

private:
  std::mt19937 &rng;
};

/// Executes the action's primitive program against the bound target; a
/// failed primitive short-circuits the action. Returns false when a
/// malformed program needs the pass to fail.
bool executeAction(BitflipOp action, Operation *target, Interpreter &interp) {
  DenseMap<Value, NamedAttribute> bindings;
  for (Operation &prim : action.getBody().front().getOperations()) {
    if (auto get = dyn_cast<GetAttributeOp>(prim)) {
      bindings.insert({get.getAttr(), drawAttribute(target, interp.getRng())});
    } else if (auto change = dyn_cast<ChangeAttributeOp>(prim)) {
      auto it = bindings.find(change.getAttr());
      if (it == bindings.end()) {
        change->emitOpError("drawn attribute is not bound by any "
                            "get_attribute");
        return false;
      }
      if (!changeCommitted(target, it->getSecond(), interp.getRng()))
        break;
    }
  }
  return true;
}

} // namespace

struct StrategyBitflipPass
    : impl::StrategyBitflipPassBase<StrategyBitflipPass> {
  using impl::StrategyBitflipPassBase<
      StrategyBitflipPass>::StrategyBitflipPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    std::mt19937 rng(static_cast<unsigned>(plan.getRngSeed()));
    Interpreter interp(rng);

    for (Operation &op : plan.getBody().front().getOperations()) {
      if (auto entry = dyn_cast<EntryOp>(op)) {
        interp.entries[entry.getResult()] =
            cast<ModuleOp>(entry.getBody().front().front());
        continue;
      }

      if (auto randomize = dyn_cast<RandomizeOp>(op)) {
        auto entryIt = interp.entries.find(randomize.getEntry());
        if (entryIt == interp.entries.end()) {
          randomize->emitOpError("entry is not bound");
          return signalPassFailure();
        }
        ModuleOp module = entryIt->getSecond();
        SmallVector<Operation *> candidates;
        module->walk([&](Operation *candidate) {
          if (candidate == module.getOperation())
            return WalkResult::advance();
          if (BitflipOp::admits(candidate))
            candidates.push_back(candidate);
          return WalkResult::advance();
        });
        std::shuffle(candidates.begin(), candidates.end(), interp.getRng());
        interp.lists[randomize.getOpList()] = std::move(candidates);
        continue;
      }

      if (auto maxSteps = dyn_cast<MaxStepsOp>(op)) {
        interp.steps[maxSteps.getResult()] = plan.getMaxSteps();
        continue;
      }

      if (auto forEach = dyn_cast<ForEachOp>(op)) {
        auto listIt = interp.lists.find(forEach.getList());
        if (listIt == interp.lists.end()) {
          forEach->emitOpError("candidates are not bound");
          return signalPassFailure();
        }
        auto stepsIt = interp.steps.find(forEach.getBound());
        if (stepsIt == interp.steps.end()) {
          forEach->emitOpError("bound is not materialized from the plan");
          return signalPassFailure();
        }
        SmallVector<Operation *> &list = listIt->getSecond();
        unsigned bound = std::min<uint64_t>(stepsIt->getSecond(), list.size());
        Block &body = forEach.getBody().front();
        for (unsigned i = 0; i < bound; ++i) {
          interp.opHandles[body.getArgument(0)] = list[i];
          for (Operation &bodyOp : body.getOperations()) {
            if (auto action = dyn_cast<BitflipOp>(bodyOp)) {
              auto handleIt = interp.opHandles.find(action.getOp());
              if (handleIt == interp.opHandles.end()) {
                action->emitOpError("target is not bound");
                return signalPassFailure();
              }
              if (!executeAction(action, handleIt->getSecond(), interp))
                return signalPassFailure();
            }
          }
        }
        interp.lists[forEach.getExecuted()] =
            SmallVector<Operation *>(list.begin(), list.begin() + bound);
        continue;
      }

      // `rewrite` and `check_mutated` are bookkeeping ops; their
      // realization (digest gating) lands with the result plumbing.
    }
  }
};

} // namespace mlir::mutator
