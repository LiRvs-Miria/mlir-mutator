//===- Bitflip.cpp - Bitflip-attr mutation pass ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Strategies/Bitflip/BitflipUtils.h"
#include "Strategies/Passes.h"

#include "mlir/IR/Matchers.h"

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
struct MutatorBitflipPass : impl::MutatorBitflipPassBase<MutatorBitflipPass> {
  using impl::MutatorBitflipPassBase<
      MutatorBitflipPass>::MutatorBitflipPassBase;

  void runOnOperation() override;
};

void MutatorBitflipPass::runOnOperation() {
  std::mt19937 rng(rngSeed);

  ModuleOp root = getOperation();

  llvm::SmallVector<std::pair<Operation *, NamedAttribute>> pool;
  root->walk([&](Operation *op) {
    // Flip constants only. Constant values are plain attributes; other
    // attributes (e.g. enums) are special subclasses and flipping them
    // crashes the op verifier (UB).
    if (!op->hasTrait<OpTrait::ConstantLike>())
      return WalkResult::advance();
    Attribute value;
    if (!matchPattern(op, m_Constant(&value)))
      return WalkResult::advance();
    if (!isa<IntegerAttr, FloatAttr, DenseTypedElementsAttr>(value))
      return WalkResult::advance();
    llvm::SmallVector<NamedAttribute> matches = llvm::to_vector(
        llvm::make_filter_range(op->getAttrs(), [&](NamedAttribute attr) {
          return attr.getValue() == value;
        }));
    // Some constants store no value attribute (e.g. their value lives in
    // properties); skip them.
    if (matches.empty())
      return WalkResult::advance();
    // Common case: the constant's value attribute. No draw keeps the RNG
    // consumption order stable for single-attribute constants.
    if (matches.size() == 1) {
      pool.push_back({op, matches.front()});
      return WalkResult::advance();
    }
    // Multiple same-valued attributes: sample uniformly.
    unsigned idx =
        std::uniform_int_distribution<unsigned>(0, matches.size() - 1)(rng);
    pool.push_back({op, matches[idx]});
    return WalkResult::advance();
  });

  // Shuffle once to draw candidates in uniform random order.
  std::shuffle(pool.begin(), pool.end(), rng);
  while (!pool.empty()) {
    auto [op, namedAttr] = pool.pop_back_val();
    ++numAttempts;
    Attribute flipped = flipAttribute(namedAttr.getValue(), rng);
    if (!flipped)
      continue;
    op->setAttr(namedAttr.getName(), flipped);
    if (succeeded(op->getName().verifyInvariants(op))) {
      ++numHits;
      return;
    }
    // Illegal mutation, restore the original attribute.
    ++numRestores;
    op->setAttr(namedAttr.getName(), namedAttr.getValue());
  }
}

} // namespace mlir::mutator
