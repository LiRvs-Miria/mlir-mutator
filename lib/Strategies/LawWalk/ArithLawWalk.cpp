//===- ArithLawWalk.cpp - Arith law-walk mutation pass ----------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/Passes.h"

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORARITHLAWWALKPASS
#include "Strategies/Passes.h.inc"

struct MutatorArithLawWalkPass
    : impl::MutatorArithLawWalkPassBase<MutatorArithLawWalkPass> {
  using impl::MutatorArithLawWalkPassBase<
      MutatorArithLawWalkPass>::MutatorArithLawWalkPassBase;

  void runOnOperation() override;
};

void MutatorArithLawWalkPass::runOnOperation() {
  // Framework skeleton: no strategy logic yet.
}

} // namespace mlir::mutator
