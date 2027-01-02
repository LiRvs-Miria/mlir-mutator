//===- Implement.cpp - Plan scheduling -------------------------*- C++ -*-===//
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

#include "llvm/ADT/SmallVector.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEIMPLEMENTPASS
#include "Passes/Passes.h.inc"

struct MutateImplementPass
    : impl::MutateImplementPassBase<MutateImplementPass> {
  using impl::MutateImplementPassBase<
      MutateImplementPass>::MutateImplementPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    // Keep hand-written slot-based bitflip plans on their existing scaffold.
    if (strategy.getValue() == SchedulingStrategy::Bitflip &&
        hasNonEntryTopLevelOp(plan)) {
      rewriteScheduleSlots(plan);
      return;
    }
    emitRecipe(plan);
  }

private:
  static bool hasNonEntryTopLevelOp(PlanModuleOp plan) {
    for (Operation &op : plan.getBody().front())
      if (!isa<EntryOp>(op))
        return true;
    return false;
  }

  static void rewriteScheduleSlots(PlanModuleOp plan) {
    SmallVector<ScheduleOp> slots;
    plan.getBody().front().walk(
        [&](ScheduleOp slot) { slots.push_back(slot); });
    for (ScheduleOp slot : slots) {
      OpBuilder builder(slot);
      auto action = BitflipOp::create(builder, slot.getLoc(),
                                      slot.getResult().getType(), slot.getOp());
      slot.getResult().replaceAllUsesWith(action.getResult());
      slot->erase();
    }
  }

  void emitRecipe(PlanModuleOp plan) {
    StringRef recipeName =
        strategy.getValue() == SchedulingStrategy::ArithLawWalk
            ? "arith-law-walk"
            : "bitflip";
    Block &body = plan.getBody().front();
    EntryOp entry;
    CheckMutatedOp check;
    SmallVector<ScheduleOp> slots;
    SmallVector<RewriteOp> rewrites;
    SmallVector<ForEachOp> loops;
    SmallVector<MaxStepsOp> maxStepsOps;
    SmallVector<RandomizeOp> randomizes;

    for (Operation &op : body) {
      if (auto candidate = dyn_cast<EntryOp>(op))
        entry = candidate;
      if (auto candidate = dyn_cast<CheckMutatedOp>(op))
        check = candidate;
      if (auto candidate = dyn_cast<RewriteOp>(op))
        rewrites.push_back(candidate);
      if (auto candidate = dyn_cast<ForEachOp>(op))
        loops.push_back(candidate);
      if (auto candidate = dyn_cast<MaxStepsOp>(op))
        maxStepsOps.push_back(candidate);
      if (auto candidate = dyn_cast<RandomizeOp>(op))
        randomizes.push_back(candidate);
    }
    body.walk([&](ScheduleOp slot) { slots.push_back(slot); });
    if (!entry) {
      plan.emitOpError(Twine(recipeName) + " strategy requires a mutate.entry");
      return signalPassFailure();
    }

    for (ScheduleOp slot : slots)
      slot->erase();

    OpBuilder builder = check ? OpBuilder(check) : OpBuilder::atBlockEnd(&body);
    ApplyPassOp::create(builder, plan.getLoc(), entry.getResult(),
                        builder.getStringAttr(recipeName));
    if (check) {
      check.getMutatedMutable().assign(entry.getResult());
      check.getOriginalMutable().assign(entry.getResult());
    } else {
      CheckMutatedOp::create(builder, plan.getLoc(),
                             ResultType::get(plan.getContext()),
                             entry.getResult(), entry.getResult());
    }

    // Erase scaffold pieces left unused once the recipe targets the entry
    // directly; leave plan ops that still have uses or non-empty bodies.
    for (RewriteOp rewrite : rewrites)
      if (rewrite.use_empty())
        rewrite.erase();
    for (ForEachOp forEach : loops)
      if (forEach.use_empty() &&
          forEach.getBody().front().getOperations().empty())
        forEach.erase();
    for (MaxStepsOp maxSteps : maxStepsOps)
      if (maxSteps.use_empty())
        maxSteps.erase();
    for (RandomizeOp randomize : randomizes)
      if (randomize.use_empty())
        randomize.erase();
  }
};

} // namespace mlir::mutator
