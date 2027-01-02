//===- ArithLawWalkConvert.cpp - Arith law-walk conversion ------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/Passes.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/Matchers.h"
#include "mlir/IR/PatternMatch.h"
#include "mlir/Rewrite/FrozenRewritePatternSet.h"
#include "mlir/Rewrite/PatternApplicator.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"

#include <random>

namespace mlir::mutator {

#define GEN_PASS_DEF_ARITHLAWWALKCONVERTPASS
#include "Passes/Passes.h.inc"

namespace {

// Laws are sound under wraparound only; flagged ops keep a different
// semantic.
template <typename Op> bool inScope(Op arithmeticOp) {
  return isa<IntegerType>(arithmeticOp.getType()) &&
         arithmeticOp.getOverflowFlags() == arith::IntegerOverflowFlags::none;
}

// A law's match predicate drives seeded pool admission; matchAndRewrite
// re-checks it before rewriteOp so IR changes only on success.
class LawPattern : public RewritePattern {
public:
  LawPattern(StringRef rootName, MLIRContext *context)
      : RewritePattern(rootName, /*benefit=*/1, context) {}

  LogicalResult matchAndRewrite(Operation *op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    return rewriteOp(op, rewriter);
  }

  virtual bool matches(Operation *op) const = 0;

protected:
  virtual LogicalResult rewriteOp(Operation *op,
                                  PatternRewriter &rewriter) const = 0;
};

template <typename OpTy, typename Derived>
class LawPatternFor : public LawPattern {
public:
  explicit LawPatternFor(MLIRContext *context)
      : LawPattern(OpTy::getOperationName(), context) {}

  bool matches(Operation *op) const final {
    auto typed = dyn_cast<OpTy>(op);
    return typed && static_cast<const Derived *>(this)->match(typed);
  }

protected:
  LogicalResult rewriteOp(Operation *op,
                          PatternRewriter &rewriter) const final {
    return static_cast<const Derived *>(this)->rewrite(cast<OpTy>(op),
                                                       rewriter);
  }
};

// addi(x, c=0) -> x
struct AddZeroLaw final : LawPatternFor<arith::AddIOp, AddZeroLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// subi(x, x) -> 0
struct SubSelfLaw final : LawPatternFor<arith::SubIOp, SubSelfLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::SubIOp op) const {
    return inScope(op) && op.getLhs() == op.getRhs();
  }
  LogicalResult rewrite(arith::SubIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// subi(x, c=0) -> x
struct SubZeroLaw final : LawPatternFor<arith::SubIOp, SubZeroLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::SubIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult rewrite(arith::SubIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=1) -> x
struct MulOneLaw final : LawPatternFor<arith::MulIOp, MulOneLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::MulIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_One());
  }
  LogicalResult rewrite(arith::MulIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=0) -> 0
struct MulZeroLaw final : LawPatternFor<arith::MulIOp, MulZeroLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::MulIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult rewrite(arith::MulIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// addi(subi(a, b), b) -> a
struct AddSubCancelLLaw final : LawPatternFor<arith::AddIOp, AddSubCancelLLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const {
    auto sub = op.getLhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getRhs();
  }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// addi(b, subi(a, b)) -> a
struct AddSubCancelRLaw final : LawPatternFor<arith::AddIOp, AddSubCancelRLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const {
    auto sub = op.getRhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getLhs();
  }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), b) -> a
struct SubAddCancelLLaw final : LawPatternFor<arith::SubIOp, SubAddCancelLLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::SubIOp op) const {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getRhs() == op.getRhs();
  }
  LogicalResult rewrite(arith::SubIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), a) -> b
struct SubAddCancelRLaw final : LawPatternFor<arith::SubIOp, SubAddCancelRLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::SubIOp op) const {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getLhs() == op.getRhs();
  }
  LogicalResult rewrite(arith::SubIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getRhs());
    return success();
  }
};

// subi(a, subi(a, b)) -> b
struct SubSubCancelLaw final : LawPatternFor<arith::SubIOp, SubSubCancelLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::SubIOp op) const {
    auto inner = op.getRhs().getDefiningOp<arith::SubIOp>();
    return inner && inScope(op) && op.getLhs() == inner.getLhs();
  }
  LogicalResult rewrite(arith::SubIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getRhs());
    return success();
  }
};

// addi(x, muli(-1, y)) -> subi(x, y)
struct AddMulNegRLaw final : LawPatternFor<arith::AddIOp, AddMulNegRLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const {
    auto mul = op.getRhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    auto mul = op.getRhs().getDefiningOp<arith::MulIOp>();
    rewriter.replaceOpWithNewOp<arith::SubIOp>(op, op.getType(), op.getLhs(),
                                               mul.getRhs());
    return success();
  }
};

// addi(muli(-1, y), x) -> subi(x, y)
struct AddMulNegLLaw final : LawPatternFor<arith::AddIOp, AddMulNegLLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const {
    auto mul = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    auto mul = op.getLhs().getDefiningOp<arith::MulIOp>();
    rewriter.replaceOpWithNewOp<arith::SubIOp>(op, op.getType(), op.getRhs(),
                                               mul.getRhs());
    return success();
  }
};

// muli(muli(x, c0), c1) -> muli(x, c0 * c1)
struct MulConstMergeLaw final : LawPatternFor<arith::MulIOp, MulConstMergeLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::MulIOp op) const {
    auto inner = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!inner || !inScope(op))
      return false;
    APInt c1, c2;
    return matchPattern(inner.getRhs(), m_ConstantInt(&c1)) &&
           matchPattern(op.getRhs(), m_ConstantInt(&c2));
  }
  LogicalResult rewrite(arith::MulIOp op, PatternRewriter &rewriter) const {
    auto inner = op.getLhs().getDefiningOp<arith::MulIOp>();
    APInt c1, c2;
    matchPattern(inner.getRhs(), m_ConstantInt(&c1));
    matchPattern(op.getRhs(), m_ConstantInt(&c2));
    auto merged = arith::ConstantOp::create(
        rewriter, op.getLoc(), op.getType(),
        rewriter.getIntegerAttr(op.getType(), c1 * c2));
    rewriter.replaceOpWithNewOp<arith::MulIOp>(op, op.getType(), inner.getLhs(),
                                               merged);
    return success();
  }
};

