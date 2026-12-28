//===- MutateOps.cpp - Mutate dialect ops -------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/RegionKindInterface.h"
#include "mlir/IR/SymbolTable.h"
#include "llvm/ADT/STLExtras.h"

using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Mutate/MutateOps.cpp.inc"

//===----------------------------------------------------------------------===//
// Mutate ops.
//===----------------------------------------------------------------------===//

// Entry payload invariant shared by Mutate_EntryOp and Mutate_BitflipOp: the
// body region holds exactly one operation, a builtin.module.
static ::mlir::LogicalResult verifyEntryBody(::mlir::Operation *op,
                                             ::mlir::Region &body) {
  if (!body.hasOneBlock())
    return op->emitOpError("expected a single block body region");
  if (!llvm::hasSingleElement(body.front()))
    return op->emitOpError("expected exactly one operation in the body region");
  if (!::mlir::isa<::mlir::ModuleOp>(body.front().front()))
    return op->emitOpError(
        "expected the body region to contain a builtin.module");
  return ::mlir::success();
}

::mlir::LogicalResult EntryOp::verify() {
  return verifyEntryBody(*this, getBody());
}

::mlir::LogicalResult BitflipOp::verify() {
  return verifyEntryBody(*this, getBody());
}
