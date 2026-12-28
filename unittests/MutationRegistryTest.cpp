//===- MutationRegistryTest.cpp - Mutation registry unit tests --------*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationRegistry.h"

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

TEST(MutationRegistryTest, ContextIdentityStable) {
  mlir::MLIRContext &first = mlir::mutator::mutationContext();
  mlir::MLIRContext &second = mlir::mutator::mutationContext();
  EXPECT_EQ(&first, &second);
}

TEST(MutationRegistryTest, PoolIdentityStable) {
  const std::vector<std::string> &first = mlir::mutator::mutationRegistry();
  const std::vector<std::string> &second = mlir::mutator::mutationRegistry();
  EXPECT_EQ(&first, &second);
}

TEST(MutationRegistryTest, PoolIsSorted) {
  const std::vector<std::string> &pool = mlir::mutator::mutationRegistry();
  EXPECT_TRUE(std::is_sorted(pool.begin(), pool.end()));
}

TEST(MutationRegistryTest, PoolCoversKnownRegisteredOps) {
  const std::vector<std::string> &pool = mlir::mutator::mutationRegistry();
  for (const char *name : poolSortednessProbe)
    EXPECT_NE(std::find(pool.begin(), pool.end(), std::string(name)),
              pool.end())
        << name << " missing from the mutation registry";
}
