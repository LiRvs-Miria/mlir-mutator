//===- MutateRecipeConvert.cpp - Strategy recipe conversion -----*- C++ -*-===//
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

#include "llvm/ADT/STLExtras.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATERECIPECONVERTPASS
#include "Passes/Passes.h.inc"

struct MutateRecipeConvertPass
    : impl::MutateRecipeConvertPassBase<MutateRecipeConvertPass> {
  using impl::MutateRecipeConvertPassBase<
      MutateRecipeConvertPass>::MutateRecipeConvertPassBase;

  void runOnOperation() override {
    Block &body = getOperation().getBody().front();
    for (Operation &op : llvm::make_early_inc_range(body.getOperations())) {
      auto applyPass = dyn_cast<ApplyPassOp>(op);
      if (!applyPass)
        continue;
      StringRef name = applyPass.getPassName();
      if (name != "bitflip" && name != "arith-law-walk")
        continue;
      if (!isa<EntryType>(applyPass.getTarget().getType())) {
        applyPass.emitOpError("strategy recipe target must be a mutate.entry");
        return signalPassFailure();
      }
      if (name == "bitflip")
        expandBitflip(applyPass);
      else
        expandArithLawWalk(applyPass);
    }
  }

private:
  static void expandBitflip(ApplyPassOp applyPass) {
    OpBuilder builder(applyPass);
    MLIRContext *ctx = applyPass.getContext();
    Location loc = applyPass.getLoc();
    Value entry = applyPass.getTarget();

    auto randomize =
        RandomizeOp::create(builder, loc, OpListType::get(ctx), entry);
    auto maxSteps = MaxStepsOp::create(builder, loc, builder.getI64Type());
    auto forEach =
        ForEachOp::create(builder, loc, OpListType::get(ctx),
                          randomize.getOpList(), maxSteps.getSteps());
    Block &forEachBody = forEach.getBody().emplaceBlock();
    BlockArgument target = forEachBody.addArgument(OpType::get(ctx), loc);
    OpBuilder loopBuilder = OpBuilder::atBlockEnd(&forEachBody);
    BitflipOp::create(loopBuilder, loc, OpType::get(ctx), target);
    applyPass.erase();
  }

  void expandArithLawWalk(ApplyPassOp applyPass) {
    int64_t maxSteps = getOperation().getMaxSteps();

    OpBuilder builder(applyPass);
    MLIRContext *ctx = applyPass.getContext();
    Location loc = applyPass.getLoc();
    Type lawType = LawType::get(ctx);
    Value entry = applyPass.getTarget();
    for (int64_t step = 0; step < maxSteps; ++step) {
      auto getLaw =
          GetLawOp::create(builder, loc, lawType, entry, StringAttr());
      ApplyLawOp::create(builder, loc, entry, getLaw.getLaw(), StringAttr());
    }
    applyPass.erase();
  }
};

} // namespace mlir::mutator
