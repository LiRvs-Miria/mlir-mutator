//===- Pipelines.cpp - Transform stage pipeline ----------------*- C++ -*-===//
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

void buildTransformPipeline(OpPassManager &pm,
                            const MutateImplementPassOptions &options) {
  pm.addPass(createMutateImplementPass(options));
}

} // namespace mlir::mutator
