//===- MutationPoolTest.cpp - Mutation pool unit tests --------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationPool.h"

#include "gtest/gtest.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {
constexpr const char *poolSortednessProbe[] = {
    "acc.atomic.read",
    "arith.addi",
    "arith.andi",
    "arith.constant",
};
} // namespace

TEST(MutationPoolTest, ContextIdentityStable) {
  mlir::MLIRContext &first = mlir::mutator::mutationContext();
  mlir::MLIRContext &second = mlir::mutator::mutationContext();
  EXPECT_EQ(&first, &second);
}

TEST(MutationPoolTest, PoolIdentityStable) {
  const std::vector<std::string> &first = mlir::mutator::mutationPool();
  const std::vector<std::string> &second = mlir::mutator::mutationPool();
  EXPECT_EQ(&first, &second);
}

TEST(MutationPoolTest, PoolIsSorted) {
  const std::vector<std::string> &pool = mlir::mutator::mutationPool();
  EXPECT_TRUE(std::is_sorted(pool.begin(), pool.end()));
}

TEST(MutationPoolTest, PoolCoversKnownRegisteredOps) {
  const std::vector<std::string> &pool = mlir::mutator::mutationPool();
  for (const char *name : poolSortednessProbe)
    EXPECT_NE(std::find(pool.begin(), pool.end(), std::string(name)),
              pool.end())
        << name << " missing from the mutation pool";
}
