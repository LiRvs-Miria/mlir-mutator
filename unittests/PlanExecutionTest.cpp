//===- PlanExecutionTest.cpp - Plan execution model tests ------*- C++ -*-===//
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
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/ExtensibleDialect.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/IR/PatternMatch.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Pass/PassRegistry.h"

#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace mlir;
using namespace mlir::mutator;

namespace {

constexpr llvm::StringLiteral strictConstDialect = "strict_test";
constexpr llvm::StringLiteral strictConstOpName = "strict_test.strict_constant";
constexpr int64_t strictConstValue = 0x1234;

class CorruptAndFailPass
    : public PassWrapper<CorruptAndFailPass, OperationPass<ModuleOp>> {
public:
  MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(CorruptAndFailPass)
  StringRef getArgument() const override {
    return "mutate-test-corrupt-and-fail";
  }
  StringRef getDescription() const override {
    return "Corrupt payload constants and insert ops, then fail";
  }
  void runOnOperation() override {
    ModuleOp root = getOperation();
    OpBuilder builder(root.getBody(), root.getBody()->begin());
    SmallVector<arith::ConstantOp> constants;
    root->walk([&](arith::ConstantOp cst) { constants.push_back(cst); });
    for (arith::ConstantOp cst : constants)
      cst->setAttr("value", builder.getI32IntegerAttr(99999));
    arith::ConstantOp::create(builder, root.getLoc(),
                              builder.getI32IntegerAttr(424242));
    signalPassFailure();
  }
};

class EraseUnusedConstantsPass
    : public PassWrapper<EraseUnusedConstantsPass, OperationPass<ModuleOp>> {
public:
  MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(EraseUnusedConstantsPass)
  StringRef getArgument() const override {
    return "mutate-test-erase-unused-constants";
  }
  StringRef getDescription() const override {
    return "Erase all unused arith.constant operations";
  }
  void runOnOperation() override {
    SmallVector<Operation *> toErase;
    getOperation()->walk([&](arith::ConstantOp cst) {
      if (cst->use_empty())
        toErase.push_back(cst.getOperation());
    });
    for (Operation *op : toErase)
      op->erase();
  }
};

void ensureStrictConstantDialect() {
  static const bool registered = [] {
    MLIRContext &context = mutationContext();
    DialectRegistry registry;
    registry.insertDynamic(strictConstDialect, [](MLIRContext *,
                                                  DynamicDialect *dialect) {
      auto verifyFn = [](Operation *op) -> LogicalResult {
        auto value = op->getAttrOfType<IntegerAttr>("value");
        if (!value || value.getValue() != APInt(32, strictConstValue)) {
          op->emitOpError("strict constant value must remain 0x1234");
          return failure();
        }
        return success();
      };
      auto verifyRegionFn = [](Operation *) -> LogicalResult {
        return success();
      };
      auto parseFn = [](OpAsmParser &parser,
                        OperationState &state) -> ParseResult {
        Attribute value;
        Type type;
        MLIRContext *ctx = state.location->getContext();
        if (parser.parseAttribute(value, IntegerType::get(ctx, 32)) ||
            parser.parseColon() || parser.parseType(type))
          return failure();
        state.addTypes(type);
        state.addAttribute("value", value);
        return success();
      };
      auto printFn = [](Operation *op, OpAsmPrinter &printer, StringRef) {
        printer.printAttributeWithoutType(
            op->getAttrOfType<IntegerAttr>("value"));
        printer << " : ";
        printer.printType(op->getResult(0).getType());
      };
      auto foldHookFn =
          [](Operation *op, ArrayRef<Attribute>,
             SmallVectorImpl<OpFoldResult> &results) -> LogicalResult {
        results.push_back(op->getAttrOfType<IntegerAttr>("value"));
        return success();
      };
      auto patternsFn = [](RewritePatternSet &, MLIRContext *) {};
      auto defaultsFn = [](const OperationName &, NamedAttrList &) {};

      auto def = DynamicOpDefinition::get(
          "strict_constant", dialect, std::move(verifyFn),
          std::move(verifyRegionFn), std::move(parseFn), std::move(printFn),
          std::move(foldHookFn), std::move(patternsFn), std::move(defaultsFn));
      def->addTrait(
          std::make_unique<DynamicOpTraitImpl<OpTrait::ConstantLike>>());
      dialect->registerDynamicOp(std::move(def));
    });
    context.appendDialectRegistry(registry);
    (void)context.getOrLoadDialect(strictConstDialect);
    return true;
  }();
  (void)registered;
}

void ensurePlanAndTestPasses() {
  static const bool registered = [] {
    registerMutatorPasses();
    ::mlir::registerPass([] { return std::make_unique<CorruptAndFailPass>(); });
    ::mlir::registerPass(
        [] { return std::make_unique<EraseUnusedConstantsPass>(); });
    return true;
  }();
  (void)registered;
  ensureStrictConstantDialect();
}

std::string printModule(ModuleOp module) {
  std::string text;
  llvm::raw_string_ostream os(text);
  module.print(os);
  return text;
}

ModuleOp findInnerModule(ModuleOp outer) {
  ModuleOp inner;
  outer->walk([&](EntryOp entry) {
    inner = cast<ModuleOp>(entry.getBody().front().front());
    return WalkResult::interrupt();
  });
  return inner;
}

PlanModuleOp findPlan(ModuleOp outer) {
  PlanModuleOp plan;
  outer->walk([&](PlanModuleOp found) {
    plan = found;
    return WalkResult::interrupt();
  });
  return plan;
}

OwningOpRef<ModuleOp> parsePlanModule(StringRef text) {
  ensurePlanAndTestPasses();
  return parseSourceString<ModuleOp>(
      text, ParserConfig(&mutationContext(), /*verifyAfterParse=*/true));
}

bool runExecutePlan(ModuleOp outer, bool addStatsInstrumentation = false) {
  PlanModuleOp plan = findPlan(outer);
  if (!plan)
    return false;
  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  if (addStatsInstrumentation)
    pm.addInstrumentation(createMutationStatsInstrumentation());
  pm.addPass(createMutateExecutePlanPass());
  ScopedDiagnosticHandler silence(&mutationContext(),
                                  [](Diagnostic &) { return success(); });
  return succeeded(pm.run(plan));
}

std::string runExecutePlanExpectFailure(ModuleOp outer) {
  PlanModuleOp plan = findPlan(outer);
  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  pm.addPass(createMutateExecutePlanPass());
  std::string diagnostics;
  {
    ScopedDiagnosticHandler capture(&mutationContext(), [&](Diagnostic &diag) {
      diagnostics += diag.str();
      diagnostics += "\n";
    });
    EXPECT_TRUE(failed(pm.run(plan)));
  }
  return diagnostics;
}

#if LLVM_ENABLE_STATS
unsigned statValue(Pass &pass, StringRef name) {
  for (Pass::Statistic *stat : pass.getStatistics())
    if (StringRef(stat->getName()) == name)
      return stat->getValue();
  return ~0u;
}
#endif

} // namespace

