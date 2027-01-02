//===- ArithLaws.cpp - Arith law-walk pattern set ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Passes/ArithLaws.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Matchers.h"
#include "mlir/IR/PatternMatch.h"

#include "llvm/ADT/APInt.h"

using namespace mlir;

namespace {

// Laws are sound only under wraparound; ops with overflow flags are skipped.
template <typename Op> bool inScope(Op arithmeticOp) {
  return isa<IntegerType>(arithmeticOp.getType()) &&
         arithmeticOp.getOverflowFlags() == arith::IntegerOverflowFlags::none;
}

// addi(x, c=0) -> x
struct AddZeroLaw final : OpRewritePattern<arith::AddIOp> {
  explicit AddZeroLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_zero");
  }

  bool matches(arith::AddIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// subi(x, x) -> 0
struct SubSelfLaw final : OpRewritePattern<arith::SubIOp> {
  explicit SubSelfLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("sub_self");
  }

  bool matches(arith::SubIOp op) const {
    return inScope(op) && op.getLhs() == op.getRhs();
  }

  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// subi(x, c=0) -> x
struct SubZeroLaw final : OpRewritePattern<arith::SubIOp> {
  explicit SubZeroLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("sub_zero");
  }

  bool matches(arith::SubIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }

  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=1) -> x
struct MulOneLaw final : OpRewritePattern<arith::MulIOp> {
  explicit MulOneLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("mul_one");
  }

  bool matches(arith::MulIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_One());
  }

  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs());
    return success();
  }
};

// muli(x, c=0) -> 0
struct MulZeroLaw final : OpRewritePattern<arith::MulIOp> {
  explicit MulZeroLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("mul_zero");
  }

  bool matches(arith::MulIOp op) const {
    return inScope(op) && matchPattern(op.getRhs(), m_Zero());
  }

  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::ConstantOp>(
        op, op.getType(), rewriter.getZeroAttr(op.getType()));
    return success();
  }
};

// addi(subi(a, b), b) -> a
struct AddSubCancelLLaw final : OpRewritePattern<arith::AddIOp> {
  explicit AddSubCancelLLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_sub_cancel_l");
  }

  bool matches(arith::AddIOp op) const {
    auto sub = op.getLhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getRhs();
  }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// addi(b, subi(a, b)) -> a
struct AddSubCancelRLaw final : OpRewritePattern<arith::AddIOp> {
  explicit AddSubCancelRLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_sub_cancel_r");
  }

  bool matches(arith::AddIOp op) const {
    auto sub = op.getRhs().getDefiningOp<arith::SubIOp>();
    return sub && inScope(op) && sub.getRhs() == op.getLhs();
  }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), b) -> a
struct SubAddCancelLLaw final : OpRewritePattern<arith::SubIOp> {
  explicit SubAddCancelLLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("sub_add_cancel_l");
  }

  bool matches(arith::SubIOp op) const {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getRhs() == op.getRhs();
  }

  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getLhs());
    return success();
  }
};

// subi(addi(a, b), a) -> b
struct SubAddCancelRLaw final : OpRewritePattern<arith::SubIOp> {
  explicit SubAddCancelRLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("sub_add_cancel_r");
  }

  bool matches(arith::SubIOp op) const {
    auto add = op.getLhs().getDefiningOp<arith::AddIOp>();
    return add && inScope(op) && add.getLhs() == op.getRhs();
  }

  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getLhs().getDefiningOp<arith::AddIOp>().getRhs());
    return success();
  }
};

// subi(a, subi(a, b)) -> b
struct SubSubCancelLaw final : OpRewritePattern<arith::SubIOp> {
  explicit SubSubCancelLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("sub_sub_cancel");
  }

  bool matches(arith::SubIOp op) const {
    auto inner = op.getRhs().getDefiningOp<arith::SubIOp>();
    return inner && inScope(op) && op.getLhs() == inner.getLhs();
  }

  LogicalResult matchAndRewrite(arith::SubIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOp(op, op.getRhs().getDefiningOp<arith::SubIOp>().getRhs());
    return success();
  }
};

