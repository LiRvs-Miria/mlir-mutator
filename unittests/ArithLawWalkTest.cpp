//===- ArithLawWalkTest.cpp - Arith law-walk evidence tests -----*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Passes.h"

#include "gtest/gtest.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/Matchers.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"

#include "llvm/ADT/APInt.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

using namespace mlir;

namespace {

// Z/2^n evaluator: n-bit ops as arithmetic modulo 2^n.
struct Evaluator {
  llvm::DenseMap<Value, APInt> memo;
  ArrayRef<int64_t> args;

  APInt eval(Value value) {
    auto it = memo.find(value);
    if (it != memo.end())
      return it->second;
    APInt result = compute(value);
    memo.try_emplace(value, result);
    return result;
  }

private:
  APInt compute(Value value) {
    if (auto arg = dyn_cast<BlockArgument>(value)) {
      unsigned width = cast<IntegerType>(arg.getType()).getWidth();
      return APInt(width, static_cast<uint64_t>(args[arg.getArgNumber()]),
                   /*isSigned=*/true);
    }
    Operation *op = value.getDefiningOp();
    if (auto constant = dyn_cast<arith::ConstantOp>(op))
      return cast<IntegerAttr>(constant.getValue()).getValue();
    if (auto add = dyn_cast<arith::AddIOp>(op))
      return eval(add.getLhs()) + eval(add.getRhs());
    if (auto sub = dyn_cast<arith::SubIOp>(op))
      return eval(sub.getLhs()) - eval(sub.getRhs());
    if (auto mul = dyn_cast<arith::MulIOp>(op))
      return eval(mul.getLhs()) * eval(mul.getRhs());
    if (auto trunc = dyn_cast<arith::TruncIOp>(op))
      return eval(trunc.getIn())
          .trunc(cast<IntegerType>(trunc.getType()).getWidth());
    if (auto ext = dyn_cast<arith::ExtSIOp>(op))
      return eval(ext.getIn())
          .sext(cast<IntegerType>(ext.getType()).getWidth());
    llvm_unreachable("value outside the evaluator's scope");
  }
};

// The 18 law hit shapes.
struct LawShape {
  StringRef name;
  StringRef module;
  SmallVector<int64_t, 2> args;
};

const LawShape lawShapes[] = {
    {"add-zero",
     R"mlir(
module { func.func @f() -> i32 {
  %x = arith.constant 7 : i32
  %z = arith.constant 0 : i32
  %0 = arith.addi %x, %z : i32
  return %0 : i32
} })mlir",
     {}},
    {"sub-self",
     R"mlir(
module { func.func @f(%arg0: i32) -> i32 {
  %0 = arith.subi %arg0, %arg0 : i32
  return %0 : i32
} })mlir",
     {42}},
    {"sub-zero",
     R"mlir(
module { func.func @f() -> i32 {
  %x = arith.constant 7 : i32
  %z = arith.constant 0 : i32
  %0 = arith.subi %x, %z : i32
  return %0 : i32
} })mlir",
     {}},
    {"mul-one",
     R"mlir(
module { func.func @f() -> i32 {
  %x = arith.constant 7 : i32
  %one = arith.constant 1 : i32
  %0 = arith.muli %x, %one : i32
  return %0 : i32
} })mlir",
     {}},
    {"mul-zero",
     R"mlir(
module { func.func @f() -> i32 {
  %x = arith.constant 7 : i32
  %z = arith.constant 0 : i32
  %0 = arith.muli %x, %z : i32
  return %0 : i32
} })mlir",
     {}},
    {"add-comm",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %0 = arith.addi %a, %b : i32
  return %0 : i32
} })mlir",
     {}},
    {"mul-comm",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 7 : i32
  %b = arith.constant 3 : i32
  %0 = arith.muli %a, %b : i32
  return %0 : i32
} })mlir",
     {}},
    {"add-sub-cancel-l",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %s = arith.subi %a, %b : i32
  %0 = arith.addi %s, %b : i32
  return %0 : i32
} })mlir",
     {}},
    {"add-sub-cancel-r",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %s = arith.subi %a, %b : i32
  %0 = arith.addi %b, %s : i32
  return %0 : i32
} })mlir",
     {}},
    {"sub-add-cancel-l",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %s = arith.addi %a, %b : i32
  %0 = arith.subi %s, %b : i32
  return %0 : i32
} })mlir",
     {}},
    {"sub-add-cancel-r",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %s = arith.addi %a, %b : i32
  %0 = arith.subi %s, %a : i32
  return %0 : i32
} })mlir",
     {}},
    {"sub-sub-cancel",
     R"mlir(
module { func.func @f() -> i32 {
  %a = arith.constant 5 : i32
  %b = arith.constant 9 : i32
  %inner = arith.subi %a, %b : i32
  %0 = arith.subi %a, %inner : i32
  return %0 : i32
} })mlir",
     {}},
    {"add-mul-neg-r",
     R"mlir(
module { func.func @f(%arg0: i32, %arg1: i32) -> i32 {
  %neg = arith.constant -1 : i32
  %m = arith.muli %neg, %arg1 : i32
  %0 = arith.addi %arg0, %m : i32
  return %0 : i32
} })mlir",
     {3, 9}},
    {"add-mul-neg-l",
     R"mlir(
module { func.func @f(%arg0: i32, %arg1: i32) -> i32 {
  %neg = arith.constant -1 : i32
  %m = arith.muli %neg, %arg1 : i32
  %0 = arith.addi %m, %arg0 : i32
  return %0 : i32
} })mlir",
     {3, 9}},
    {"mul-const-merge",
     R"mlir(
module { func.func @f() -> i32 {
  %x = arith.constant 7 : i32
  %c3 = arith.constant 3 : i32
  %c5 = arith.constant 5 : i32
  %inner = arith.muli %x, %c3 : i32
  %0 = arith.muli %inner, %c5 : i32
  return %0 : i32
} })mlir",
     {}},
    {"trunc-trunc",
     R"mlir(
module { func.func @f(%arg0: i64) -> i16 {
  %t = arith.trunci %arg0 : i64 to i32
  %0 = arith.trunci %t : i32 to i16
  return %0 : i16
} })mlir",
     {0x123456789ABCDE}},
    {"ext-ext",
     R"mlir(
module { func.func @f(%arg0: i16) -> i64 {
  %e = arith.extsi %arg0 : i16 to i32
  %0 = arith.extsi %e : i32 to i64
  return %0 : i64
} })mlir",
     {-5}},
    {"trunc-of-ext",
     R"mlir(
module { func.func @f(%arg0: i64) -> i32 {
  %e = arith.extsi %arg0 : i64 to i128
  %0 = arith.trunci %e : i128 to i32
  return %0 : i32
} })mlir",
     {999}},
};

