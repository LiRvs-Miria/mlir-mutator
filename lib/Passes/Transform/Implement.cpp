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

    // Collect before rewriting: erasing during a walk invalidates the
    // iteration.
    SmallVector<ScheduleOp> slots;
    plan.getBody().front().walk(
        [&](ScheduleOp slot) { slots.push_back(slot); });

    for (ScheduleOp slot : slots) {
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
    }
  }
};

} // namespace mlir::mutator
