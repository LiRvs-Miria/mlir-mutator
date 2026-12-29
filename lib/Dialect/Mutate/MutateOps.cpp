//===- MutateOps.cpp - Mutate dialect ops -------------------------*- C++
//-*-===//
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

} // namespace mlir::mutator