TEST(PlanLeafPipelineTest,
     ApplyPassRunsArithLawWalkWithoutDoubleCountingStats) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 7 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f(%arg0: i32, %arg1: i32) -> i32 {
          %c0 = arith.constant 0 : i32
          %1 = arith.addi %arg0, %c0 : i32
          %2 = arith.addi %1, %arg1 : i32
          return %2 : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    mutate.apply_pass "arith-law-walk-convert" %0 options = {"max-steps" = 3 : i64, "rng-seed" = 0 : i64} : !mutate.entry
    %2 = mutate.rewrite %1, %0 : !mutate.entry
    %3 = mutate.check_mutated %2, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);

  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  pm.addInstrumentation(createMutationStatsInstrumentation());
  auto pass = createMutateExecutePlanPass();
  Pass *rawPass = pass.get();
  pm.addPass(std::move(pass));

#if LLVM_ENABLE_STATS
  unsigned beforeAttempts = statValue(*rawPass, "num-attempts");
  unsigned beforeHits = statValue(*rawPass, "num-hits");
  unsigned beforeRestores = statValue(*rawPass, "num-restores");
#endif
  MutationStats before = mutationStatsCollector().snapshot();
  ASSERT_TRUE(succeeded(pm.run(plan)));
  MutationStats after = mutationStatsCollector().snapshot();

