//===- BitflipTest.cpp - Bitflip flip machinery + action tests -*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/FlipUtils.h"
#include "Mutator/MutationRegistry.h"
#include "Passes/Passes.h"

#include "gtest/gtest.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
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

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"

#include <random>

using namespace mlir;
using namespace mlir::mutator;

namespace {

std::mt19937 &testRng() {
  static std::mt19937 rng(42);
  return rng;
}

} // namespace

TEST(BitflipTest, IntFlipsExactlyOneBit) {
  MLIRContext context;
  auto attr =
      IntegerAttr::get(IntegerType::get(&context, 32), APInt(32, 0x12345678u));
  auto flipped = dyn_cast<IntegerAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  APInt diff = flipped.getValue() ^ attr.getValue();
  EXPECT_EQ(diff.popcount(), 1u);
  EXPECT_NE(flipped.getValue(), attr.getValue());
}

TEST(BitflipTest, IntI1Inverts) {
  MLIRContext context;
  IntegerType type = IntegerType::get(&context, 1);
  auto attr = IntegerAttr::get(type, APInt(1, 0));
  auto flipped = dyn_cast<IntegerAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_EQ(flipped.getValue(), APInt(1, 1));
}

TEST(BitflipTest, FloatFlipsExactlyOneBit) {
  MLIRContext context;
  Float32Type type = Float32Type::get(&context);
  APInt original(32, 0x3F800000u);
  auto attr = FloatAttr::get(type, APFloat(APFloat::IEEEsingle(), original));
  auto flipped = dyn_cast<FloatAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  APInt diff = flipped.getValue().bitcastToAPInt() ^ original;
  EXPECT_EQ(diff.popcount(), 1u);
}

TEST(BitflipTest, DenseIntFlipsExactlyOneBitOfOneElement) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({3}, IntegerType::get(&context, 32));
  auto attr = DenseElementsAttr::get(
      type, llvm::ArrayRef<APInt>{APInt(32, 1), APInt(32, 2), APInt(32, 3)});
  auto flipped =
      dyn_cast<DenseTypedElementsAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  SmallVector<APInt> before = llvm::to_vector(attr.getValues<APInt>());
  SmallVector<APInt> after = llvm::to_vector(flipped.getValues<APInt>());
  ASSERT_EQ(before.size(), after.size());
  unsigned changed = 0;
  for (size_t i = 0; i < before.size(); ++i) {
    APInt diff = after[i] ^ before[i];
    if (diff.isZero())
      continue;
    ++changed;
    EXPECT_EQ(diff.popcount(), 1u);
  }
  EXPECT_EQ(changed, 1u);
}

TEST(BitflipTest, DenseSplatFlipsStoredValue) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({4}, IntegerType::get(&context, 32));
  auto attr = DenseElementsAttr::get(type, APInt(32, 5));
  auto flipped =
      dyn_cast<DenseTypedElementsAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  ASSERT_TRUE(flipped.isSplat());
  APInt diff = flipped.getSplatValue<APInt>() ^ attr.getSplatValue<APInt>();
  EXPECT_EQ(diff.popcount(), 1u);
}

TEST(BitflipTest, DenseI1PackedFlipsExactlyOneElement) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({9}, IntegerType::get(&context, 1));
  auto attr = DenseElementsAttr::get(
      type, llvm::ArrayRef<bool>{false, true, false, true, false, true, false,
                                 true, false});
  auto flipped =
      dyn_cast<DenseTypedElementsAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  SmallVector<bool> before = llvm::to_vector(attr.getValues<bool>());
  SmallVector<bool> after = llvm::to_vector(flipped.getValues<bool>());
  unsigned changed = 0;
  for (size_t i = 0; i < before.size(); ++i)
    if (after[i] != before[i])
      ++changed;
  EXPECT_EQ(changed, 1u);
}

TEST(BitflipTest, EmptyDenseReturnsNull) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({0}, IntegerType::get(&context, 32));
  auto attr = DenseElementsAttr::get(type, llvm::ArrayRef<APInt>{});
  EXPECT_FALSE(flipAttribute(attr, testRng()));
}

TEST(BitflipTest, UnsupportedAttrReturnsNull) {
  MLIRContext context;
  auto attr = StringAttr::get(&context, "x");
  EXPECT_FALSE(flipAttribute(attr, testRng()));
}

TEST(BitflipTest, BoolAttrInvertsPreservingClass) {
  MLIRContext context;
  auto attr = BoolAttr::get(&context, true);
  auto flipped = dyn_cast<BoolAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_FALSE(flipped.getValue());
}

TEST(BitflipTest, HugeSplatFlipsStoredValue) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({4294967296}, IntegerType::get(&context, 32));
  auto attr = DenseElementsAttr::get(type, APInt(32, 1));
  ASSERT_TRUE(attr.isSplat());
  auto flipped =
      dyn_cast<DenseTypedElementsAttr>(flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  ASSERT_TRUE(flipped.isSplat());
  APInt diff = flipped.getSplatValue<APInt>() ^ attr.getSplatValue<APInt>();
  EXPECT_EQ(diff.popcount(), 1u);
}

TEST(BitflipTest, HugeNonSplatIsSkipped) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({5000}, IntegerType::get(&context, 32));
  llvm::SmallVector<APInt> values;
  for (unsigned i = 0; i < 5000; ++i)
    values.push_back(APInt(32, i));
  auto attr = DenseElementsAttr::get(type, values);
  ASSERT_FALSE(attr.isSplat());
  EXPECT_FALSE(flipAttribute(attr, testRng()));
}

namespace {

/// Parses a plan with one pre-scheduled bitflip action over an entry
/// holding `body`, and runs the bitflip lowering pass over it. Returns
/// the owning module (the plan lives inside it).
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
    %2 = mutate.front %1 : !mutate.op
    %3 = strategy.bitflip %2 : !mutate.op {
      %a = strategy.get_attribute %2 : !strategy.attr
      strategy.change_attribute %2, %a
    }
    %4 = mutate.rewrite %3, %0 : !mutate.entry
    %5 = mutate.check_mutated %4, %0 : !mutate.result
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
  pm.addPass(createStrategyBitflipPass());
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
