//===- BitflipTest.cpp - Bitflip admission and action tests -----*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Mutator/MutationRegistry.h"
#include "Mutator/RunMutation.h"
#include "Passes/Lowering.h"
#include "Passes/Passes.h"
#include "Passes/Pipelines.h"

#include "gtest/gtest.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncDialect.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Matchers.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Pass/PassRegistry.h"

#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

using namespace mlir;
using namespace mlir::mutator;

namespace {

/// Builds an owning ref to a detached op holding `value` as its constant
/// value attribute.
OwningOpRef<Operation *> constantOp(TypedAttr value) {
  MLIRContext &context = mutationContext();
  context.loadDialect<arith::ArithDialect>();
  OpBuilder builder(&context);
  auto cst =
      arith::ConstantOp::create(builder, UnknownLoc::get(&context), value);
  return OwningOpRef<Operation *>(cst.getOperation());
}

} // namespace

TEST(GetAttributeAdmitTest, ConstantWithValueAttributeAdmits) {
  auto value = IntegerAttr::get(IntegerType::get(&mutationContext(), 32), 1);
  auto op = constantOp(value);
  EXPECT_TRUE(admitsGetAttribute(op.get()));
}

TEST(GetAttributeAdmitTest, EmptyDenseDoesNotAdmit) {
  auto value = DenseElementsAttr::get(
      RankedTensorType::get({0}, IntegerType::get(&mutationContext(), 32)),
      llvm::ArrayRef<APInt>{});
  auto op = constantOp(value);
  EXPECT_FALSE(admitsGetAttribute(op.get()));
}

TEST(GetAttributeAdmitTest, NonConstantDoesNotAdmit) {
  MLIRContext &context = mutationContext();
  context.loadDialect<func::FuncDialect>();
  OpBuilder builder(&context);
  OwningOpRef<Operation *> ret =
      func::ReturnOp::create(builder, UnknownLoc::get(&context)).getOperation();
  EXPECT_FALSE(admitsGetAttribute(ret.get()));
}

namespace {

/// Parses a plan with one scheduled bitflip action over an entry
/// holding `body`, and runs the bitflip conversion and plan execution
/// passes over it. Returns the owning module (the plan lives inside it),
/// or an empty ref on failure.
OwningOpRef<ModuleOp> runBitflipPass(llvm::StringRef body) {
  MLIRContext &context = mutationContext();
  // Plain concatenation: formatv would treat the MLIR braces as format
  // directives.
  std::string text =
      R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
)mlir" +
      body.str() +
      R"mlir(
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %4 = strategy.bitflip %t : !mutate.op
    }
    %5 = mutate.rewrite %3, %0 : !mutate.entry
    %6 = mutate.check_mutated %5, %0 : !mutate.result
  }
}
)mlir";
  auto module = parseSourceString<ModuleOp>(
      text, ParserConfig(&context, /*verifyAfterParse=*/true));
  if (!module)
    return OwningOpRef<ModuleOp>();
  PlanModuleOp plan;
  module->walk([&](PlanModuleOp found) {
    plan = found;
    return WalkResult::interrupt();
  });
  PassManager pm(&context, PlanModuleOp::getOperationName());
  pm.addPass(createStrategyBitflipConvertPass());
  pm.addPass(createMutateExecutePlanPass());
  if (!plan || failed(pm.run(plan)))
    return OwningOpRef<ModuleOp>();
  return module;
}

} // namespace

TEST(StrategyBitflipTest, ExecutesScheduledAction) {
  auto module = runBitflipPass(R"mlir(      builtin.module {
        func.func @f() -> i32 {
          %c = arith.constant 1 : i32
          return %c : i32
        }
      })mlir");
  ASSERT_TRUE(module);
  arith::ConstantOp cst;
  module->walk([&](arith::ConstantOp op) { cst = op; });
  ASSERT_TRUE(cst);
  auto value = dyn_cast<IntegerAttr>(cst.getValue());
  ASSERT_TRUE(value);
  EXPECT_NE(value.getValue(), APInt(32, 1));
  EXPECT_EQ(value.getType(), IntegerType::get(&mutationContext(), 32));
}