#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawPass, "num-attempts") - beforeAttempts, 0u);
  EXPECT_EQ(statValue(*rawPass, "num-hits") - beforeHits, 0u);
  EXPECT_EQ(statValue(*rawPass, "num-restores") - beforeRestores, 0u);
  // Leaf pass reports its own triple exactly once; interpreter adds nothing.
  EXPECT_EQ(after.attempts - before.attempts, 3u);
  EXPECT_EQ(after.hits - before.hits, 3u);
  EXPECT_EQ(after.restores - before.restores, 0u);
#endif
}

TEST(PlanLeafPipelineTest, ApplyPassInsideForEachRunsPerIteration) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 max_steps = 2 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f(%arg0: i32, %arg1: i32) -> i32 {
          %c1 = arith.constant 1 : i32
          %c2 = arith.constant 2 : i32
          %s1 = arith.addi %arg0, %arg1 : i32
          %s2 = arith.addi %s1, %c1 : i32
          %s3 = arith.addi %s2, %c2 : i32
          return %s3 : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      mutate.apply_pass "arith-law-walk-convert" %0 options = {"max-steps" = 1 : i64, "rng-seed" = 3 : i64} : !mutate.entry
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  MutationStats before = mutationStatsCollector().snapshot();
  ASSERT_TRUE(runExecutePlan(module.get(), /*addStatsInstrumentation=*/true));
  MutationStats after = mutationStatsCollector().snapshot();
#if LLVM_ENABLE_STATS
  EXPECT_EQ(after.attempts - before.attempts, 2u);
  EXPECT_EQ(after.hits - before.hits, 2u);
#endif
}

TEST(PlanLeafPipelineTest, RejectsNonIsolatedTargetWithoutCorruptingPayload) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 max_steps = 1 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %c = arith.constant 1 : i32
          return %c : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      mutate.apply_pass "arith-law-walk-convert" %t options = {} : !mutate.op
    }
  }
}
)mlir");
  ASSERT_TRUE(module);
  ModuleOp inner = findInnerModule(module.get());
  ASSERT_TRUE(inner);
  std::string before = printModule(inner);
  EXPECT_NE(runExecutePlanExpectFailure(module.get())
                .find("target operation must be isolated from above"),
            std::string::npos);
  EXPECT_EQ(printModule(inner), before);
}

TEST(PlanLeafPipelineTest, RejectsUnknownPassAndInvalidOptions) {
  struct BadCase {
    StringRef opLine;
    StringRef expectedDiag;
  };
  const std::vector<BadCase> cases = {
      {R"mlir(mutate.apply_pass "mutate-test-no-such-pass" %0 options = {} : !mutate.entry)mlir",
       "unknown pass or pass pipeline"},
      {R"mlir(mutate.apply_pass "arith-law-walk-convert" %0 options = {"no-such-option" = 1 : i64} : !mutate.entry)mlir",
       "no-such-option"},
  };
  for (const BadCase &testCase : cases) {
    std::string text = std::string(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %c = arith.constant 1 : i32
          return %c : i32
        }
      }
    } : !mutate.entry
)mlir") + testCase.opLine.str() +
                       "\n  }\n}\n";
    auto module = parsePlanModule(text);
    ASSERT_TRUE(module);
    ModuleOp inner = findInnerModule(module.get());
    std::string before = printModule(inner);
    EXPECT_NE(runExecutePlanExpectFailure(module.get())
                  .find(testCase.expectedDiag.str()),
              std::string::npos);
    EXPECT_EQ(printModule(inner), before);
  }
}

TEST(PlanLeafPipelineTest, FailedLeafPassRestoresSnapshotByteIdentically) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %c = arith.constant 1 : i32
          %d = arith.constant 2 : i32
          %e = arith.addi %c, %d : i32
          return %e : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    mutate.apply_pass "mutate-test-corrupt-and-fail" %0 options = {} : !mutate.entry
    %2 = mutate.rewrite %1, %0 : !mutate.entry
    %3 = mutate.check_mutated %2, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  ModuleOp inner = findInnerModule(module.get());
  ASSERT_TRUE(inner);
  std::string before = printModule(inner);
  EXPECT_NE(runExecutePlanExpectFailure(module.get())
                .find("leaf pass pipeline failed on payload target"),
            std::string::npos);
  EXPECT_EQ(inner.getOperation(), findInnerModule(module.get()).getOperation());
  EXPECT_EQ(printModule(inner), before);
}

