//===- ArithLawWalk.cpp - Arith law-walk mutation pass ----------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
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

struct SubSelfLaw final : OpRewritePattern<arith::SubIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::SubIOp op) {
    return inScope(op) && op.getLhs() == op.getRhs();
  }
  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.setInsertionPoint(op);
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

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

struct MulZeroLaw final : OpRewritePattern<arith::MulIOp> {
  using OpRewritePattern::OpRewritePattern;
  static bool matches(arith::MulIOp op) {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }
  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const final {
    if (!matches(op))
      return failure();
    rewriter.setInsertionPoint(op);
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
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
  addLaw(RewritePattern::create<SubSelfLaw>(ctx),
         lawMatches<SubSelfLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<SubZeroLaw>(ctx),
         lawMatches<SubZeroLaw, arith::SubIOp>);
  addLaw(RewritePattern::create<MulOneLaw>(ctx),
         lawMatches<MulOneLaw, arith::MulIOp>);
  addLaw(RewritePattern::create<MulZeroLaw>(ctx),
         lawMatches<MulZeroLaw, arith::MulIOp>);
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
    SmallVector<Operation *, 16> ops;
    root->walk([&](Operation *op) {
      if (registry.contains(op->getName()))
        ops.push_back(op);
      return WalkResult::advance();
    });
    if (ops.empty())
      return;

    std::uniform_int_distribution<unsigned> opDraw(0, ops.size() - 1);
    Operation *op = ops[opDraw(rng)];

    auto &kindLaws = registry.find(op->getName())->second;
    SmallVector<LawEntry *, 2> admitted;
    for (LawEntry &law : kindLaws)
      if (law.matches(op))
        admitted.push_back(&law);
    if (admitted.empty())
      return;
    std::uniform_int_distribution<unsigned> lawDraw(0, admitted.size() - 1);
    LawEntry *entry = admitted[lawDraw(rng)];

    PatternRewriter rewriter(op->getContext());
    ++numAttempts;
    if (succeeded(entry->pattern->matchAndRewrite(op, rewriter)))
      ++numHits;
    else
      ++numRestores;
  }
}

} // namespace mlir::mutator