// Budget 4 rewrites every admittable op in the shapes.
bool runLawWalk(ModuleOp module, MLIRContext *context) {
  mlir::mutator::MutatorArithLawWalkPassOptions options;
  options.rngSeed = 42;
  options.maxSteps = 4;
  PassManager pm(context);
  pm.addPass(mlir::mutator::createMutatorArithLawWalkPass(options));
  return succeeded(pm.run(module));
}

} // namespace

// Soundness: every shape keeps its Z/2^n value after the walk.
TEST(ArithLawWalkTest, AllLawsPreserveZ2nValue) {
  MLIRContext context;
  context.loadDialect<arith::ArithDialect>();
  context.loadDialect<func::FuncDialect>();
  for (const LawShape &shape : lawShapes) {
    auto module = parseSourceString<ModuleOp>(shape.module, &context);
    ASSERT_TRUE(module) << shape.name.str();
    func::FuncOp func = *module->getOps<func::FuncOp>().begin();
    Block &body = func.getBody().front();

    Evaluator before;
    before.args = shape.args;
    APInt expected = before.eval(body.getTerminator()->getOperand(0));

    ASSERT_TRUE(runLawWalk(module.get(), &context)) << shape.name.str();

    Evaluator after;
    after.args = shape.args;
    APInt actual = after.eval(body.getTerminator()->getOperand(0));
    EXPECT_TRUE(expected == actual) << shape.name.str();
  }
}

// Legality: the mutated module must round-trip through the parser with
// verification on.
TEST(ArithLawWalkTest, OutputRoundTrips) {
  MLIRContext context;
  context.loadDialect<arith::ArithDialect>();
  context.loadDialect<func::FuncDialect>();
  for (const LawShape &shape : lawShapes) {
    auto module = parseSourceString<ModuleOp>(shape.module, &context);
    ASSERT_TRUE(module) << shape.name.str();
    ASSERT_TRUE(runLawWalk(module.get(), &context)) << shape.name.str();

    std::string printed;
    llvm::raw_string_ostream os(printed);
    module->print(os);
    auto reparsed = parseSourceString<ModuleOp>(
        printed, ParserConfig(&context, /*verifyAfterParse=*/true));
    EXPECT_TRUE(reparsed) << shape.name.str();
  }
}

// Determinism: the same input and seed produce byte-identical output.
TEST(ArithLawWalkTest, DeterministicWithFixedSeed) {
  MLIRContext context;
  context.loadDialect<arith::ArithDialect>();
  context.loadDialect<func::FuncDialect>();
  StringRef text = lawShapes[0].module; // add-zero
  std::string first, second;
  for (std::string *out : {&first, &second}) {
    auto module = parseSourceString<ModuleOp>(text, &context);
    ASSERT_TRUE(module);
    ASSERT_TRUE(runLawWalk(module.get(), &context));
    llvm::raw_string_ostream os(*out);
    module->print(os);
  }
  EXPECT_EQ(first, second);
}

// Statistics: attempts, hits and restores stay visible per pass.
#if LLVM_ENABLE_STATS

unsigned statValue(mlir::Pass &pass, llvm::StringRef name) {
  for (mlir::Pass::Statistic *stat : pass.getStatistics())
    if (llvm::StringRef(stat->getName()) == name)
      return stat->getValue();
  return ~0u;
}

TEST(ArithLawWalkTest, Statistics) {
  MLIRContext context;
  context.loadDialect<arith::ArithDialect>();
  context.loadDialect<func::FuncDialect>();
  auto module = parseSourceString<ModuleOp>(lawShapes[0].module, &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorArithLawWalkPassOptions options;
  options.rngSeed = 42;
  options.maxSteps = 3;
  PassManager pm(&context);
  auto pass = mlir::mutator::createMutatorArithLawWalkPass(options);
  mlir::Pass *raw = pass.get();
  pm.addPass(std::move(pass));
  // Statistics are class-static and shared across pass instances in the
  // process; assert on the delta of this run, not the absolute value.
  unsigned beforeAttempts = statValue(*raw, "num-attempts");
  unsigned beforeHits = statValue(*raw, "num-hits");
  unsigned beforeRestores = statValue(*raw, "num-restores");
  ASSERT_TRUE(succeeded(pm.run(module.get())));
  EXPECT_EQ(statValue(*raw, "num-attempts") - beforeAttempts, 3u);
  EXPECT_EQ(statValue(*raw, "num-hits") - beforeHits, 3u);
  EXPECT_EQ(statValue(*raw, "num-restores") - beforeRestores, 0u);
}

#endif // LLVM_ENABLE_STATS