TEST(PlanPrimitiveRestoreTest,
     StrictConstantRestoresAreCountedAndNotCommitted) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 max_steps = 3 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %a = strict_test.strict_constant 4660 : i32
          %b = strict_test.strict_constant 4660 : i32
          %c = strict_test.strict_constant 4660 : i32
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %attr = strategy.get_attribute %t : !strategy.attr
      strategy.change_attribute %t, %attr
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);

  int admittedCount = 0;
  findInnerModule(module.get())->walk([&](Operation *op) {
    if (op->getName().getStringRef() == strictConstOpName &&
        admitsGetAttribute(op))
      ++admittedCount;
  });
  EXPECT_EQ(admittedCount, 3);

  ModuleOp inner = findInnerModule(module.get());
  std::string before = printModule(inner);
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);

  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  pm.addInstrumentation(createMutationStatsInstrumentation());
  auto pass = createMutateExecutePlanPass();
  Pass *rawPass = pass.get();
  pm.addPass(std::move(pass));

  MutationStats statsBefore = mutationStatsCollector().snapshot();
  {
    ScopedDiagnosticHandler silence(&mutationContext(),
                                    [](Diagnostic &) { return success(); });
    ASSERT_TRUE(succeeded(pm.run(plan)));
  }
  MutationStats statsAfter = mutationStatsCollector().snapshot();

  // Every flip breaks the strict value verifier and is reverted in place, so
  // digests match and check_mutated commits nothing without failing the plan.
  EXPECT_EQ(printModule(inner), before);
  CheckMutatedOp checkOp;
  module->walk([&](CheckMutatedOp op) { checkOp = op; });
  ASSERT_TRUE(checkOp);
  EXPECT_FALSE(checkOp.getCommitted());
#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawPass, "num-attempts"), 3u);
  EXPECT_EQ(statValue(*rawPass, "num-hits"), 0u);
  EXPECT_EQ(statValue(*rawPass, "num-restores"), 3u);
  EXPECT_EQ(statsAfter.attempts - statsBefore.attempts, 3u);
  EXPECT_EQ(statsAfter.hits - statsBefore.hits, 0u);
  EXPECT_EQ(statsAfter.restores - statsBefore.restores, 3u);
#endif
}

TEST(PlanLivenessTest, DeadCandidatesBeforeLoopDoNotConsumeBudget) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 5 max_steps = 3 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %u1 = arith.constant 10 : i32
          %u2 = arith.constant 20 : i32
          %u3 = arith.constant 30 : i32
          %d1 = arith.constant 100 : i32
          %d2 = arith.constant 200 : i32
          %s1 = arith.addi %u1, %u2 : i32
          %s2 = arith.addi %s1, %u3 : i32
          return %s2 : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    mutate.apply_pass "mutate-test-erase-unused-constants" %0 options = {} : !mutate.entry
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %attr = strategy.get_attribute %t : !strategy.attr
      strategy.change_attribute %t, %attr
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  ModuleOp inner = findInnerModule(module.get());
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);

  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  auto pass = createMutateExecutePlanPass();
  Pass *rawPass = pass.get();
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(plan)));

  // Only the three live constants survive; budget must be spent on live ops.
  int remainingConstants = 0;
  inner->walk([&](arith::ConstantOp) { ++remainingConstants; });
  EXPECT_EQ(remainingConstants, 3);
#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawPass, "num-attempts"), 3u);
  EXPECT_EQ(statValue(*rawPass, "num-hits"), 3u);
#endif
}

TEST(PlanLivenessTest, CandidateDeletedMidBodyIsNotDereferencedByLaterOps) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 5 max_steps = 10 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %u = arith.constant 10 : i32
          %d1 = arith.constant 100 : i32
          %d2 = arith.constant 200 : i32
          %d3 = arith.constant 300 : i32
          return %u : i32
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %attr = strategy.get_attribute %t : !strategy.attr
      mutate.apply_pass "mutate-test-erase-unused-constants" %0 options = {} : !mutate.entry
      strategy.change_attribute %t, %attr
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  ModuleOp inner = findInnerModule(module.get());
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);

  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.enableVerifier(true);
  auto pass = createMutateExecutePlanPass();
  Pass *rawPass = pass.get();
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(plan)));

  int remainingConstants = 0;
  inner->walk([&](arith::ConstantOp c) {
    ++remainingConstants;
    auto value = dyn_cast<IntegerAttr>(c.getValue());
    ASSERT_TRUE(value);
    EXPECT_NE(value.getValue(), APInt(32, 10));
  });
  EXPECT_EQ(remainingConstants, 1);
