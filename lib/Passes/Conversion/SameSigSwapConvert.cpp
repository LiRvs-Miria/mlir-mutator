//===- SameSigSwapConvert.cpp - Same-sig-swap conversion --------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Passes.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_SAMESIGSWAPCONVERTPASS
#include "Passes/Passes.h.inc"

struct SameSigSwapConvertPass
    : impl::SameSigSwapConvertPassBase<SameSigSwapConvertPass> {
  using impl::SameSigSwapConvertPassBase<
      SameSigSwapConvertPass>::SameSigSwapConvertPassBase;

  void runOnOperation() override;
};

void SameSigSwapConvertPass::runOnOperation() {
  // Framework skeleton: no strategy logic yet.
}

} // namespace mlir::mutator
