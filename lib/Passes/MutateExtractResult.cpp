//===- MutateExtractResult.cpp - Result extraction pass ---------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Passes/Passes.h"

#include "mlir/IR/Block.h"
#include "mlir/IR/BuiltinOps.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEEXTRACTRESULTPASS
#include "Passes/Passes.h.inc"

namespace {

EntryOp resolveEntryHandle(Value value) {
  SmallPtrSet<Value, 8> seen;
  while (value && seen.insert(value).second) {
    Operation *def = value.getDefiningOp();
    if (auto entry = dyn_cast_or_null<EntryOp>(def))
      return entry;
    if (auto rewrite = dyn_cast_or_null<RewriteOp>(def)) {
      value = rewrite.getEntry();
      continue;
    }
    return EntryOp();
  }
  return EntryOp();
}

} // namespace

struct MutateExtractResultPass
    : impl::MutateExtractResultPassBase<MutateExtractResultPass> {
  using impl::MutateExtractResultPassBase<
      MutateExtractResultPass>::MutateExtractResultPassBase;

  void runOnOperation() override {
    ModuleOp outer = getOperation();
    Block *outerBlock = outer.getBody();

    SmallVector<PlanModuleOp> plans;
    for (Operation &op : *outerBlock)
      if (auto plan = dyn_cast<PlanModuleOp>(op))
        plans.push_back(plan);
    if (plans.size() != 1) {
      outer.emitError("expected exactly one mutate.module in the module body");
      return signalPassFailure();
    }
    PlanModuleOp plan = plans.front();

    CheckMutatedOp check;
    EntryOp fallbackEntry;
    for (Operation &op : plan.getBody().front()) {
      if (!check)
        check = dyn_cast<CheckMutatedOp>(op);
      if (!fallbackEntry)
        fallbackEntry = dyn_cast<EntryOp>(op);
    }

    EntryOp entry;
    if (check) {
      Value sourceEntry =
          check.getCommitted() ? check.getMutated() : check.getOriginal();
      entry = resolveEntryHandle(sourceEntry);
      if (!entry) {
        outer.emitError(
            "mutate.check_mutated entry operand does not resolve to a "
            "mutate.entry");
        return signalPassFailure();
      }
    } else {
      entry = fallbackEntry;
    }
    if (!entry || entry.getBody().empty() ||
        !llvm::hasSingleElement(entry.getBody().front()) ||
        !isa<ModuleOp>(entry.getBody().front().front())) {
      outer.emitError("expected the plan entry to hold one builtin.module");
      return signalPassFailure();
    }
    ModuleOp inner = cast<ModuleOp>(entry.getBody().front().front());

    Block *innerBlock = inner.getBody();
    // Splice into the outer module to keep the pass manager root alive.
    outerBlock->getOperations().splice(outerBlock->end(),
                                       innerBlock->getOperations());
    plan->erase();
  }
};

} // namespace mlir::mutator
