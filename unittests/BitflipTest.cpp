//===- BitflipTest.cpp - Bitflip primitive execution tests ----*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

#include "Mutator/MutationRegistry.h"

#include "gtest/gtest.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OpDefinition.h"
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

/// Runs the bitflip primitive program (get_attribute + change_attribute)
/// against a detached op holding `value` as its constant value attribute
/// and returns that attribute afterwards. A null result means the action
/// did not commit (pre-predicate or flip failure).
Attribute runFlip(TypedAttr value, std::mt19937 &rng) {
  MLIRContext &context = mlir::mutator::mutationContext();
  Block block;
  OpBuilder builder(&context);
  builder.setInsertionPointToEnd(&block);
  auto cst =
      arith::ConstantOp::create(builder, UnknownLoc::get(&context), value);
  Operation *op = cst.getOperation();

  auto get = mlir::mutator::GetAttributeOp::create(
      builder, UnknownLoc::get(&context),
      mlir::mutator::AttrType::get(&context), op->getResult(0));
  auto drawn = get.execute(op, rng);
  if (llvm::failed(drawn))
    return Attribute();

  auto change = mlir::mutator::ChangeAttributeOp::create(
      builder, UnknownLoc::get(&context), op->getResult(0), get.getAttr());
  if (!change.execute(op, *drawn, rng))
    return Attribute();
  return op->getAttr("value");
}

} // namespace

TEST(BitflipTest, IntFlipsExactlyOneBit) {
  auto value = IntegerAttr::get(IntegerType::get(&mutationContext(), 32), 1);
  auto flipped = dyn_cast<IntegerAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_EQ((flipped.getValue() ^ value.getValue()).popcount(), 1u);
}

TEST(BitflipTest, IntI1Inverts) {
  auto flipped = runFlip(BoolAttr::get(&mutationContext(), true), testRng());
  auto asBool = dyn_cast<BoolAttr>(flipped);
  ASSERT_TRUE(asBool);
  EXPECT_FALSE(asBool.getValue());
}

TEST(BitflipTest, FloatFlipsExactlyOneBit) {
  auto value = FloatAttr::get(Float32Type::get(&mutationContext()), 1.0);
  auto flipped = dyn_cast<FloatAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  llvm::APInt original = value.getValue().bitcastToAPInt();
  llvm::APInt result = flipped.getValue().bitcastToAPInt();
  EXPECT_EQ((original ^ result).popcount(), 1u);
}

TEST(BitflipTest, BoolAttrInvertsPreservingClass) {
  auto flipped = runFlip(BoolAttr::get(&mutationContext(), true), testRng());
  EXPECT_TRUE(dyn_cast<BoolAttr>(flipped) != nullptr);
}

TEST(BitflipTest, DenseIntFlipsExactlyOneBitOfOneElement) {
  auto value = DenseIntElementsAttr::get(
      RankedTensorType::get({1}, IntegerType::get(&mutationContext(), 32)),
      ArrayRef<APInt>{APInt(32, 2)});
  auto flipped = dyn_cast<DenseIntElementsAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_EQ((flipped.getValues<APInt>()[0] ^ APInt(32, 2)).popcount(), 1u);
}

TEST(BitflipTest, DenseSplatFlipsStoredValue) {
  auto value = DenseIntElementsAttr::get(
      RankedTensorType::get({3}, IntegerType::get(&mutationContext(), 32)),
      ArrayRef<APInt>{APInt(32, 5)});
  auto flipped = dyn_cast<DenseIntElementsAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_TRUE(flipped.isSplat());
  EXPECT_NE(flipped.getSplatValue<APInt>(), APInt(32, 5));
}

TEST(BitflipTest, DenseI1PackedFlipsExactlyOneElement) {
  auto value = DenseElementsAttr::get(
      RankedTensorType::get({9}, IntegerType::get(&mutationContext(), 1)),
      ArrayRef<bool>{false, true, false, true, false, true, false, true,
                     false});
  auto flipped = dyn_cast<DenseElementsAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  SmallVector<bool> before = llvm::to_vector(value.getValues<bool>());
  SmallVector<bool> after = llvm::to_vector(flipped.getValues<bool>());
  unsigned changed = 0;
  for (size_t i = 0; i < before.size(); ++i)
    if (after[i] != before[i])
      ++changed;
  EXPECT_EQ(changed, 1u);
}

TEST(BitflipTest, HugeSplatFlipsStoredValue) {
  auto value = DenseElementsAttr::get(
      RankedTensorType::get({10000}, IntegerType::get(&mutationContext(), 32)),
      APInt(32, 7));
  auto flipped = dyn_cast<DenseIntElementsAttr>(runFlip(value, testRng()));
  ASSERT_TRUE(flipped);
  EXPECT_TRUE(flipped.isSplat());
  EXPECT_NE(flipped.getSplatValue<APInt>(), APInt(32, 7));
}

TEST(BitflipTest, HugeNonSplatIsSkipped) {
  llvm::SmallVector<APInt> values(10000, APInt(32, 7));
  values[0] = APInt(32, 9);
  auto value = DenseIntElementsAttr::get(
      RankedTensorType::get({10000}, IntegerType::get(&mutationContext(), 32)),
      values);
  EXPECT_EQ(runFlip(value, testRng()), Attribute());
}

TEST(BitflipTest, EmptyDenseIsSkipped) {
  auto value = DenseElementsAttr::get(
      RankedTensorType::get({0}, IntegerType::get(&mutationContext(), 32)),
      ArrayRef<APInt>{});
  EXPECT_EQ(runFlip(value, testRng()), Attribute());
}

TEST(BitflipTest, NonConstantTargetFailsPrePredicate) {
  MLIRContext &context = mlir::mutator::mutationContext();
  Block block;
  OpBuilder builder(&context);
  builder.setInsertionPointToEnd(&block);
  auto cst1 = arith::ConstantOp::create(
      builder, UnknownLoc::get(&context),
      IntegerAttr::get(IntegerType::get(&context, 32), 1));
  auto cst2 = arith::ConstantOp::create(
      builder, UnknownLoc::get(&context),
      IntegerAttr::get(IntegerType::get(&context, 32), 2));
  auto add = arith::AddIOp::create(builder, UnknownLoc::get(&context),
                                   cst1.getResult(), cst2.getResult());
  Operation *op = add.getOperation();

  auto get = mlir::mutator::GetAttributeOp::create(
      builder, UnknownLoc::get(&context),
      mlir::mutator::AttrType::get(&context), add.getResult());
  EXPECT_TRUE(llvm::failed(get.execute(op, testRng())));
}