// addi(a, b) -> addi(b, a)
struct AddCommLaw final : LawPatternFor<arith::AddIOp, AddCommLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::AddIOp op) const { return inScope(op); }
  LogicalResult rewrite(arith::AddIOp op, PatternRewriter &rewriter) const {
    rewriter.replaceOpWithNewOp<arith::AddIOp>(op, op.getType(), op.getRhs(),
                                               op.getLhs());
    return success();
  }
};

// muli(a, b) -> muli(b, a)
struct MulCommLaw final : LawPatternFor<arith::MulIOp, MulCommLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::MulIOp op) const { return inScope(op); }
  LogicalResult rewrite(arith::MulIOp op, PatternRewriter &rewriter) const {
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
struct TruncTruncLaw final : LawPatternFor<arith::TruncIOp, TruncTruncLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::TruncIOp op) const {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::TruncIOp>() != nullptr;
  }
  LogicalResult rewrite(arith::TruncIOp op, PatternRewriter &rewriter) const {
    auto inner = op.getIn().getDefiningOp<arith::TruncIOp>();
    rewriter.replaceOpWithNewOp<arith::TruncIOp>(op, op.getType(),
                                                 inner.getIn());
    return success();
  }
};

// extsi(extsi(x)) -> extsi(x)
struct ExtExtLaw final : LawPatternFor<arith::ExtSIOp, ExtExtLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::ExtSIOp op) const {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::ExtSIOp>() != nullptr;
  }
  LogicalResult rewrite(arith::ExtSIOp op, PatternRewriter &rewriter) const {
    auto inner = op.getIn().getDefiningOp<arith::ExtSIOp>();
    rewriter.replaceOpWithNewOp<arith::ExtSIOp>(op, op.getType(),
                                                inner.getIn());
    return success();
  }
};

// trunci(extsi(x)) -> trunci(x) when bits(dst) <= bits(src); equal
// widths rewrite to x directly.
struct TruncOfExtLaw final : LawPatternFor<arith::TruncIOp, TruncOfExtLaw> {
  using LawPatternFor::LawPatternFor;
  bool match(arith::TruncIOp op) const {
    auto ext = op.getIn().getDefiningOp<arith::ExtSIOp>();
    if (!ext || !inScopeCast(op))
      return false;
    unsigned srcBits = cast<IntegerType>(ext.getIn().getType()).getWidth();
    unsigned dstBits = cast<IntegerType>(op.getType()).getWidth();
    return dstBits <= srcBits;
  }
  LogicalResult rewrite(arith::TruncIOp op, PatternRewriter &rewriter) const {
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

// One drawable candidate: an op plus the patterns that admit it.
struct Candidate {
  Operation *op;
  SmallVector<const Pattern *, 2> patterns;
};

RewritePatternSet buildLawPatternSet(MLIRContext *ctx) {
  RewritePatternSet patterns(ctx);
  patterns.add<AddZeroLaw, AddCommLaw, SubSelfLaw, SubZeroLaw, MulOneLaw,
               MulZeroLaw, MulCommLaw, AddSubCancelLLaw, AddSubCancelRLaw,
               SubAddCancelLLaw, SubAddCancelRLaw, SubSubCancelLaw,
               AddMulNegRLaw, AddMulNegLLaw, MulConstMergeLaw, TruncTruncLaw,
               ExtExtLaw, TruncOfExtLaw>(ctx);
  return patterns;
}

} // namespace

struct ArithLawWalkConvertPass
    : impl::ArithLawWalkConvertPassBase<ArithLawWalkConvertPass> {
  using impl::ArithLawWalkConvertPassBase<
      ArithLawWalkConvertPass>::ArithLawWalkConvertPassBase;

  void runOnOperation() override;
};

void ArithLawWalkConvertPass::runOnOperation() {
  std::mt19937 rng(rngSeed);
  ModuleOp root = getOperation();
  FrozenRewritePatternSet frozenPatterns(
      buildLawPatternSet(root->getContext()));
  PatternApplicator applicator(frozenPatterns);
  applicator.applyDefaultCostModel();
  const auto &patternsByRoot = frozenPatterns.getOpSpecificNativePatterns();

  for (unsigned step = 0; step < maxSteps; ++step) {
    // Only ops admitting at least one law are drawable candidates.
    SmallVector<Candidate, 8> pool;
    root->walk([&](Operation *op) {
      auto it = patternsByRoot.find(op->getName());
      if (it == patternsByRoot.end())
        return WalkResult::advance();
      Candidate candidate{op, {}};
      for (const RewritePattern *pattern : it->second) {
        auto *law = static_cast<const LawPattern *>(pattern);
        if (law->matches(op) && !llvm::is_contained(candidate.patterns, law))
          candidate.patterns.push_back(law);
      }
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
    const Pattern *chosen = candidate.patterns[lawDraw(rng)];

    // Run only the seed-chosen law through the pattern applicator.
    PatternRewriter rewriter(root->getContext());
    ++numAttempts;
    if (succeeded(applicator.matchAndRewrite(
            candidate.op, rewriter,
            [&](const Pattern &pattern) { return &pattern == chosen; })))
      ++numHits;
    else
      ++numRestores;
  }
}

} // namespace mlir::mutator
