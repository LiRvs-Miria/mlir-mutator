//===- MutateOps.cpp - Mutate dialect ops -------------------------*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"

#include "Dialect/Mutate/MutateEffects.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/RegionKindInterface.h"
#include "mlir/IR/SymbolTable.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"

using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Mutate/MutateOps.cpp.inc"

namespace mlir::mutator {

//===----------------------------------------------------------------------===//
// Mutate entry verification.
//===----------------------------------------------------------------------===//

/// Body-payload check; the single-block shape is SizedRegion<1>'s job.
::mlir::LogicalResult EntryOp::verify() {
  Block &body = getBody().front();
  if (!llvm::hasSingleElement(body))
    return emitOpError("expected exactly one operation in the body region");
  if (!::mlir::isa<::mlir::ModuleOp>(body.front()))
    return emitOpError("expected the body region to contain a builtin.module");
  return ::mlir::success();
}

/// The body binds one iteration handle per target.
::mlir::LogicalResult ForEachOp::verify() {
  Block &body = getBody().front();
  if (body.getNumArguments() != 1 ||
      !::mlir::isa<OpType>(body.getArgument(0).getType()))
    return emitOpError("expects the region argument to be a mutate.op handle");
  return ::mlir::success();
}

//===----------------------------------------------------------------------===//
// Memory effects on plan handles and the payload IR resource.
//===----------------------------------------------------------------------===//

void EntryOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  producesHandles(getOperation()->getResults(), effects);
  onlyReadsPayload(effects);
  modifiesHandleBindings(effects);
}

void ScheduleOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getOpMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  modifiesHandleBindings(effects);
}

void RandomizeOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getEntryMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  onlyReadsPayload(effects);
  modifiesHandleBindings(effects);
}

void ForEachOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(MutableArrayRef<OpOperand>(&getListMutable(), 1), effects);
  producesHandles(getOperation()->getResults(), effects);
  modifiesHandleBindings(effects);
  modifiesPayload(effects);
}

void RewriteOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(getOperation()->getOpOperands(), effects);
  producesHandles(getOperation()->getResults(), effects);
  modifiesPayload(effects);
}

void CheckMutatedOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(getOperation()->getOpOperands(), effects);
  producesHandles(getOperation()->getResults(), effects);
  onlyReadsPayload(effects);
  modifiesHandleBindings(effects);
}

::mlir::LogicalResult ApplyPassOp::verify() {
  if (getPassName().empty())
    return emitOpError("pass_name must not be empty");
  return ::mlir::success();
}

void ApplyPassOp::getEffects(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  onlyReadsHandles(getOperation()->getOpOperands(), effects);
  modifiesPayload(effects);
  modifiesHandleBindings(effects);
}

} // namespace mlir::mutator
