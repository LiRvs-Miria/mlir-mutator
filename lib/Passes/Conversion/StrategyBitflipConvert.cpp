//===- StrategyBitflipConvert.cpp - Strategy bitflip conversion -*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/Passes.h"

#include "mlir/IR/PatternMatch.h"
#include "mlir/Rewrite/FrozenRewritePatternSet.h"
#include "mlir/Transforms/GreedyPatternRewriteDriver.h"

using namespace mlir;
using namespace mlir::mutator;

namespace {

struct BitflipConvertPattern : public OpRewritePattern<BitflipOp> {
  using OpRewritePattern<BitflipOp>::OpRewritePattern;

  LogicalResult matchAndRewrite(BitflipOp action,
                                PatternRewriter &rewriter) const override {
    Location loc = action.getLoc();
    Value target = action.getOp();
    auto get = GetAttributeOp::create(
        rewriter, loc, AttrType::get(rewriter.getContext()), target);
    ChangeAttributeOp::create(rewriter, loc, target, get.getAttr());
    rewriter.replaceOp(action, target);
    return success();
  }
};

} // namespace

namespace mlir::mutator {

#define GEN_PASS_DEF_STRATEGYBITFLIPCONVERTPASS
#include "Passes/Passes.h.inc"

struct StrategyBitflipConvertPass
    : impl::StrategyBitflipConvertPassBase<StrategyBitflipConvertPass> {
  using impl::StrategyBitflipConvertPassBase<
      StrategyBitflipConvertPass>::StrategyBitflipConvertPassBase;

  void runOnOperation() override {
    MLIRContext &ctx = getContext();

    RewritePatternSet patterns(&ctx);
    patterns.add<BitflipConvertPattern>(&ctx);
    FrozenRewritePatternSet frozenPatterns(std::move(patterns));

    // Restrict greedy rewriting to actions: running on the whole plan would
    // DCE/CSE unused pure ops inside mutate.entry payload modules.
    SmallVector<Operation *, 8> bitflips;
    getOperation().walk(
        [&](BitflipOp bitflip) { bitflips.push_back(bitflip.getOperation()); });

    GreedyRewriteConfig config;
    config.setRegionSimplificationLevel(GreedySimplifyRegionLevel::Disabled);
    if (failed(applyOpPatternsGreedily(bitflips, frozenPatterns, config)))
      signalPassFailure();
  }
};

} // namespace mlir::mutator