TEST(StrategyBitflipTest, NonConstantAttrsUntouched) {
  auto module = runBitflipPass(R"mlir(      builtin.module {
        llvm.func @f(%p: !llvm.ptr, %v: i32) {
          %c = arith.constant 1 : i32
          llvm.store %v, %p atomic monotonic <alignment = 16> : i32, !llvm.ptr
          llvm.return
        }
      })mlir");
  ASSERT_TRUE(module);
  bool sawStore = false;
  module->walk([&](LLVM::StoreOp store) {
    sawStore = true;
    EXPECT_TRUE(isa<LLVM::AtomicOrderingAttr>(store->getAttr("ordering")));
  });
  EXPECT_TRUE(sawStore);
}

namespace {

/// Parses a module containing a plan and runs the plan stages (scheduling,
/// conversion, lowering) over the plan. Returns the owning module, or an
/// empty ref if parsing or the pipeline fails.
OwningOpRef<ModuleOp> runMutationPlan(llvm::StringRef text) {
  MLIRContext &context = mutationContext();
  auto module = parseSourceString<ModuleOp>(
      text, ParserConfig(&context, /*verifyAfterParse=*/true));
  if (!module)
    return OwningOpRef<ModuleOp>();
  PlanModuleOp plan;
  module->walk([&](PlanModuleOp found) {
    plan = found;
    return WalkResult::interrupt();
  });
  PassManager pm(&context, PlanModuleOp::getOperationName());
  buildTransformPipeline(pm);
  buildConversionPipeline(pm);
  buildLoweringPipeline(pm);
  if (!plan || failed(pm.run(plan)))
    return OwningOpRef<ModuleOp>();
  return module;
}

bool hasConstantBool(ModuleOp module, bool expected) {
  bool found = false;
  module.walk([&](arith::ConstantOp cst) {
    if (auto value = dyn_cast<BoolAttr>(cst.getValue()))
      found |= value.getValue() == expected;
  });
  return found;
}

} // namespace

TEST(MutatePlanPipelineTest, ExecutesPreScheduledBitflip) {
  auto module = runMutationPlan(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant true
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %4 = strategy.bitflip %t : !mutate.op
    }
    %5 = mutate.rewrite %3, %0 : !mutate.entry
    %6 = mutate.check_mutated %5, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  EXPECT_TRUE(hasConstantBool(*module, false));
}

TEST(MutatePlanPipelineTest, SchedulesAndExecutesBitflip) {
  auto module = runMutationPlan(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant true
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %4 = mutate.schedule %t : !mutate.op
    }
    %5 = mutate.rewrite %3, %0 : !mutate.entry
    %6 = mutate.check_mutated %5, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  EXPECT_TRUE(hasConstantBool(*module, false));
  bool sawBitflip = false;
  bool sawGetAttribute = false;
  bool sawChangeAttribute = false;
  module->walk([&](Operation *op) {
    sawBitflip |= isa<BitflipOp>(op);
    sawGetAttribute |= isa<GetAttributeOp>(op);
    sawChangeAttribute |= isa<ChangeAttributeOp>(op);
  });
  EXPECT_FALSE(sawBitflip);
  EXPECT_TRUE(sawGetAttribute);
  EXPECT_TRUE(sawChangeAttribute);
}

namespace {

constexpr llvm::StringLiteral inputConstantModule = R"mlir(module {
  func.func @f(%arg0: i32) -> i32 {
    %1 = arith.constant 1 : i32
    %2 = arith.addi %arg0, %1 : i32
    return %2 : i32
  }
})mlir";

void ensurePlanPassesRegistered() {
  static const bool registered = [] {
    registerMutatorPasses();
    registerMutatorPipelines();
    return true;
  }();
  (void)registered;
}

llvm::FailureOr<std::string> runWithPipelineText(llvm::StringRef pipelineText,
                                                 unsigned rngSeed = 0) {
  ensurePlanPassesRegistered();
  MutationPipelineOptions options;
  options.rngSeed = rngSeed;
  options.maxSteps = 1;
  return runMutation(inputConstantModule, options,
                     [&](PassManager &pm, const MutationPipelineOptions &) {
                       ASSERT_TRUE(
                           succeeded(parsePassPipeline(pipelineText, pm)));
                     });
}

} // namespace