// addi(x, muli(-1, y)) -> subi(x, y)
struct AddMulNegRLaw final : OpRewritePattern<arith::AddIOp> {
  explicit AddMulNegRLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_mul_neg_r");
  }

  bool matches(arith::AddIOp op) const {
    auto mul = op.getRhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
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
  explicit AddMulNegLLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_mul_neg_l");
  }

  bool matches(arith::AddIOp op) const {
    auto mul = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!mul || !inScope(op))
      return false;
    APInt c;
    return matchPattern(mul.getLhs(), m_ConstantInt(&c)) && c.isAllOnes();
  }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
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
  explicit MulConstMergeLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("mul_const_merge");
  }

  bool matches(arith::MulIOp op) const {
    auto inner = op.getLhs().getDefiningOp<arith::MulIOp>();
    if (!inner || !inScope(op))
      return false;
    APInt c1, c2;
    return matchPattern(inner.getRhs(), m_ConstantInt(&c1)) &&
           matchPattern(op.getRhs(), m_ConstantInt(&c2));
  }

  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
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
struct AddCommLaw final : OpRewritePattern<arith::AddIOp> {
  explicit AddCommLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("add_comm");
  }

  bool matches(arith::AddIOp op) const { return inScope(op); }

  LogicalResult matchAndRewrite(arith::AddIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    rewriter.replaceOpWithNewOp<arith::AddIOp>(op, op.getType(), op.getRhs(),
                                               op.getLhs());
    return success();
  }
};

// muli(a, b) -> muli(b, a)
struct MulCommLaw final : OpRewritePattern<arith::MulIOp> {
  explicit MulCommLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("mul_comm");
  }

  bool matches(arith::MulIOp op) const { return inScope(op); }

  LogicalResult matchAndRewrite(arith::MulIOp op,
                                PatternRewriter &rewriter) const override {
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
  explicit TruncTruncLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("trunc_trunc");
  }

  bool matches(arith::TruncIOp op) const {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::TruncIOp>() != nullptr;
  }

  LogicalResult matchAndRewrite(arith::TruncIOp op,
                                PatternRewriter &rewriter) const override {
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
  explicit ExtExtLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("ext_ext");
  }

  bool matches(arith::ExtSIOp op) const {
    return inScopeCast(op) &&
           op.getIn().getDefiningOp<arith::ExtSIOp>() != nullptr;
  }

  LogicalResult matchAndRewrite(arith::ExtSIOp op,
                                PatternRewriter &rewriter) const override {
    if (!matches(op))
      return failure();
    auto inner = op.getIn().getDefiningOp<arith::ExtSIOp>();
    rewriter.replaceOpWithNewOp<arith::ExtSIOp>(op, op.getType(),
                                                inner.getIn());
    return success();
  }
};

// trunci(extsi(x)) -> trunci(x) when bits(dst) <= bits(src)
struct TruncOfExtLaw final : OpRewritePattern<arith::TruncIOp> {
  explicit TruncOfExtLaw(MLIRContext *ctx) : OpRewritePattern(ctx) {
    setDebugName("trunc_of_ext");
  }

  bool matches(arith::TruncIOp op) const {
    auto ext = op.getIn().getDefiningOp<arith::ExtSIOp>();
    if (!ext || !inScopeCast(op))
      return false;
    unsigned srcBits = cast<IntegerType>(ext.getIn().getType()).getWidth();
    unsigned dstBits = cast<IntegerType>(op.getType()).getWidth();
    return dstBits <= srcBits;
  }

  LogicalResult matchAndRewrite(arith::TruncIOp op,
                                PatternRewriter &rewriter) const override {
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

} // namespace

namespace mlir::mutator {

struct ArithLawTable::Impl {
  struct LawEntry {
    const RewritePattern *pattern;
    bool (*matches)(const RewritePattern *self, Operation *op);
  };

