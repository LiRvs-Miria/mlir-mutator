//===- Bitflip.cpp - Bitflip-attr mutation pass ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Transforms/Bitflip.h"

mlir::mutator::BitflipPass::BitflipPass(MutatorBitflipPassOptions options) {
  rng.seed(options.rngSeed);
}

void mlir::mutator::BitflipPass::runOnOperation() {}
