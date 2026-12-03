//===- BitflipUtils.cpp - Bitflip strategy flip helpers -------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/BitflipUtils.h"

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/TypeSwitch.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"

#include <random>
#include <vector>

namespace mlir::mutator {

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
        int64_t numElements = denseAttr.size();
        if (numElements == 0)
          return Attribute();
        unsigned element = std::uniform_int_distribution<unsigned>(
            0, numElements - 1)(rng);
        SmallVector<Attribute> values =
            llvm::to_vector(denseAttr.getValues<Attribute>());
        Attribute flipped = flipAttribute(values[element], rng);
        if (!flipped)
          return Attribute();
        values[element] = flipped;
        return DenseElementsAttr::get(
            cast<ShapedType>(denseAttr.getType()), values);
      })
      .Default([](Attribute) { return Attribute(); });
}

} // namespace mlir::mutator
