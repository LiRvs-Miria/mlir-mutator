//===- StrategyOps.cpp - Strategy dialect ops ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

#include "Dialect/Mutate/MutateEffects.h"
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
  // Also require the operand to be this for_each's iteration block argument.
  auto arg = dyn_cast<BlockArgument>(getOp());
  if (!arg || arg.getOwner() != getOperation()->getBlock() ||
      !isa<ForEachOp>(arg.getOwner()->getParentOp()))
    return emitOpError("requires a mutate.for_each iteration handle");
  return success();
}

//===----------------------------------------------------------------------===//
// Memory effects on handles and on the payload IR resource.
//===----------------------------------------------------------------------===//

void BitflipOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getOpMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  modifiesPayload(effects);
}

void GetAttributeOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getOpMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  onlyReadsPayload(effects);
  modifiesHandleBindings(effects);
}

void ChangeAttributeOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(getOperation()->getOpOperands(), effects);
  modifiesPayload(effects);
}

void GetLawOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getEntryMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  onlyReadsPayload(effects);
  modifiesHandleBindings(effects);
}

void ApplyLawOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(getOperation()->getOpOperands(), effects);
  modifiesPayload(effects);
}

} // namespace mlir::mutator
