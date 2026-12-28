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
#include "mlir/IR/Matchers.h"
#include "mlir/IR/RegionKindInterface.h"
#include "mlir/IR/SymbolTable.h"
#include "llvm/ADT/STLExtras.h"

using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Mutate/MutateOps.cpp.inc"

//===----------------------------------------------------------------------===//
// Mutate ops.
//===----------------------------------------------------------------------===//

namespace mlir::mutator {

/// Whether a seeded flip can apply to `attr`; only caller is
/// BitflipOp::matches.
static bool isFlipableAttribute(mlir::Attribute attr) {
  if (mlir::isa<mlir::IntegerAttr, mlir::FloatAttr>(attr))
    return true;
  if (auto denseAttr = mlir::dyn_cast<mlir::DenseTypedElementsAttr>(attr)) {
    int64_t numElements = denseAttr.size();
    if (numElements == 0)
      return false;
    return denseAttr.isSplat() || numElements <= kMaxElementwiseDenseElements;
  }
  return false;
}

bool BitflipOp::matches(mlir::Operation *op) {
  mlir::Attribute value;
  if (!mlir::matchPattern(op, mlir::m_Constant(&value)))
    return false;
  if (!isFlipableAttribute(value))
    return false;
  // Constants may store their value under no attribute (e.g. in
  // properties); only ops with a same-valued attribute are drawable.
  return llvm::any_of(op->getAttrs(), [&](mlir::NamedAttribute attr) {
    return attr.getValue() == value;
  });
}

bool BitflipOp::applyFlip(mlir::Operation *op, mlir::StringAttr name,
                          mlir::Attribute original, mlir::Attribute flipped) {
  op->setAttr(name, flipped);
  if (mlir::succeeded(op->getName().verifyInvariants(op)))
    return true;
  op->setAttr(name, original);
  return false;
}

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

} // namespace mlir::mutator
