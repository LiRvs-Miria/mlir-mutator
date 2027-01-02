//===- MutateExecutePlan.cpp - Plan execution pass --------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/Lowering.h"
#include "Passes/Passes.h"

#include "mlir/IR/BuiltinOps.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"

#include <algorithm>
#include <random>

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEEXECUTEPLANPASS
#include "Passes/Passes.h.inc"

namespace {

/// Runtime bindings of the plan's SSA values while the interpreter walks
/// the plan block.
struct Interpreter {
  explicit Interpreter(std::mt19937 &rng) : rng(rng) {}

  std::mt19937 &getRng() { return rng; }

  DenseMap<Value, ModuleOp> entries;
  DenseMap<Value, SmallVector<Operation *>> lists;
  DenseMap<Value, uint64_t> steps;
  DenseMap<Value, Operation *> opHandles;
  DenseMap<Value, NamedAttribute> attrHandles;

private:
  std::mt19937 &rng;
};

} // namespace

struct MutateExecutePlanPass
    : impl::MutateExecutePlanPassBase<MutateExecutePlanPass> {
  using impl::MutateExecutePlanPassBase<
      MutateExecutePlanPass>::MutateExecutePlanPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    std::mt19937 rng(static_cast<unsigned>(plan.getRngSeed()));
    Interpreter interp(rng);

    for (Operation &op : plan.getBody().front().getOperations()) {
      if (auto entry = dyn_cast<EntryOp>(op)) {
        interp.entries[entry.getResult()] =
            cast<ModuleOp>(entry.getBody().front().front());
        continue;
      }

      if (auto randomize = dyn_cast<RandomizeOp>(op)) {
        auto entryIt = interp.entries.find(randomize.getEntry());
        if (entryIt == interp.entries.end()) {
          randomize->emitOpError("entry is not bound");
          return signalPassFailure();
        }
        ModuleOp module = entryIt->getSecond();
        SmallVector<Operation *> candidates;
        module->walk([&](Operation *candidate) {
          if (candidate == module.getOperation())
            return WalkResult::advance();
          if (admitsGetAttribute(candidate))
            candidates.push_back(candidate);
          return WalkResult::advance();
        });
        std::shuffle(candidates.begin(), candidates.end(), interp.getRng());
        interp.lists[randomize.getOpList()] = std::move(candidates);
        continue;
      }

      if (auto maxSteps = dyn_cast<MaxStepsOp>(op)) {
        interp.steps[maxSteps.getResult()] = plan.getMaxSteps();
        continue;
      }

      if (auto forEach = dyn_cast<ForEachOp>(op)) {
        auto listIt = interp.lists.find(forEach.getList());
        if (listIt == interp.lists.end()) {
          forEach->emitOpError("candidates are not bound");
          return signalPassFailure();
        }
        auto stepsIt = interp.steps.find(forEach.getBound());
        if (stepsIt == interp.steps.end()) {
          forEach->emitOpError("bound is not materialized from the plan");
          return signalPassFailure();
        }
        SmallVector<Operation *> &list = listIt->getSecond();
        unsigned bound = std::min<uint64_t>(stepsIt->getSecond(), list.size());
        Block &body = forEach.getBody().front();
        for (unsigned i = 0; i < bound; ++i) {
          interp.opHandles[body.getArgument(0)] = list[i];
          for (Operation &bodyOp : body.getOperations()) {
            if (auto get = dyn_cast<GetAttributeOp>(bodyOp)) {
              auto targetIt = interp.opHandles.find(get.getOp());
              if (targetIt == interp.opHandles.end()) {
                get->emitOpError("target is not bound");
                return signalPassFailure();
              }
              auto drawn =
                  executeGetAttribute(targetIt->getSecond(), interp.getRng());
              if (failed(drawn)) {
                get.emitOpError("target does not admit get_attribute");
                return signalPassFailure();
              }
              interp.attrHandles.insert_or_assign(get.getAttr(), *drawn);
            } else if (auto change = dyn_cast<ChangeAttributeOp>(bodyOp)) {
              auto targetIt = interp.opHandles.find(change.getOp());
              if (targetIt == interp.opHandles.end()) {
                change->emitOpError("target is not bound");
                return signalPassFailure();
              }
              auto attrIt = interp.attrHandles.find(change.getAttr());
              if (attrIt == interp.attrHandles.end()) {
                change->emitOpError("drawn attribute is not bound by any "
                                    "get_attribute");
                return signalPassFailure();
              }
              ++numAttempts;
              if (executeChangeAttribute(targetIt->getSecond(), attrIt->second,
                                         interp.getRng())) {
                ++numHits;
              } else {
                ++numRestores;
                break;
              }
            }
          }
        }
        interp.lists[forEach.getExecuted()] =
            SmallVector<Operation *>(list.begin(), list.begin() + bound);
        continue;
      }

      // `rewrite` and `check_mutated` are bookkeeping ops; their
      // realization (digest gating) lands with the result plumbing.
    }
  }
};

} // namespace mlir::mutator
