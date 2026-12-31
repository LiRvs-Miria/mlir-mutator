//===- Pipelines.cpp - Lowering stage pipeline ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Pipelines.h"
#include "Passes/Passes.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

void buildLoweringPipeline(OpPassManager &pm) {
  pm.addPass(createMutateExecutePlanPass());
}

} // namespace mlir::mutator
