//===- MutateBuildPlan.cpp - Plan construction pass -------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Passes/Passes.h"

#include "mlir/IR/Block.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SHA1.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEBUILDPLANPASS
#include "Passes/Passes.h.inc"

struct MutateBuildPlanPass
    : impl::MutateBuildPlanPassBase<MutateBuildPlanPass> {
  using impl::MutateBuildPlanPassBase<
      MutateBuildPlanPass>::MutateBuildPlanPassBase;

  void runOnOperation() override {
    ModuleOp outer = getOperation();
    MLIRContext *context = outer.getContext();
    Location loc = outer.getLoc();

    Block *outerBlock = outer.getBody();
    OpBuilder outerBuilder = OpBuilder::atBlockEnd(outerBlock);

    // EntryOp's body must hold a single builtin.module; move the module
    // contents into it so the outer module body can hold the plan.
    ModuleOp inner = ModuleOp::create(outerBuilder, loc);
    Block *innerBlock = inner.getBody();
    for (Operation &op : llvm::make_early_inc_range(*outerBlock)) {
      if (&op == inner.getOperation())
        break;
      op.moveBefore(innerBlock, innerBlock->end());
    }

    // Pre-mutation module digest, for comparison with the post-mutation
    // digest to tell whether the module changed.
    std::string payloadBytes;
    llvm::raw_string_ostream os(payloadBytes);
    inner.print(os);
    llvm::SHA1 sha;
    sha.update(payloadBytes);
    std::string hash = llvm::toHex(sha.final());

    auto plan = PlanModuleOp::create(outerBuilder, loc, rngSeed, maxSteps);
    Block &planBlock = plan.getBody().emplaceBlock();
    OpBuilder planBuilder = OpBuilder::atBlockEnd(&planBlock);
    auto entry = EntryOp::create(planBuilder, loc, EntryType::get(context),
                                 planBuilder.getStringAttr(hash));
    Block &entryBlock = entry.getBody().emplaceBlock();
    inner.getOperation()->moveBefore(&entryBlock, entryBlock.end());

    auto randomize = RandomizeOp::create(
        planBuilder, loc, OpListType::get(context), entry.getResult());
    auto maxStepsValue =
        MaxStepsOp::create(planBuilder, loc, planBuilder.getI64Type());
    auto forEach =
        ForEachOp::create(planBuilder, loc, OpListType::get(context),
                          randomize.getOpList(), maxStepsValue.getSteps());
    Block &forEachBody = forEach.getBody().emplaceBlock();
    BlockArgument target = forEachBody.addArgument(OpType::get(context), loc);
    // The slot lives inside the for_each body: it consumes the iteration
    // handle, which does not dominate uses outside the region.
    OpBuilder forEachBuilder = OpBuilder::atBlockEnd(&forEachBody);
    ScheduleOp::create(forEachBuilder, loc, OpType::get(context), target);
    auto rewrite = RewriteOp::create(planBuilder, loc, EntryType::get(context),
                                     forEach.getExecuted(), entry.getResult());
    CheckMutatedOp::create(planBuilder, loc, ResultType::get(context),
                           rewrite.getResult(), entry.getResult());
  }
};

} // namespace mlir::mutator
