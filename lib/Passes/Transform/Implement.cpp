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
    if (strategy.getValue() == SchedulingStrategy::ArithLawWalk) {
      scheduleArithLawWalk(plan);
      return;
    }
    scheduleBitflip(plan);
  }

private:
  static ScheduleOp buildCandidateScaffold(PlanModuleOp plan, EntryOp entry) {
    Block &body = plan.getBody().front();
    OpBuilder builder = OpBuilder::atBlockEnd(&body);
    MLIRContext *context = plan.getContext();
    Location loc = plan.getLoc();

    auto randomize = RandomizeOp::create(builder, loc, OpListType::get(context),
                                         entry.getResult());
    auto maxSteps = MaxStepsOp::create(builder, loc, builder.getI64Type());
    auto forEach =
        ForEachOp::create(builder, loc, OpListType::get(context),
                          randomize.getOpList(), maxSteps.getSteps());
    Block &forEachBody = forEach.getBody().emplaceBlock();
    BlockArgument target = forEachBody.addArgument(OpType::get(context), loc);
    // The slot consumes the iteration handle, which only dominates inside
    // the for_each body.
    OpBuilder loopBuilder = OpBuilder::atBlockEnd(&forEachBody);
    auto slot =
        ScheduleOp::create(loopBuilder, loc, OpType::get(context), target);
    auto rewrite = RewriteOp::create(builder, loc, EntryType::get(context),
                                     forEach.getExecuted(), entry.getResult());
    CheckMutatedOp::create(builder, loc, ResultType::get(context),
                           rewrite.getResult(), entry.getResult());
    return slot;
  }

  void scheduleBitflip(PlanModuleOp plan) {
    SmallVector<ScheduleOp> slots;
    plan.getBody().front().walk(
        [&](ScheduleOp slot) { slots.push_back(slot); });

    if (slots.empty()) {
      EntryOp entry;
      bool hasNonEntryOp = false;
      for (Operation &op : plan.getBody().front()) {
        if (auto candidate = dyn_cast<EntryOp>(op)) {
          if (!entry)
            entry = candidate;
        } else {
          hasNonEntryOp = true;
        }
      }
      if (!hasNonEntryOp) {
        if (!entry) {
          plan.emitOpError("bitflip strategy requires a mutate.entry");
          return signalPassFailure();
        }
        slots.push_back(buildCandidateScaffold(plan, entry));
      }
    }

    for (ScheduleOp slot : slots) {
      OpBuilder builder(slot);
      auto action = BitflipOp::create(builder, slot.getLoc(),
                                      slot.getResult().getType(), slot.getOp());
      slot.getResult().replaceAllUsesWith(action.getResult());
      slot->erase();
    }
  }

  void scheduleArithLawWalk(PlanModuleOp plan) {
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
      plan.emitOpError("arith-law-walk strategy requires a mutate.entry");
      return signalPassFailure();
    }

    for (ScheduleOp slot : slots)
      slot->erase();

    OpBuilder builder = check ? OpBuilder(check) : OpBuilder::atBlockEnd(&body);
    SmallVector<NamedAttribute> optionAttrs = {
        NamedAttribute(builder.getStringAttr("max-steps"),
                       builder.getI64IntegerAttr(plan.getMaxSteps())),
        NamedAttribute(builder.getStringAttr("rng-seed"),
                       builder.getI64IntegerAttr(plan.getRngSeed())),
    };
    ApplyPassOp::create(builder, plan.getLoc(), entry.getResult(),
                        builder.getStringAttr("arith-law-walk-convert"),
                        DictionaryAttr::get(plan.getContext(), optionAttrs));
    if (check) {
      check.getMutatedMutable().assign(entry.getResult());
    } else {
      CheckMutatedOp::create(builder, plan.getLoc(),
                             ResultType::get(plan.getContext()),
                             entry.getResult(), entry.getResult());
    }

    // Erase scaffold pieces left unused once the recipe targets the entry
    // directly; leave any user ops with remaining uses or non-empty bodies.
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
