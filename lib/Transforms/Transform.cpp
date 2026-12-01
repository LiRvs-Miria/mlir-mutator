//===- Transform.cpp - Mutation transform pass ----------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Transforms/Transform.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/Pass.h"

#include <random>

using namespace mlir;

struct mlir::mutator::TransformPass
    : PassWrapper<mlir::mutator::TransformPass, OperationPass<ModuleOp>> {
  TransformPass(unsigned mutationRngSeed) : rng(mutationRngSeed) {}

  void runOnOperation() override {}

  std::mt19937 rng;
};

std::unique_ptr<Pass> mlir::mutator::createTransformPass(unsigned mutationRngSeed) {
  return std::make_unique<mutator::TransformPass>(mutationRngSeed);
}