#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawPass, "num-attempts"), 1u);
  EXPECT_EQ(statValue(*rawPass, "num-hits"), 1u);
#endif
}

TEST(MutateImplementStrategyTest,
     ArithLawWalkLowersToLawPrimitivesAndExecutes) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 11 max_steps = 3 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f(%arg0: i32, %arg1: i32) -> i32 {
          %c0 = arith.constant 0 : i32
          %1 = arith.addi %arg0, %c0 : i32
          %2 = arith.addi %1, %arg1 : i32
          return %2 : i32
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
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);
  Value entryValue;
  plan->walk([&](EntryOp entry) {
    entryValue = entry.getResult();
    return WalkResult::interrupt();
  });

  MutateImplementPassOptions implementOptions;
  implementOptions.strategy = SchedulingStrategy::ArithLawWalk;
  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.addInstrumentation(createMutationStatsInstrumentation());
  pm.addPass(createMutateImplementPass(implementOptions));
  pm.addPass(createMutateRecipeConvertPass());
  pm.addPass(createStrategyBitflipConvertPass());
  auto executePass = createMutateExecutePlanPass();
  Pass *rawExecute = executePass.get();
  pm.addPass(std::move(executePass));

#if LLVM_ENABLE_STATS
  unsigned attemptsBefore = statValue(*rawExecute, "num-attempts");
  unsigned hitsBefore = statValue(*rawExecute, "num-hits");
#endif
  ASSERT_TRUE(succeeded(pm.run(plan)));

  plan->walk([&](ApplyPassOp) { FAIL() << "recipe was not consumed"; });
  plan->walk([&](ScheduleOp) { FAIL() << "schedule slot was not consumed"; });
  plan->walk(
      [&](RandomizeOp) { FAIL() << "randomize scaffold was not removed"; });
  plan->walk(
      [&](MaxStepsOp) { FAIL() << "max_steps scaffold was not removed"; });
  plan->walk([&](ForEachOp) { FAIL() << "for_each scaffold was not removed"; });
  plan->walk([&](RewriteOp) { FAIL() << "rewrite scaffold was not removed"; });

  SmallVector<GetLawOp> getLaws;
  SmallVector<ApplyLawOp> applyLaws;
  plan->walk([&](GetLawOp op) { getLaws.push_back(op); });
  plan->walk([&](ApplyLawOp op) { applyLaws.push_back(op); });
  ASSERT_EQ(getLaws.size(), 3u);
  ASSERT_EQ(applyLaws.size(), 3u);
  for (unsigned i = 0; i < 3; ++i) {
    EXPECT_EQ(getLaws[i].getEntry(), entryValue);
    EXPECT_EQ(applyLaws[i].getEntry(), entryValue);
    EXPECT_EQ(applyLaws[i].getLaw(), getLaws[i].getLaw());
    EXPECT_TRUE(getLaws[i].getChosen().has_value()) << "step " << i;
    EXPECT_FALSE(getLaws[i].getChosen()->empty());
    EXPECT_FALSE(applyLaws[i].getOutcome().value_or("").empty());
  }
  CheckMutatedOp checkOp;
  plan->walk([&](CheckMutatedOp op) { checkOp = op; });
  ASSERT_TRUE(checkOp);
  EXPECT_EQ(checkOp.getMutated(), entryValue);
  EXPECT_EQ(checkOp.getOriginal(), entryValue);
  EXPECT_TRUE(checkOp.getCommitted());
#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawExecute, "num-attempts") - attemptsBefore, 3u);
  EXPECT_EQ(statValue(*rawExecute, "num-hits") - hitsBefore, 3u);
#endif
}