TEST(RunMutationPipelineTest, DefaultModulePipelineMutatesAndUnwraps) {
  MutationPipelineOptions options;
  options.rngSeed = 0;
  auto out =
      runMutation(inputConstantModule, options,
                  [](PassManager &pm, const MutationPipelineOptions &opts) {
                    buildMutationPipeline(pm, opts);
                  });
  ASSERT_TRUE(succeeded(out));
  EXPECT_NE(out->find("262145"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate."), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, TextPipelineWithPlanStagesMutates) {
  auto out = runWithPipelineText(
      "mutate-build-plan,mutate.module(mutate-implement,mutate-recipe-convert,"
      "strategy-bitflip-convert,mutate-execute-plan),mutate-extract-result");
  ASSERT_TRUE(succeeded(out));
  EXPECT_NE(out->find("262145"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate."), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, OmittingLoweringPassSkipsMutation) {
  // Build, recipe expansion and extraction still run; only plan execution is
  // skipped.
  auto out = runWithPipelineText(
      "mutate-build-plan,mutate.module(mutate-implement,mutate-recipe-convert,"
      "strategy-bitflip-convert),mutate-extract-result");
  ASSERT_TRUE(succeeded(out));
  EXPECT_EQ(out->find("262145"), std::string::npos) << *out;
  EXPECT_NE(out->find("arith.constant 1"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate."), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, RegisteredPipelineWithSeedOption) {
  auto out = runWithPipelineText("mutate-module{rng-seed=42}", 42);
  ASSERT_TRUE(succeeded(out));
  EXPECT_NE(out->find("33554433"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate."), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, ImplementEmitsBitflipRecipe) {
  auto out =
      runWithPipelineText("mutate-build-plan,mutate.module(mutate-implement)");
  ASSERT_TRUE(succeeded(out));
  EXPECT_NE(out->find("mutate.apply_pass \"bitflip\""), std::string::npos)
      << *out;
  EXPECT_EQ(out->find("options ="), std::string::npos) << *out;
  EXPECT_NE(out->find("mutate.check_mutated"), std::string::npos) << *out;
  EXPECT_EQ(out->find("strategy.bitflip"), std::string::npos) << *out;
  EXPECT_EQ(out->find("strategy.get_attribute"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate.for_each"), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, RecipeConvertExpandsBitflipCandidateScaffold) {
  auto out = runWithPipelineText("mutate-build-plan,mutate.module(mutate-"
                                 "implement,mutate-recipe-convert)");
  ASSERT_TRUE(succeeded(out));
  EXPECT_EQ(out->find("mutate.apply_pass"), std::string::npos) << *out;
  EXPECT_EQ(out->find("mutate.rewrite"), std::string::npos) << *out;
  EXPECT_NE(out->find("mutate.randomize"), std::string::npos) << *out;
  EXPECT_NE(out->find("mutate.for_each"), std::string::npos) << *out;
  EXPECT_NE(out->find("strategy.bitflip"), std::string::npos) << *out;
  EXPECT_EQ(out->find("strategy.get_attribute"), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, BitflipConvertRewritesToAttributePrimitives) {
  auto out = runWithPipelineText(
      "mutate-build-plan,mutate.module(mutate-implement,mutate-recipe-convert,"
      "strategy-bitflip-convert)");
  ASSERT_TRUE(succeeded(out));
  EXPECT_EQ(out->find("mutate.apply_pass"), std::string::npos) << *out;
  EXPECT_EQ(out->find("strategy.bitflip"), std::string::npos) << *out;
  EXPECT_NE(out->find("strategy.get_attribute"), std::string::npos) << *out;
  EXPECT_NE(out->find("strategy.change_attribute"), std::string::npos) << *out;
}

TEST(RunMutationPipelineTest, PlanStagePipelineRejectsSeedOption) {
  ensurePlanPassesRegistered();
  MLIRContext context;
  PassManager pm(&context, PlanModuleOp::getOperationName());
  std::string err;
  llvm::raw_string_ostream es(err);
  EXPECT_TRUE(succeeded(parsePassPipeline("mutate-plan", pm, es)));
  PassManager pmWithOptions(&context, PlanModuleOp::getOperationName());
  EXPECT_TRUE(
      failed(parsePassPipeline("mutate-plan{rng-seed=42}", pmWithOptions, es)));
}
