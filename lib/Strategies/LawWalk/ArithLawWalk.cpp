//===- ArithLawWalk.cpp - Arith law-walk mutation pass ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Strategies/Passes.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/Matchers.h"
#include "mlir/IR/PatternMatch.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATORARITHLAWWALKPASS
#include "Strategies/Passes.h.inc"

namespace {

// Laws are sound under wraparound only; flagged ops keep a different
// semantic.
template <typename Op> bool inScope(Op arithmeticOp) {
  return isa<IntegerType>(arithmeticOp.getType()) &&
         arithmeticOp.getOverflowFlags() == arith::IntegerOverflowFlags::none;
}

// The static predicate drives seeded sampling; matchAndRewrite
// re-checks it so IR is modified only on success.

// addi(x, c=0) -> x
struct AddZeroLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// subi(x, x) -> 0
struct SubSelfLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    return inScope(op) && op.getLhs() == op.getRhs();
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// subi(x, c=0) -> x
struct SubZeroLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=1) -> x
struct MulOneLaw final : OpRewritePattern<arith::MulIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::MulIOp op) {
    return inScope(op) && matchPattern(op.getRhs(), m_One());
  }
  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=0) -> 0
struct MulZeroLaw final : OpRewritePattern<arith::MulIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::MulIOp op) {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// addi(subi(a, b), b) -> a
struct AddSubCancelLLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) {
    auto sub = op.getLhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getRhs();
  }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// addi(b, subi(a, b)) -> a
struct AddSubCancelRLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) {
    auto sub = op.getRhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getLhs();
  }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), b) -> a
struct SubAddCancelLLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getRhs() == op.getRhs();
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), a) -> b
struct SubAddCancelRLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getLhs() == op.getRhs();
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getRhs());
    return success();
  }
};

// subi(a, subi(a, b)) -> b
struct SubSubCancelLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    auto inner = op.getRhs().getDefiningOp<arith::SubIOp>();
    return inner && inScope(op) && op.getLhs() == inner.getLhs();
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getRhs());
    return success();
  }
};

// addi(x, muli(-1, y)) -> subi(x, y)
struct AddMulNegRLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) {
    auto mul = op.getRhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    auto mul = op.getRhs().getDefiningOp<arith::MulIOp>();
    rewriter.replaceOpWithNewOp<arith::SubIOp>(op, op.getType(), op.getLhs(),
                                               mul.getRhs());
    return success();
  }
};

// addi(muli(-1, y), x) -> subi(x, y)
struct AddMulNegLLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) {
    auto mul = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    auto mul = op.getLhs().getDefiningOp<arith::MulIOp>();
    rewriter.replaceOpWithNewOp<arith::SubIOp>(op, op.getType(), op.getRhs(),
                                               mul.getRhs());
    return success();
  }
};

// muli(muli(x, c0), c1) -> muli(x, c0 * c1)
struct MulConstMergeLaw final : OpRewritePattern<arith::MulIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::MulIOp op) {
    auto inner = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!inner || !inScope(op))
      return false;
    APInt c1, c2;
    return matchPattern(inner.getRhs(), m_ConstantInt(&c1)) &&
           matchPattern(op.getRhs(), m_ConstantInt(&c2));
  }
  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const final {
    auto inner = op.getLhs().getDefiningOp<arith::MulIOp>();
    APInt c1, c2;
    if (!inner || !inScope(op) ||
        !matchPattern(inner.getRhs(), m_ConstantInt(&c1)) ||
        !matchPattern(op.getRhs(), m_ConstantInt(&c2)))
      return failure();
    auto merged = rewriter.create<arith::ConstantOp>(
        op.getLoc(), op.getType(),
        rewriter.getIntegerAttr(op.getType(), c1 * c2));
    rewriter.replaceOpWithNewOp<arith::MulIOp>(op, op.getType(), inner.getLhs(),
                                               merged);
    return success();
  }
};

// addi(a, b) -> addi(b, a)
struct AddCommLaw final : OpRewritePattern<arith::AddIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::AddIOp op) { return inScope(op); }
  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::AddIOp>(op, op.getType(), op.getRhs(),
                                               op.getLhs());
    return success();
  }
};

// muli(a, b) -> muli(b, a)
struct MulCommLaw final : OpRewritePattern<arith::MulIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::MulIOp op) { return inScope(op); }
  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::MulIOp>(op, op.getType(), op.getRhs(),
                                               op.getLhs());
    return success();
  }
};

// Casts carry no overflow flags; gate on scalar integer results.
template <typename Op> bool inScopeCast(Op castOp) {
  return isa<IntegerType>(castOp.getType());
}

// trunci(trunci(x)) -> trunci(x)
struct TruncTruncLaw final : OpRewritePattern<arith::TruncIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::TruncIOp op) {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::TruncIOp>() != nullptr;
  }
  LogicalResult matchAndRewrite(arith::TruncIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    auto inner = op.getIn().getDefiningOp<arith::TruncIOp>();
    rewriter.replaceOpWithNewOp<arith::TruncIOp>(op, op.getType(),
                                                 inner.getIn());
    return success();
  }
};

// extsi(extsi(x)) -> extsi(x)
struct ExtExtLaw final : OpRewritePattern<arith::ExtSIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::ExtSIOp op) {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::ExtSIOp>() != nullptr;
  }
  LogicalResult matchAndRewrite(arith::ExtSIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    auto inner = op.getIn().getDefiningOp<arith::ExtSIOp>();
    rewriter.replaceOpWithNewOp<arith::ExtSIOp>(op, op.getType(),
                                                inner.getIn());
    return success();
  }
};

