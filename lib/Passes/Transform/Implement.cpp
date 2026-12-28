//===- Implement.cpp - Plan scheduling and execution -----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/Passes.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Matchers.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SHA1.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <random>

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEIMPLEMENTPASS
#include "Passes/Passes.h.inc"

namespace {

/// Runtime value of one plan SSA name bound to an entry.
struct EntryValue {
  std::string hash;
  ModuleOp module;
};

/// Runtime binding of one strategy attribute handle.
struct AttrBinding {
  StringAttr name;
  Attribute original;
};

/// Canonical digest of the working copy. The `hash` attribute on an entry
/// op is corpus provenance (digest of the original input bytes) and is not
/// comparable across entries; change detection always re-digests bodies.
std::string bodyDigest(ModuleOp module) {
  std::string printed;
  llvm::raw_string_ostream os(printed);
  module.print(os);
  llvm::SHA1 sha;
  sha.update(printed);
  return llvm::toHex(sha.final());
}

class Interpreter {
public:
  explicit Interpreter(unsigned seed) : rng(seed) {}

  /// Short-circuit: stop the plan, yield an empty result.
  void fail() { failed = true; }
  bool isFailed() const { return failed; }

  EntryValue &entry(Value value) { return entryValues[value]; }
  Operation *opHandle(Value value) { return opValues.lookup(value); }
  SmallVector<Operation *> &opList(Value value) { return opListValues[value]; }
  void bindOp(Value value, Operation *op) { opValues[value] = op; }
  AttrBinding &attr(Value value) { return attrValues[value]; }

  std::mt19937 &getRng() { return rng; }

private:
  std::mt19937 rng;
  bool failed = false;
  DenseMap<Value, EntryValue> entryValues;
  DenseMap<Value, Operation *> opValues;
  DenseMap<Value, SmallVector<Operation *>> opListValues;
  DenseMap<Value, AttrBinding> attrValues;
};

/// Candidate admission: the pre-predicates of the action ops scheduled
/// into the plan; vacuously all operations when no action is scheduled.
bool admits(Operation *op, bool planUsesBitflip) {
  return !planUsesBitflip || GetAttributeOp::admits(op);
}

bool planUsesBitflip(PlanModuleOp plan) {
  bool uses = false;
  plan.getBody().front().walk([&](BitflipOp) {
    uses = true;
    return WalkResult::interrupt();
  });
  return uses;
}

} // namespace

struct MutateImplementPass
    : impl::MutateImplementPassBase<MutateImplementPass> {
  using impl::MutateImplementPassBase<
      MutateImplementPass>::MutateImplementPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    Interpreter interp(static_cast<unsigned>(plan.getRngSeed()));

    Region &body = plan.getBody();

    // Scheduling: the strategy choice is hardcoded until scheduling
    // grows its own selection (feedback-driven passes later may replace
    // the slot ahead of this pass).
    body.front().walk([&](ScheduleOp slot) {
      OpBuilder builder(slot);
      auto action = BitflipOp::create(builder, slot.getLoc(),
                                      slot.getResult().getType(), slot.getOp());
      Block &actionBody = action.getBody().emplaceBlock();
      OpBuilder actionBuilder = OpBuilder::atBlockEnd(&actionBody);
      auto get = GetAttributeOp::create(actionBuilder, slot.getLoc(),
                                        AttrType::get(builder.getContext()),
                                        slot.getOp());
      ChangeAttributeOp::create(actionBuilder, slot.getLoc(), slot.getOp(),
                                get.getAttr());
      slot.getResult().replaceAllUsesWith(action.getResult());
      slot->erase();
      return WalkResult::interrupt();
    });

    bool usesBitflip = planUsesBitflip(plan);
    for (Operation &op : body.front().getOperations()) {
      if (interp.isFailed())
        break;

      if (auto entry = dyn_cast<EntryOp>(op)) {
        auto module = cast<ModuleOp>(entry.getBody().front().front());
        interp.entry(entry.getEntry()) = {bodyDigest(module), module};
        continue;
      }

      if (auto randomize = dyn_cast<RandomizeOp>(op)) {
        EntryValue &src = interp.entry(randomize.getEntry());
        SmallVector<Operation *> candidates;
        src.module->walk([&](Operation *candidate) {
          if (candidate == src.module.getOperation())
            return WalkResult::advance();
          if (admits(candidate, usesBitflip))
            candidates.push_back(candidate);
          return WalkResult::advance();
        });
        std::shuffle(candidates.begin(), candidates.end(), interp.getRng());
        interp.opList(randomize.getOpList()) = std::move(candidates);
        continue;
      }

      if (auto front = dyn_cast<FrontOp>(op)) {
        SmallVector<Operation *> &list = interp.opList(front.getList());
        if (list.empty()) {
          interp.fail();
          break;
        }
        interp.bindOp(front.getResult(), list.front());
        continue;
      }

      if (auto action = dyn_cast<BitflipOp>(op)) {
        Operation *target = interp.opHandle(action.getOp());
        if (!target) {
          interp.fail();
          break;
        }
        // Execute the action's primitive program against the target.
        bool committed = true;
        for (Operation &prim : action.getBody().front().getOperations()) {
          if (auto get = dyn_cast<GetAttributeOp>(prim)) {
            auto drawn = get.execute(target, interp.getRng());
            if (llvm::failed(drawn)) {
              committed = false;
              break;
            }
            interp.attr(get.getAttr()) = {drawn->getName(), drawn->getValue()};
          } else if (auto change = dyn_cast<ChangeAttributeOp>(prim)) {
            AttrBinding &binding = interp.attr(change.getAttr());
            if (!change.execute(target, {binding.name, binding.original},
                                interp.getRng())) {
              committed = false;
              break;
            }
          }
        }
        if (!committed) {
          interp.fail();
          break;
        }
        continue;
      }

      if (auto rewrite = dyn_cast<RewriteOp>(op)) {
        EntryValue &src = interp.entry(rewrite.getEntry());
        // The target was already mutated in place; realization is the
        // in-place update plus a fresh digest (functional new value).
        (void)interp.opHandle(rewrite.getOp());
        interp.entry(rewrite.getResult()) = {bodyDigest(src.module),
                                             src.module};
        continue;
      }

      if (auto check = dyn_cast<CheckMutatedOp>(op)) {
        // Empty result on hash equality: nothing was committed. The plan
        // ends at the result either way; the driver prints the working
        // copy, which equals the input when nothing was committed.
        break;
      }
    }
  }
};

} // namespace mlir::mutator