TEST(MutateImplementStrategyTest,
     BuildPlanOnlyWrapsEntryAndLawWalkNeedsNoScaffold) {
  ensurePlanAndTestPasses();
  auto module = parsePlanModule(R"mlir(module {
  func.func @f(%arg0: i32, %arg1: i32) -> i32 {
    %c0 = arith.constant 0 : i32
    %0 = arith.addi %arg0, %c0 : i32
    %1 = arith.addi %0, %arg1 : i32
    return %1 : i32
  }
}
)mlir");
  ASSERT_TRUE(module);

  {
    PassManager buildPM(&mutationContext(), ModuleOp::getOperationName());
    buildPM.addPass(createMutateBuildPlanPass());
    ASSERT_TRUE(succeeded(buildPM.run(module.get())));
  }
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);
  ASSERT_EQ(plan.getMaxSteps(), 1);
  ASSERT_EQ(plan.getRngSeed(), 0);
  Operation *onlyOp = nullptr;
  unsigned topLevelCount = 0;
  for (Operation &op : plan.getBody().front()) {
    onlyOp = &op;
    ++topLevelCount;
  }
  ASSERT_EQ(topLevelCount, 1u);
  auto entry = dyn_cast<EntryOp>(onlyOp);
  ASSERT_TRUE(entry);
  Value entryValue = entry.getResult();

  MutateImplementPassOptions implementOptions;
  implementOptions.strategy = SchedulingStrategy::ArithLawWalk;
  {
    PassManager implPM(&mutationContext(), PlanModuleOp::getOperationName());
    implPM.addPass(createMutateImplementPass(implementOptions));
    ASSERT_TRUE(succeeded(implPM.run(plan)));
  }

  SmallVector<Operation *> topOps;
  for (Operation &op : plan.getBody().front())
    topOps.push_back(&op);
  ASSERT_EQ(topOps.size(), 3u);
  EXPECT_TRUE(isa<EntryOp>(topOps[0]));
  EXPECT_TRUE(isa<ApplyPassOp>(topOps[1]));
  auto applyPass = dyn_cast<ApplyPassOp>(topOps[1]);
  ASSERT_TRUE(applyPass);
  EXPECT_EQ(applyPass.getPassName(), "arith-law-walk");
  auto check = dyn_cast<CheckMutatedOp>(topOps[2]);
  ASSERT_TRUE(check);
  EXPECT_EQ(check.getMutated(), entryValue);
  EXPECT_EQ(check.getOriginal(), entryValue);
  EXPECT_FALSE(check.getCommitted());

  // Lowering the recipe unrolls max_steps law primitives on the entry directly;
  // executing them marks committed via live digest comparison on %0 vs %0.
  {
    PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
    pm.addPass(createMutateRecipeConvertPass());
    pm.addPass(createMutateExecutePlanPass());
    ASSERT_TRUE(succeeded(pm.run(plan)));
  }
  int getLawCount = 0;
  int applyLawCount = 0;
  plan->walk([&](GetLawOp op) {
    ++getLawCount;
    EXPECT_TRUE(op.getChosen().has_value());
  });
  plan->walk([&](ApplyLawOp op) {
    ++applyLawCount;
    EXPECT_EQ(op.getOutcome().value_or(""), "hit");
  });
  EXPECT_EQ(getLawCount, 1);
  EXPECT_EQ(applyLawCount, 1);
  EXPECT_TRUE(check.getCommitted());
}

TEST(PlanExecutionTest, LawPrimitivesRecordChosenLawAndPoolExhaustion) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 3 max_steps = 4 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f(%arg0: i32) -> i32 {
          %0 = arith.subi %arg0, %arg0 : i32
          return %0 : i32
        }
      }
    } : !mutate.entry
    mutate.apply_pass "arith-law-walk" %0 : !mutate.entry
    %1 = mutate.check_mutated %0, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);

  {
    PassManager convertPM(&mutationContext(), PlanModuleOp::getOperationName());
    convertPM.addPass(createMutateRecipeConvertPass());
    ASSERT_TRUE(succeeded(convertPM.run(plan)));
  }

  PassManager execPM(&mutationContext(), PlanModuleOp::getOperationName());
  execPM.enableVerifier(true);
  auto executePass = createMutateExecutePlanPass();
  Pass *rawExecute = executePass.get();
  execPM.addPass(std::move(executePass));
#if LLVM_ENABLE_STATS
  unsigned attemptsBefore = statValue(*rawExecute, "num-attempts");
  unsigned hitsBefore = statValue(*rawExecute, "num-hits");
  unsigned restoresBefore = statValue(*rawExecute, "num-restores");