// trunci(extsi(x)) -> trunci(x) when bits(dst) <= bits(src); equal
// widths rewrite to x directly.
struct TruncOfExtLaw final : OpRewritePattern<arith::TruncIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::TruncIOp op) {
    auto ext = op.getIn().getDefiningOp<arith::ExtSIOp>();
    if (!ext || !inScopeCast(op))
      return false;
    unsigned srcBits = cast<IntegerType>(ext.getIn().getType()).getWidth();
    unsigned dstBits = cast<IntegerType>(op.getType()).getWidth();
    return dstBits <= srcBits;
  }
  LogicalResult matchAndRewrite(arith::TruncIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    auto ext = op.getIn().getDefiningOp<arith::ExtSIOp>();
    Value from = ext.getIn();
    if (op.getType() == from.getType()) {
      rewriter.replaceOp(op, from);
      return success();
    }
    rewriter.replaceOpWithNewOp<arith::TruncIOp>(op, op.getType(), from);
    return success();
  }
};

template <typename Law, typename SourceOp> bool lawMatches(Operation *op) {
  auto typed = dyn_cast<SourceOp>(op);
  return typed && Law::matches(typed);
}

struct LawEntry {
  std::unique_ptr<RewritePattern> pattern;
  bool (*matches)(Operation *);
};

// One drawable candidate: an op plus the patterns that admit it.
struct Candidate {
  Operation *op;
  SmallVector<RewritePattern *, 2> patterns;
};

// Laws(op) per root kind; the predicate filters instances within.
DenseMap<OperationName, SmallVector<LawEntry, 2>>
buildLawRegistry(MLIRContext *ctx) {
  DenseMap<OperationName, SmallVector<LawEntry, 2>> registry;
  auto addLaw = [&](std::unique_ptr<RewritePattern> pattern,
                    bool (*matches)(Operation *)) {
    registry[*pattern->getRootKind()].push_back({std::move(pattern), matches});
  };
  addLaw(RewritePattern::create<AddZeroLaw>(ctx),
         lawMatches<AddZeroLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<AddCommLaw>(ctx),
         lawMatches<AddCommLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<SubSelfLaw>(ctx),
         lawMatches<SubSelfLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<SubZeroLaw>(ctx),
         lawMatches<SubZeroLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<MulOneLaw>(ctx),
         lawMatches<MulOneLaw, arith::MulIOp>);
  addLaw(RewritePattern::create<MulZeroLaw>(ctx),
         lawMatches<MulZeroLaw, arith::MulIOp>);
  addLaw(RewritePattern::create<MulCommLaw>(ctx),
         lawMatches<MulCommLaw, arith::MulIOp>);
  addLaw(RewritePattern::create<AddSubCancelLLaw>(ctx),
         lawMatches<AddSubCancelLLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<AddSubCancelRLaw>(ctx),
         lawMatches<AddSubCancelRLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<SubAddCancelLLaw>(ctx),
         lawMatches<SubAddCancelLLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<SubAddCancelRLaw>(ctx),
         lawMatches<SubAddCancelRLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<SubSubCancelLaw>(ctx),
         lawMatches<SubSubCancelLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<AddMulNegRLaw>(ctx),
         lawMatches<AddMulNegRLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<AddMulNegLLaw>(ctx),
         lawMatches<AddMulNegLLaw, arith::AddIOp>);
  addLaw(RewritePattern::create<MulConstMergeLaw>(ctx),
         lawMatches<MulConstMergeLaw, arith::MulIOp>);
  addLaw(RewritePattern::create<TruncTruncLaw>(ctx),
         lawMatches<TruncTruncLaw, arith::TruncIOp>);
  addLaw(RewritePattern::create<ExtExtLaw>(ctx),
         lawMatches<ExtExtLaw, arith::ExtSIOp>);
  addLaw(RewritePattern::create<TruncOfExtLaw>(ctx),
         lawMatches<TruncOfExtLaw, arith::TruncIOp>);
  return registry;
}

} // namespace

struct MutatorArithLawWalkPass
    : impl::MutatorArithLawWalkPassBase<MutatorArithLawWalkPass> {
  using impl::MutatorArithLawWalkPassBase<
      MutatorArithLawWalkPass>::MutatorArithLawWalkPassBase;

  void runOnOperation() override;
};

void MutatorArithLawWalkPass::runOnOperation() {
  std::mt19937 rng(rngSeed);
  ModuleOp root = getOperation();
  auto registry = buildLawRegistry(root->getContext());

  for (unsigned step = 0; step < maxSteps; ++step) {
    // Only ops admitting at least one law are drawable candidates.
    SmallVector<Candidate, 8> pool;
    root->walk([&](Operation *op) {
      auto it = registry.find(op->getName());
      if (it == registry.end())
        return WalkResult::advance();
      Candidate candidate;
      candidate.op = op;
      for (LawEntry &law : it->second)
        if (law.matches(op))
          candidate.patterns.push_back(law.pattern.get());
      if (!candidate.patterns.empty())
        pool.push_back(std::move(candidate));
      return WalkResult::advance();
    });
    if (pool.empty())
      return;

    std::uniform_int_distribution<unsigned> opDraw(0, pool.size() - 1);
    Candidate candidate = std::move(pool[opDraw(rng)]);
    std::uniform_int_distribution<unsigned> lawDraw(
        0, candidate.patterns.size() - 1);
    RewritePattern *pattern = candidate.patterns[lawDraw(rng)];

    PatternRewriter rewriter(candidate.op->getContext());
    rewriter.setInsertionPoint(candidate.op);
    ++numAttempts;
    if (succeeded(pattern->matchAndRewrite(candidate.op, rewriter)))
      ++numHits;
    else
      ++numRestores;
  }
}

} // namespace mlir::mutator
