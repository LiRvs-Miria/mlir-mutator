//===- Bitflip.cpp - Bitflip-attr mutation pass ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Strategies/Bitflip/BitflipUtils.h"
#include "Strategies/Passes.h"

#include "Dialect/Mutate/MutateOps.h"

#include "mlir/IR/Matchers.h"
#include "mlir/IR/PatternMatch.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"

#include <random>
#include <utility>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORBITFLIPPASS
#include "Strategies/Passes.h.inc"

namespace {

// The flip edit is seeded, so the pattern carries the RNG; draws happen at
// rewrite time, never during collection.
class FlipConstantValuePattern
    : public OpTraitRewritePattern<OpTrait::ConstantLike> {
public:
  FlipConstantValuePattern(MLIRContext *context, std::mt19937 &rng)
      : OpTraitRewritePattern(context), rng(rng) {}

  LogicalResult matchAndRewrite(Operation *op,
                                PatternRewriter &rewriter) const override {
    Attribute value;
    matchPattern(op, m_Constant(&value));
    SmallVector<NamedAttribute> matches = llvm::to_vector(
        llvm::make_filter_range(op->getAttrs(), [&](NamedAttribute attr) {
          return attr.getValue() == value;
        }));
    unsigned idx =
        std::uniform_int_distribution<unsigned>(0, matches.size() - 1)(rng);
    NamedAttribute namedAttr = matches[idx];
    Attribute flipped = flipAttribute(namedAttr.getValue(), rng);
    if (!flipped)
      return failure();
    // The post-predicate re-verifies the op and restores on failure;
    // PatternRewriter does not verify rewrites itself.
    bool legal = false;
    rewriter.modifyOpInPlace(op, [&] {
      legal = BitflipOp::applyFlip(op, namedAttr.getName(),
                                   namedAttr.getValue(), flipped);
    });
    return success(legal);
  }

private:
  std::mt19937 &rng;
};

} // namespace

struct MutatorBitflipPass : impl::MutatorBitflipPassBase<MutatorBitflipPass> {
  using impl::MutatorBitflipPassBase<
      MutatorBitflipPass>::MutatorBitflipPassBase;

  void runOnOperation() override;
};

void MutatorBitflipPass::runOnOperation() {
  std::mt19937 rng(rngSeed);
  ModuleOp root = getOperation();
  FlipConstantValuePattern pattern(root->getContext(), rng);
  PatternRewriter rewriter(root->getContext());

  // Deterministic pool collection.
  SmallVector<Operation *, 8> pool;
  root->walk([&](Operation *op) {
    if (BitflipOp::matches(op))
      pool.push_back(op);
    return WalkResult::advance();
  });

  // Restored attempts do not consume budget.
  while (numHits < maxSteps && !pool.empty()) {
    unsigned idx =
        std::uniform_int_distribution<unsigned>(0, pool.size() - 1)(rng);
    Operation *op = pool[idx];
    pool[idx] = pool.back();
    pool.pop_back();
    ++numAttempts;
    if (succeeded(pattern.matchAndRewrite(op, rewriter)))
      ++numHits;
    else
      ++numRestores;
  }
}

} // namespace mlir::mutator