#endif
  ASSERT_TRUE(succeeded(execPM.run(plan)));

  SmallVector<GetLawOp> getLaws;
  SmallVector<ApplyLawOp> applyLaws;
  plan->walk([&](GetLawOp op) { getLaws.push_back(op); });
  plan->walk([&](ApplyLawOp op) { applyLaws.push_back(op); });
  ASSERT_EQ(getLaws.size(), 4u);
  ASSERT_EQ(applyLaws.size(), 4u);

  // subi(x, x) deterministically rewrites to constant 0 on step 0; afterwards
  // no op matches any law, so remaining steps exhaust the pool without spending
  // attempts.
  ASSERT_TRUE(getLaws[0].getChosen().has_value());
  EXPECT_EQ(*getLaws[0].getChosen(), "sub_self");
  EXPECT_EQ(applyLaws[0].getOutcome().value_or(""), "hit");
  for (unsigned i = 1; i < 4; ++i) {
    EXPECT_FALSE(getLaws[i].getChosen().has_value()) << "step " << i;
    EXPECT_EQ(applyLaws[i].getOutcome().value_or(""), "exhausted")
        << "step " << i;
  }

  ModuleOp inner;
  plan->walk([&](EntryOp entry) {
    inner = cast<ModuleOp>(entry.getBody().front().front());
    return WalkResult::interrupt();
  });
  ASSERT_TRUE(inner);
  int subCount = 0;
  int zeroCount = 0;
  inner->walk([&](arith::SubIOp) { ++subCount; });
  inner->walk([&](arith::ConstantOp cst) {
    if (auto value = dyn_cast<IntegerAttr>(cst.getValue());
        value && value.getValue().isZero())
      ++zeroCount;
  });
  EXPECT_EQ(subCount, 0);
  EXPECT_EQ(zeroCount, 1);

  CheckMutatedOp check;
  plan->walk([&](CheckMutatedOp op) { check = op; });
  ASSERT_TRUE(check);
  EXPECT_TRUE(check.getCommitted());
#if LLVM_ENABLE_STATS
  EXPECT_EQ(statValue(*rawExecute, "num-attempts") - attemptsBefore, 1u);
  EXPECT_EQ(statValue(*rawExecute, "num-hits") - hitsBefore, 1u);
  EXPECT_EQ(statValue(*rawExecute, "num-restores") - restoresBefore, 0u);
#endif
}

TEST(PlanExecutionTest, RecipeConvertLeavesRegisteredPassesUnchanged) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() -> i32 {
          %c = arith.constant 0 : i32
          return %c : i32
        }
      }
    } : !mutate.entry
    mutate.apply_pass "arith-law-walk-convert" %0 options = {"max-steps" = 2 : i64, "rng-seed" = 5 : i64} : !mutate.entry
    %1 = mutate.check_mutated %0, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  PlanModuleOp plan = findPlan(module.get());
  ASSERT_TRUE(plan);
  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  pm.addPass(createMutateRecipeConvertPass());
  ASSERT_TRUE(succeeded(pm.run(plan)));
  int applyCount = 0;
  plan->walk([&](ApplyPassOp op) {
    ++applyCount;
    EXPECT_EQ(op.getPassName(), "arith-law-walk-convert");
  });
  EXPECT_EQ(applyCount, 1);
  plan->walk([&](GetLawOp) { FAIL() << "unexpected get_law expansion"; });
}

TEST(PlanExecutionTest, SameHandleCheckMutatedReportsUnchangedAsNotCommitted) {
  auto module = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant 1 : i32
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.check_mutated %0, %0 : !mutate.result
  }
}
)mlir");
  ASSERT_TRUE(module);
  ASSERT_TRUE(runExecutePlan(module.get()));
  CheckMutatedOp check;
  findPlan(module.get())->walk([&](CheckMutatedOp op) { check = op; });
  ASSERT_TRUE(check);
  EXPECT_FALSE(check.getCommitted());
}

TEST(MutateImplementStrategyTest, RejectsUnknownStrategy) {
  ensurePlanAndTestPasses();
  PassManager pm(&mutationContext(), PlanModuleOp::getOperationName());
  std::string err;
  llvm::raw_string_ostream es(err);
  EXPECT_TRUE(succeeded(
      parsePassPipeline("mutate-implement{strategy=arith-law-walk}", pm, es)));
  EXPECT_TRUE(succeeded(
      parsePassPipeline("mutate-implement{strategy=bitflip}", pm, es)));
  EXPECT_TRUE(failed(parsePassPipeline(
      "mutate-implement{strategy=no-such-strategy}", pm, es)));

  MutationPipelineOptions pipelineOptions;
  EXPECT_TRUE(succeeded(
      pipelineOptions.parseFromString("strategy=arith-law-walk", es)));
  EXPECT_EQ(pipelineOptions.strategy.getValue(),
            SchedulingStrategy::ArithLawWalk);
  EXPECT_TRUE(failed(pipelineOptions.parseFromString("strategy=bogus", es)));
}

