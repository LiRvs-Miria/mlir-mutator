//===- Passes.cpp - Mutation pass factory definitions ---------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Transforms/Bitflip.h"

namespace mlir::mutator::impl {

std::unique_ptr<::mlir::Pass> createMutatorBitflipPass() {
  return std::make_unique<BitflipPass>();
}
std::unique_ptr<::mlir::Pass>
createMutatorBitflipPass(MutatorBitflipPassOptions options) {
  return std::make_unique<BitflipPass>(options);
}

} // namespace mlir::mutator::impl
