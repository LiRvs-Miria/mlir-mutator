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

    // Collect before rewriting: erasing during a walk invalidates the
    // iteration.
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

private:
  void scheduleArithLawWalk(PlanModuleOp plan) {
    EntryOp entry;
    Operation *rewrite = nullptr;
    SmallVector<ScheduleOp> slots;
    for (Operation &op : plan.getBody().front()) {
      if (auto candidate = dyn_cast<EntryOp>(op))
        entry = candidate;
      if (auto candidate = dyn_cast<RewriteOp>(op))
        rewrite = candidate.getOperation();
    }
    plan.getBody().front().walk(
        [&](ScheduleOp slot) { slots.push_back(slot); });
    if (!entry) {
      plan.emitOpError("arith-law-walk strategy requires a mutate.entry");
      return signalPassFailure();
    }

    for (ScheduleOp slot : slots)
      slot->erase();

    OpBuilder builder = rewrite
                            ? OpBuilder(rewrite)
                            : OpBuilder::atBlockEnd(&plan.getBody().front());
    SmallVector<NamedAttribute> optionAttrs = {
        NamedAttribute(builder.getStringAttr("max-steps"),
                       builder.getI64IntegerAttr(plan.getMaxSteps())),
        NamedAttribute(builder.getStringAttr("rng-seed"),
                       builder.getI64IntegerAttr(plan.getRngSeed())),
    };
    ApplyPassOp::create(builder, plan.getLoc(), entry.getResult(),
                        builder.getStringAttr("arith-law-walk-convert"),
                        DictionaryAttr::get(plan.getContext(), optionAttrs));
  }
};

} // namespace mlir::mutator