  std::vector<std::unique_ptr<RewritePattern>> ownedLaws;
  DenseMap<OperationName, SmallVector<LawEntry, 4>> lawsByRoot;

  explicit Impl(MLIRContext *ctx) {
    add<arith::AddIOp, AddZeroLaw>(ctx);
    add<arith::AddIOp, AddCommLaw>(ctx);
    add<arith::SubIOp, SubSelfLaw>(ctx);
    add<arith::SubIOp, SubZeroLaw>(ctx);
    add<arith::MulIOp, MulOneLaw>(ctx);
    add<arith::MulIOp, MulZeroLaw>(ctx);
    add<arith::MulIOp, MulCommLaw>(ctx);
    add<arith::AddIOp, AddSubCancelLLaw>(ctx);
    add<arith::AddIOp, AddSubCancelRLaw>(ctx);
    add<arith::SubIOp, SubAddCancelLLaw>(ctx);
    add<arith::SubIOp, SubAddCancelRLaw>(ctx);
    add<arith::SubIOp, SubSubCancelLaw>(ctx);
    add<arith::AddIOp, AddMulNegRLaw>(ctx);
    add<arith::AddIOp, AddMulNegLLaw>(ctx);
    add<arith::MulIOp, MulConstMergeLaw>(ctx);
    add<arith::TruncIOp, TruncTruncLaw>(ctx);
    add<arith::ExtSIOp, ExtExtLaw>(ctx);
    add<arith::TruncIOp, TruncOfExtLaw>(ctx);
  }

private:
  template <typename OpTy, typename LawTy> void add(MLIRContext *ctx) {
    auto law = std::make_unique<LawTy>(ctx);
    const LawTy *typed = law.get();
    ownedLaws.push_back(std::move(law));
    lawsByRoot[OperationName(OpTy::getOperationName(), ctx)].push_back(LawEntry{
        typed, [](const RewritePattern *self, Operation *op) {
          return static_cast<const LawTy *>(self)->matches(cast<OpTy>(op));
        }});
  }
};

ArithLawTable::ArithLawTable(MLIRContext *ctx)
    : impl(std::make_unique<Impl>(ctx)) {}

ArithLawTable::~ArithLawTable() = default;

const RewritePattern *ArithLawTable::draw(Operation *root, std::mt19937 &rng,
                                          Operation *&target) const {
  // Only ops admitting at least one law are drawable candidates; pre-order
  // walk fixes candidate order for seed determinism.
  struct Candidate {
    Operation *op;
    SmallVector<Impl::LawEntry, 2> entries;
  };
  SmallVector<Candidate, 8> pool;
  root->walk([&](Operation *op) {
    auto it = impl->lawsByRoot.find(op->getName());
    if (it == impl->lawsByRoot.end())
      return WalkResult::advance();
    Candidate candidate{op, {}};
    for (Impl::LawEntry entry : it->second)
      if (entry.matches(entry.pattern, op))
        candidate.entries.push_back(entry);
    if (!candidate.entries.empty())
      pool.push_back(std::move(candidate));
    return WalkResult::advance();
  });

  if (pool.empty()) {
    target = nullptr;
    return nullptr;
  }
  std::uniform_int_distribution<unsigned> opDraw(0, pool.size() - 1);
  Candidate &candidate = pool[opDraw(rng)];
  std::uniform_int_distribution<unsigned> lawDraw(0,
                                                  candidate.entries.size() - 1);
  target = candidate.op;
  return candidate.entries[lawDraw(rng)].pattern;
}

bool ArithLawTable::apply(Operation *target, const RewritePattern *law) {
  // PatternApplicator normally sets the insertion point before matching.
  PatternRewriter rewriter(target->getContext());
  rewriter.setInsertionPoint(target);
  return succeeded(law->matchAndRewrite(target, rewriter));
}

} // namespace mlir::mutator
