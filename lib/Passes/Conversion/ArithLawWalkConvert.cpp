//===- ArithLawWalkConvert.cpp - Arith law-walk conversion ------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/ArithLaws.h"
#include "Passes/Passes.h"

#include "mlir/IR/BuiltinOps.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_ARITHLAWWALKCONVERTPASS
#include "Passes/Passes.h.inc"

struct ArithLawWalkConvertPass
    : impl::ArithLawWalkConvertPassBase<ArithLawWalkConvertPass> {
  using impl::ArithLawWalkConvertPassBase<
      ArithLawWalkConvertPass>::ArithLawWalkConvertPassBase;

  void runOnOperation() override {
    std::mt19937 rng(rngSeed);
    ModuleOp root = getOperation();
    ArithLawTable lawTable(root->getContext());

    for (unsigned step = 0; step < maxSteps; ++step) {
      Operation *target = nullptr;
      const RewritePattern *chosen = lawTable.draw(root, rng, target);
      if (!chosen)
        return;
      ++numAttempts;
      if (ArithLawTable::apply(target, chosen))
        ++numHits;
      else
        ++numRestores;
    }
  }
};

} // namespace mlir::mutator
