//===- BitflipTest.cpp - Bitflip strategy unit tests ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Strategies/Bitflip/BitflipUtils.h"

#include "Mutator/MutationRegistry.h"

#include "gtest/gtest.h"

#include "mlir/Dialect/LLVMIR/LLVMAttrs.h"
#include "mlir/Dialect/LLVMIR/LLVMMemoryOps.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"

#include "Strategies/Passes.h"

#include "llvm/ADT/Statistic.h"

#include <random>

using namespace mlir;

namespace {
std::mt19937 &testRng() {
  static std::mt19937 rng(0);
  return rng;
}

// Pass statistics are llvm::Statistic-based and only exist in builds with
// LLVM_ENABLE_STATS; the accessors below do not compile otherwise.
#if LLVM_ENABLE_STATS
unsigned statValue(Pass *pass, StringRef name) {
  for (Pass::Statistic *stat : pass->getStatistics())
    if (StringRef(stat->getName()) == name)
      return stat->getValue();
  return ~0u;
}
#endif // LLVM_ENABLE_STATS
} // namespace

TEST(BitflipTest, IntFlipsExactlyOneBit) {
  MLIRContext context;
  IntegerType type = IntegerType::get(&context, 32);
  auto attr = IntegerAttr::get(type, APInt(32, 1));
  auto flipped = mlir::dyn_cast<IntegerAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  APInt diff = flipped.getValue() ^ attr.getValue();
  EXPECT_EQ(diff.popcount(), 1u);
  EXPECT_NE(flipped.getValue(), attr.getValue());
}

TEST(BitflipTest, IntI1Inverts) {
  MLIRContext context;
  IntegerType type = IntegerType::get(&context, 1);
  auto attr = IntegerAttr::get(type, APInt(1, 0));
  auto flipped = mlir::dyn_cast<IntegerAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_EQ(flipped.getValue(), APInt(1, 1));
}

TEST(BitflipTest, FloatFlipsExactlyOneBit) {
  MLIRContext context;
  Float32Type type = Float32Type::get(&context);
  APInt original(32, 0x3F800000u);
  auto attr = FloatAttr::get(type, APFloat(APFloat::IEEEsingle(), original));
  auto flipped =
      mlir::dyn_cast<FloatAttr>(mlir::mutator::flipAttribute(attr, testRng()));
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
  auto flipped = mlir::dyn_cast<DenseTypedElementsAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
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
  auto flipped = mlir::dyn_cast<DenseTypedElementsAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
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
  auto flipped = mlir::dyn_cast<DenseTypedElementsAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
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
  EXPECT_FALSE(mlir::mutator::flipAttribute(attr, testRng()));
}

TEST(BitflipTest, UnsupportedAttrReturnsNull) {
  MLIRContext context;
  auto attr = StringAttr::get(&context, "x");
  EXPECT_FALSE(mlir::mutator::flipAttribute(attr, testRng()));
}

#if LLVM_ENABLE_STATS
TEST(BitflipPassStats, SingleConstantAttemptAndHit) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto module = mlir::parseSourceString<ModuleOp>(
      "module { func.func @f(%arg0: i32) -> i32 {\n"
      "  %c = arith.constant 1 : i32\n"
      "  return %c : i32\n"
      "} }",
      &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorBitflipPassOptions options;
  auto pass = mlir::mutator::createMutatorBitflipPass(options);
  Pass *raw = pass.get();
  PassManager pm(&context);
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(*module)));
  EXPECT_EQ(statValue(raw, "num-attempts"), 1u);
  EXPECT_EQ(statValue(raw, "num-hits"), 1u);
  EXPECT_EQ(statValue(raw, "num-restores"), 0u);
}

TEST(BitflipPassStats, EmptyDenseNoHit) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto module = mlir::parseSourceString<ModuleOp>(
      "module { func.func @f() -> tensor<0xi32> {\n"
      "  %c = arith.constant dense<> : tensor<0xi32>\n"
      "  return %c : tensor<0xi32>\n"
      "} }",
      &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorBitflipPassOptions options;
  auto pass = mlir::mutator::createMutatorBitflipPass(options);
  Pass *raw = pass.get();
  PassManager pm(&context);
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(*module)));
  // The pool gate includes flip-ability, so the empty dense never becomes
  // a candidate and no attempt is spent.
  EXPECT_EQ(statValue(raw, "num-attempts"), 0u);
  EXPECT_EQ(statValue(raw, "num-hits"), 0u);
  EXPECT_EQ(statValue(raw, "num-restores"), 0u);
}

