//===- StrategyOps.cpp - Strategy dialect ops ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

#include "Dialect/Mutate/MutateOps.h"

#include "llvm/ADT/SmallVector.h"

using namespace mlir;
using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Strategy/StrategyOps.cpp.inc"

namespace mlir::mutator {

//===----------------------------------------------------------------------===//
// Bitflip verification.
//===----------------------------------------------------------------------===//

LogicalResult BitflipOp::verify() {
  // Target selection happens at execution time; the verifier can only
  // check that the target is a for_each iteration handle.
  auto arg = dyn_cast<BlockArgument>(getOp());
  if (!arg || !isa_and_nonnull<ForEachOp>(arg.getOwner()->getParentOp()))
    return emitOpError("requires a mutate.for_each iteration handle");
  return success();
}

//===----------------------------------------------------------------------===//
// Memory effects: reads and writes on the handles, an unassociated write
// for the payload (after the transform dialect).
//===----------------------------------------------------------------------===//

void BitflipOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
  effects.emplace_back(MemoryEffects::Write::get());
}

void GetAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
}

void ChangeAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Read::get(), &getAttrMutable());
  effects.emplace_back(MemoryEffects::Write::get());
}

} // namespace mlir::mutator
