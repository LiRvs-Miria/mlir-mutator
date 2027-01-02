//===- ChangeAttribute.cpp - Change-attribute primitive lowering -*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Lowering.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/Operation.h"

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/TypeSwitch.h"

#include <random>

using namespace mlir;
using namespace mlir::mutator;

namespace {

/// Draw one seeded flip of `attr`; null when the kind admits no flip.
/// The drawn attribute is admitted, so the dense bounds hold.
Attribute flipAttribute(Attribute attr, std::mt19937 &rng) {
  return TypeSwitch<Attribute, Attribute>(attr)
      // Keep BoolAttr first: i1 integer attributes satisfy both isa<BoolAttr>
      // (value-based classof) and isa<IntegerAttr>, so the order decides; the
      // IntegerAttr branch would rebuild them as plain IntegerAttr.
      .Case<BoolAttr>([](BoolAttr boolAttr) {
        return BoolAttr::get(boolAttr.getContext(), !boolAttr.getValue());
      })
      .Case<IntegerAttr>([&](IntegerAttr intAttr) {
        APInt value = intAttr.getValue();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, value.getBitWidth() - 1)(rng);
        return IntegerAttr::get(
            intAttr.getType(),
            value ^ APInt::getOneBitSet(value.getBitWidth(), bit));
      })
      .Case<FloatAttr>([&](FloatAttr floatAttr) {
        APFloat value = floatAttr.getValue();
        APInt bits = value.bitcastToAPInt();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, bits.getBitWidth() - 1)(rng);
        return FloatAttr::get(
            floatAttr.getType(),
            APFloat(value.getSemantics(),
                    bits ^ APInt::getOneBitSet(bits.getBitWidth(), bit)));
      })
      .Case<DenseTypedElementsAttr>(
          [&](DenseTypedElementsAttr denseAttr) -> Attribute {
            if (denseAttr.isSplat()) {
              Attribute flipped =
                  flipAttribute(denseAttr.getSplatValue<Attribute>(), rng);
              if (!flipped)
                return Attribute();
              return DenseElementsAttr::get(
                  cast<ShapedType>(denseAttr.getType()), flipped);
            }
            unsigned element = std::uniform_int_distribution<unsigned>(
                0, denseAttr.size() - 1)(rng);
            SmallVector<Attribute> values =
                llvm::to_vector(denseAttr.getValues<Attribute>());
            Attribute flipped = flipAttribute(values[element], rng);
            if (!flipped)
              return Attribute();
            values[element] = flipped;
            return DenseElementsAttr::get(cast<ShapedType>(denseAttr.getType()),
                                          values);
          })
      .Default([](Attribute) { return Attribute(); });
}

/// Set `name` to `flipped`, restoring `original` if the op invariants
/// then fail.
bool applyFlip(Operation *op, StringAttr name, Attribute original,
               Attribute flipped) {
  op->setAttr(name, flipped);
  bool valid;
  {
    // Expected guard rejection: silence only this check's diagnostics.
    ScopedDiagnosticHandler silence(op->getContext(),
                                    [](Diagnostic &) { return success(); });
    valid = succeeded(op->getName().verifyInvariants(op));
  }
  if (valid)
    return true;
  op->setAttr(name, original);
  return false;
}

} // namespace

namespace mlir::mutator {

bool executeChangeAttribute(Operation *target, NamedAttribute drawn,
                            std::mt19937 &rng) {
  Attribute flipped = flipAttribute(drawn.getValue(), rng);
  if (!flipped)
    return false;
  return applyFlip(target, drawn.getName(), drawn.getValue(), flipped);
}

} // namespace mlir::mutator