TEST(BitflipPassStats, MaxStepsCommitsTwoFlips) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto module =
      mlir::parseSourceString<ModuleOp>("module { func.func @f() -> i32 {\n"
                                        "  %a = arith.constant 3 : i32\n"
                                        "  %b = arith.constant 5 : i32\n"
                                        "  %0 = arith.addi %a, %b : i32\n"
                                        "  return %0 : i32\n"
                                        "} }",
                                        &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorBitflipPassOptions options;
  options.maxSteps = 2;
  auto pass = mlir::mutator::createMutatorBitflipPass(options);
  Pass *raw = pass.get();
  PassManager pm(&context);
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(*module)));
  EXPECT_EQ(statValue(raw, "num-attempts"), 2u);
  EXPECT_EQ(statValue(raw, "num-hits"), 2u);
  EXPECT_EQ(statValue(raw, "num-restores"), 0u);
}

TEST(BitflipPassStats, PoolExhaustionCapsHits) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto module =
      mlir::parseSourceString<ModuleOp>("module { func.func @f() -> i32 {\n"
                                        "  %c = arith.constant 1 : i32\n"
                                        "  return %c : i32\n"
                                        "} }",
                                        &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorBitflipPassOptions options;
  options.maxSteps = 3;
  auto pass = mlir::mutator::createMutatorBitflipPass(options);
  Pass *raw = pass.get();
  PassManager pm(&context);
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(*module)));
  EXPECT_EQ(statValue(raw, "num-attempts"), 1u);
  EXPECT_EQ(statValue(raw, "num-hits"), 1u);
  EXPECT_EQ(statValue(raw, "num-restores"), 0u);
}
#endif // LLVM_ENABLE_STATS

TEST(BitflipPassScope, NonConstantAttrsUntouched) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto module = mlir::parseSourceString<ModuleOp>(
      "module {\n"
      "  llvm.func @f(%p: !llvm.ptr, %v: i32) {\n"
      "    %c = arith.constant 1 : i32\n"
      "    llvm.store %v, %p atomic monotonic <alignment = 16> : i32, "
      "!llvm.ptr\n"
      "    llvm.return\n"
      "  }\n"
      "}",
      &context);
  ASSERT_TRUE(module);
  mlir::mutator::MutatorBitflipPassOptions options;
  auto pass = mlir::mutator::createMutatorBitflipPass(options);
  PassManager pm(&context);
  pm.addPass(std::move(pass));
  ASSERT_TRUE(succeeded(pm.run(*module)));
  bool sawStore = false;
  module->walk([&](mlir::LLVM::StoreOp store) {
    sawStore = true;
    EXPECT_TRUE(
        isa<mlir::LLVM::AtomicOrderingAttr>(store->getAttr("ordering")));
  });
  EXPECT_TRUE(sawStore);
}

TEST(BitflipTest, BoolAttrInvertsPreservingClass) {
  MLIRContext &context = mlir::mutator::mutationContext();
  auto attr = BoolAttr::get(&context, true);
  auto flipped =
      mlir::dyn_cast<BoolAttr>(mlir::mutator::flipAttribute(attr, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_FALSE(flipped.getValue());
}

TEST(BitflipTest, HugeSplatFlipsStoredValue) {
  MLIRContext context;
  RankedTensorType type =
      RankedTensorType::get({4294967296}, IntegerType::get(&context, 32));
  auto attr = DenseElementsAttr::get(type, APInt(32, 1));
  ASSERT_TRUE(attr.isSplat());
  auto flipped = mlir::dyn_cast<DenseTypedElementsAttr>(
      mlir::mutator::flipAttribute(attr, testRng()));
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
  EXPECT_FALSE(mlir::mutator::flipAttribute(attr, testRng()));
}
