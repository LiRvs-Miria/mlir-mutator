//===- Bitflip.cpp - Bitflip action conversion ------------------*- C++ -*-===//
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

#define GEN_PASS_DEF_STRATEGYBITFLIPCONVERTPASS
#include "Passes/Passes.h.inc"

struct StrategyBitflipConvertPass
    : impl::StrategyBitflipConvertPassBase<StrategyBitflipConvertPass> {
  using impl::StrategyBitflipConvertPassBase<
      StrategyBitflipConvertPass>::StrategyBitflipConvertPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();

    SmallVector<BitflipOp> actions;
    plan.getBody().front().walk(
        [&](BitflipOp action) { actions.push_back(action); });

    for (BitflipOp action : actions) {
      Block &body = action.getBody().front();
      if (!body.empty())
        continue; // Carries its primitive program already.
      OpBuilder builder = OpBuilder::atBlockEnd(&body);
      auto get = GetAttributeOp::create(builder, action.getLoc(),
                                        AttrType::get(builder.getContext()),
                                        action.getOp());
      ChangeAttributeOp::create(builder, action.getLoc(), action.getOp(),
                                get.getAttr());
    }
  }
};

} // namespace mlir::mutator
