//===- Bitflip.h - Bitflip-attr mutation pass ------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_TRANSFORMS_BITFLIP_H
#define MUTATOR_TRANSFORMS_BITFLIP_H

#include "Transforms/Passes.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORBITFLIPPASS
#include "Transforms/Passes.h.inc"

struct BitflipPass : impl::MutatorBitflipPassBase<BitflipPass> {
  std::mt19937 rng;
  BitflipPass() = default;
  BitflipPass(MutatorBitflipPassOptions options);
  void runOnOperation() override;
};

} // namespace mlir::mutator

#endif // MUTATOR_TRANSFORMS_BITFLIP_H
