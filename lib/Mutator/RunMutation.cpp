//===- RunMutation.cpp - Shared mutation entry ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/RunMutation.h"
#include "Dialect/Mutate/MutateOps.h"
#include "Mutator/MutationRegistry.h"

#include "mlir/IR/Block.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassInstrumentation.h"
#include "mlir/Pass/PassManager.h"

#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SHA1.h"
#include "llvm/Support/raw_ostream.h"

using namespace mlir;

namespace mlir::mutator {

namespace {

class MutationStatsInstrumentation : public mlir::PassInstrumentation {
public:
  void runAfterPass(mlir::Pass *pass, mlir::Operation *) override {
    mutationStatsCollector().recordPass(*pass);
  }
  void runAfterPassFailed(mlir::Pass *pass, mlir::Operation *op) override {
    runAfterPass(pass, op);
  }
};

} // namespace

template <typename RootOpTy>
llvm::FailureOr<std::string> runMutation(
    llvm::StringRef input, const MutateOptions &options,
    llvm::function_ref<void(mlir::OpPassManager &, const MutateOptions &)>
        buildPipeline) {
  MLIRContext &context = mutationContext();

  // Gate parsing on verification so in-tree and hook paths agree: every root
  // handed to the mutation passes is already structurally valid.
  ParserConfig parserConfig(&context, /*verifyAfterParse=*/true);
  auto root = mlir::parseSourceString<RootOpTy>(input, parserConfig);
  if (!root)
    return mlir::failure();

  llvm::SHA1 sha;
  sha.update(input);
  std::string hash = llvm::toHex(sha.final());
  OpBuilder builder(&context);

  // Standard flow: the input becomes a plan over one entry; the entry is
  // the working copy and is never re-parsed (value semantics: the plan
  // mutates the copy, the original input string is untouched).
  OwningOpRef<PlanModuleOp> planOwner = PlanModuleOp::create(
      builder, root->getLoc(), static_cast<int64_t>(options.rngSeed),
      static_cast<int64_t>(options.maxSteps));
  PlanModuleOp plan = planOwner.get();
  Block &planBlock = plan.getBody().emplaceBlock();
  OpBuilder planBuilder = OpBuilder::atBlockEnd(&planBlock);
  auto entry =
      EntryOp::create(planBuilder, root->getLoc(), EntryType::get(&context),
                      planBuilder.getStringAttr(hash));
  Block &entryBody = entry.getBody().emplaceBlock();
  OpBuilder::atBlockEnd(&entryBody).clone(*root->getOperation());

  // Scaffold chain, all strategy-agnostic: implementation schedules the
  // slots, conversion fills the action programs, lowering interprets the
  // plan per candidate under the budget.
  Location loc = root->getLoc();
  auto randomize = RandomizeOp::create(
      planBuilder, loc, OpListType::get(&context), entry.getResult());
  auto maxSteps = MaxStepsOp::create(planBuilder, loc, builder.getI64Type());
  auto forEach = ForEachOp::create(planBuilder, loc, OpListType::get(&context),
                                   randomize.getOpList(), maxSteps.getSteps());
  Block &forEachBody = forEach.getBody().emplaceBlock();
  BlockArgument target = forEachBody.addArgument(OpType::get(&context), loc);
  // The slot lives inside the for_each body: it consumes the iteration
  // handle, which does not dominate uses outside the region.
  OpBuilder forEachBuilder = OpBuilder::atBlockEnd(&forEachBody);
  auto schedule =
      ScheduleOp::create(forEachBuilder, loc, OpType::get(&context), target);
  auto rewrite = RewriteOp::create(planBuilder, loc, EntryType::get(&context),
                                   forEach.getExecuted(), entry.getResult());
  CheckMutatedOp::create(planBuilder, loc, ResultType::get(&context),
                         rewrite.getResult(), entry.getResult());

  PassManager pm(&context, PlanModuleOp::getOperationName());
  pm.addInstrumentation(std::make_unique<MutationStatsInstrumentation>());
  buildPipeline(pm, options);
  if (failed(pm.run(plan.getOperation())))
    return mlir::failure();

  // The mutated root is the entry payload.
  std::string out;
  llvm::raw_string_ostream os(out);
  entry.getBody().front().front().print(os);
  return out;
}

// One explicit instantiation per supported input root.
template llvm::FailureOr<std::string> runMutation<::mlir::ModuleOp>(
    llvm::StringRef input, const MutateOptions &options,
    llvm::function_ref<void(mlir::OpPassManager &, const MutateOptions &)>
        buildPipeline);

} // namespace mlir::mutator
