//===- Bitflip.cpp - Bitflip-attr mutation pass ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/Passes.h"

#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/APInt.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/TypeSwitch.h"

#include <algorithm>
#include <random>
#include <utility>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORBITFLIPPASS
#include "Strategies/Passes.h.inc"

// Legal per-attribute-type fuzzing.
static Attribute flipAttribute(Attribute attr, std::mt19937 &rng) {
  return TypeSwitch<Attribute, Attribute>(attr)
      .Case<IntegerAttr>([&](IntegerAttr intAttr) {
        APInt value = intAttr.getValue();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, value.getBitWidth() - 1)(rng);
        return IntegerAttr::get(
            intAttr.getType(),
            value ^ APInt::getOneBitSet(value.getBitWidth(), bit));
      })
      .Case<FloatAttr>([&](FloatAttr floatAttr) {
        APInt bits = floatAttr.getValue().bitcastToAPInt();
        unsigned bit = std::uniform_int_distribution<unsigned>(
            0, bits.getBitWidth() - 1)(rng);
        APInt flipped = bits ^ APInt::getOneBitSet(bits.getBitWidth(), bit);
        return FloatAttr::get(
            floatAttr.getType(),
            APFloat(floatAttr.getValue().getSemantics(), flipped));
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
            return DenseElementsAttr::get(cast<ShapedType>(denseAttr.getType()),
                                          values);
          })
      .Default([](Attribute) { return Attribute(); });
}

struct MutatorBitflipPass : impl::MutatorBitflipPassBase<MutatorBitflipPass> {
  std::mt19937 rng;
  MutatorBitflipPass() = default;
  MutatorBitflipPass(MutatorBitflipPassOptions options);
  void runOnOperation() override;
};

MutatorBitflipPass::MutatorBitflipPass(MutatorBitflipPassOptions options) {
  rngSeed = options.rngSeed;
  rng.seed(rngSeed);
}

void MutatorBitflipPass::runOnOperation() {
  rng.seed(rngSeed);

  ModuleOp root = getOperation();
  Operation *rootOp = root.getOperation();

  llvm::SmallVector<std::pair<Operation *, NamedAttribute>> pool;
  root->walk([&](Operation *op) {
    if (op == rootOp)
      return WalkResult::advance();
    if (op->getNumRegions() != 0)
      return WalkResult::advance();
    for (NamedAttribute attr : op->getAttrs())
      if (isa<IntegerAttr, FloatAttr, DenseTypedElementsAttr>(attr.getValue()))
        pool.push_back({op, attr});
    return WalkResult::advance();
  });

  // Shuffle once to draw candidates in uniform random order.
  std::shuffle(pool.begin(), pool.end(), rng);
  while (!pool.empty()) {
    auto [op, namedAttr] = pool.pop_back_val();
    Attribute flipped = flipAttribute(namedAttr.getValue(), rng);
    if (!flipped)
      continue;
    op->setAttr(namedAttr.getName(), flipped);
    if (succeeded(op->getName().verifyInvariants(op)))
      return;
    // Illegal mutation, restore the original attribute.
    op->setAttr(namedAttr.getName(), namedAttr.getValue());
  }
}

} // namespace mlir::mutator
