//===- Pipelines.cpp - Conversion stage pipeline ----------------*- C++ -*-===//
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

void buildConversionPipeline(OpPassManager &pm) {
  // Same-dialect expansion: fill the scheduled actions' primitive programs.
  pm.addPass(createStrategyBitflipConvertPass());
}

} // namespace mlir::mutator