TEST(MutateImplementStrategyTest,
     PassPipelineTextStrategyOptionIsDeterministic) {
  StringRef input = R"mlir(module {
  func.func @f(%arg0: i32, %arg1: i32) -> i32 {
    %c0 = arith.constant 0 : i32
    %0 = arith.addi %arg0, %c0 : i32
    %1 = arith.addi %0, %arg1 : i32
    return %1 : i32
  }
})mlir";
  ensurePlanAndTestPasses();
  MutationPipelineOptions options;
  options.rngSeed = 7;
  options.maxSteps = 3;
  options.strategy = SchedulingStrategy::ArithLawWalk;

  auto runOnce = [&](const MutationPipelineOptions &opts) {
    return runMutation(input, opts,
                       [](PassManager &pm, const MutationPipelineOptions &o) {
                         buildMutationPipeline(pm, o);
                       });
  };
  auto normalizePrint = [](StringRef text) {
    auto parsed = parseSourceString<ModuleOp>(text, &mutationContext());
    std::string out = printModule(*parsed);
    out.pop_back(); // trailing newline
    return out;
  };
  auto first = runOnce(options);
  auto second = runOnce(options);
  ASSERT_TRUE(succeeded(first));
  ASSERT_TRUE(succeeded(second));
  EXPECT_EQ(*first, *second);
  EXPECT_EQ(first->find("mutate."), std::string::npos);

  MutationPipelineOptions zeroSteps;
  zeroSteps.rngSeed = options.rngSeed;
  zeroSteps.maxSteps = 0;
  zeroSteps.strategy = SchedulingStrategy::ArithLawWalk;
  bool zeroChanged = true;
  auto unchanged = runMutation(
      input, zeroSteps,
      [](PassManager &pm, const MutationPipelineOptions &o) {
        buildMutationPipeline(pm, o);
      },
      &zeroChanged);
  ASSERT_TRUE(succeeded(unchanged));
  EXPECT_FALSE(zeroChanged);
  EXPECT_EQ(*unchanged, normalizePrint(input));
  EXPECT_NE(*first, *unchanged);

  // Trailing newlines and blank lines in the input are not a mutation.
  std::string trailingInput = (input + "\n\n").str();
  bool trailingChanged = true;
  auto trailingOut = runMutation(
      trailingInput, zeroSteps,
      [](PassManager &pm, const MutationPipelineOptions &o) {
        buildMutationPipeline(pm, o);
      },
      &trailingChanged);
  ASSERT_TRUE(succeeded(trailingOut));
  EXPECT_FALSE(trailingChanged);
  EXPECT_EQ(*trailingOut, *unchanged);

  bool bitflipChanged = false;
  MutationPipelineOptions bitflipOneStep;
  bitflipOneStep.rngSeed = 0;
  bitflipOneStep.maxSteps = 1;
  auto bitflipOut = runMutation(
      StringRef("module {\n  func.func @f() {\n    %c = arith.constant 1 : "
                "i32\n    return\n  }\n}\n"),
      bitflipOneStep,
      [](PassManager &pm, const MutationPipelineOptions &o) {
        buildMutationPipeline(pm, o);
      },
      &bitflipChanged);
  ASSERT_TRUE(succeeded(bitflipOut));
  EXPECT_TRUE(bitflipChanged);
}

TEST(PlanExecutionTest, UnloweredPlanActionsFailExecution) {
  auto scheduleModule = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant 1 : i32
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
  ASSERT_TRUE(scheduleModule);
  EXPECT_NE(runExecutePlanExpectFailure(scheduleModule.get())
                .find("unhandled plan operation"),
            std::string::npos);

  auto bitflipModule = parsePlanModule(R"mlir(module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant 1 : i32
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
  ASSERT_TRUE(bitflipModule);
  EXPECT_NE(runExecutePlanExpectFailure(bitflipModule.get())
                .find("unhandled plan operation"),
            std::string::npos);
}
