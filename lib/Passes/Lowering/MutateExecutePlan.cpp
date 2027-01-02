//===- MutateExecutePlan.cpp - Plan execution pass --------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Strategy/StrategyOps.h"
#include "Passes/ArithLaws.h"
#include "Passes/Lowering.h"
#include "Passes/Passes.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Operation.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/IR/PatternMatch.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Pass/PassRegistry.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Support/SHA1.h"
#include "llvm/Support/raw_ostream.h"

#include <functional>
#include <memory>
#include <random>
#include <string>

using namespace mlir;
using namespace mlir::mutator;

namespace mlir::mutator {

#define GEN_PASS_DEF_MUTATEEXECUTEPLANPASS
#include "Passes/Passes.h.inc"

namespace {

enum class ExecStatus { Continue, BreakIteration, Fail };

struct PlanExecutionState;
using HandlerFn = ExecStatus (*)(Operation *, PlanExecutionState &);

ExecStatus handleEntry(Operation *op, PlanExecutionState &state);
ExecStatus handleRandomize(Operation *op, PlanExecutionState &state);
ExecStatus handleMaxSteps(Operation *op, PlanExecutionState &state);
ExecStatus handleForEach(Operation *op, PlanExecutionState &state);
ExecStatus handleRewrite(Operation *op, PlanExecutionState &state);
ExecStatus handleCheckMutated(Operation *op, PlanExecutionState &state);
ExecStatus handleGetAttribute(Operation *op, PlanExecutionState &state);
ExecStatus handleChangeAttribute(Operation *op, PlanExecutionState &state);
ExecStatus handleGetLaw(Operation *op, PlanExecutionState &state);
ExecStatus handleApplyLaw(Operation *op, PlanExecutionState &state);
ExecStatus handleApplyPass(Operation *op, PlanExecutionState &state);

struct EntryBinding {
  ModuleOp module;
  std::string digest;
};

struct LawBinding {
  Operation *target;
  const RewritePattern *law;
};

std::string computeDigest(ModuleOp module) {
  std::string text;
  llvm::raw_string_ostream os(text);
  module.print(os);
  llvm::SHA1 sha;
  sha.update(text);
  return llvm::toHex(sha.final());
}

struct PlanExecutionState {
  PlanExecutionState(
      PlanModuleOp plan,
      llvm::function_ref<LogicalResult(OpPassManager &, Operation *)>
          runPipeline,
      uint64_t seed, Pass::Statistic *numAttempts, Pass::Statistic *numHits,
      Pass::Statistic *numRestores)
      : plan(plan), runPipeline(runPipeline), rng(static_cast<unsigned>(seed)),
        numAttempts(numAttempts), numHits(numHits), numRestores(numRestores) {}

  PlanModuleOp plan;
  llvm::function_ref<LogicalResult(OpPassManager &, Operation *)> runPipeline;
  std::mt19937 rng;
  Pass::Statistic *numAttempts;
  Pass::Statistic *numHits;
  Pass::Statistic *numRestores;

  DenseMap<Value, EntryBinding> entries;
  DenseMap<Value, SmallVector<Operation *>> lists;
  DenseMap<Value, uint64_t> steps;
  DenseMap<Value, Operation *> opHandles;
  DenseMap<Value, NamedAttribute> attrHandles;
  DenseMap<Value, LawBinding> lawHandles;

  DenseSet<Operation *> liveOps;
  DenseMap<Operation *, OwningOpRef<ModuleOp>> snapshots;

  ArithLawTable &getLawTable(MLIRContext *context) {
    if (!lawTable)
      lawTable = std::make_unique<ArithLawTable>(context);
    return *lawTable;
  }

  std::unique_ptr<ArithLawTable> lawTable;

  void refreshLiveOps() {
    liveOps.clear();
    SmallPtrSet<Operation *, 4> visited;
    for (const auto &entry : entries) {
      ModuleOp module = entry.getSecond().module;
      if (!module || !visited.insert(module.getOperation()).second)
        continue;
      module->walk([&](Operation *op) {
        liveOps.insert(op);
        return WalkResult::advance();
      });
    }
  }

  bool isLive(Operation *op) const { return liveOps.contains(op); }

  ModuleOp findEntryModule(Operation *target) {
    for (const auto &entry : entries) {
      ModuleOp module = entry.getSecond().module;
      if (!module)
        continue;
      if (module.getOperation() == target ||
          module.getOperation()->isAncestor(target))
        return module;
    }
    return ModuleOp();
  }

  void ensureSnapshot(ModuleOp module) {
    Operation *key = module.getOperation();
    if (snapshots.contains(key))
      return;
    snapshots.try_emplace(key, OwningOpRef<ModuleOp>(cast<ModuleOp>(
                                   module.getOperation()->clone())));
  }

  // Splice into the existing module so its ModuleOp handle and bindings
  // survive.
  void restoreSnapshot(ModuleOp module) {
    auto it = snapshots.find(module.getOperation());
    if (it == snapshots.end())
      return;
    OwningOpRef<ModuleOp> fresh(
        cast<ModuleOp>(it->second.get().getOperation()->clone()));
    Block *body = module.getBody();
    body->getOperations().clear();
    body->getOperations().splice(body->end(),
                                 fresh.get().getBody()->getOperations());
  }
};

ExecStatus dispatchOp(Operation *op, PlanExecutionState &state) {
  static const llvm::StringMap<HandlerFn> handlers = {
      {EntryOp::getOperationName(), handleEntry},
      {RandomizeOp::getOperationName(), handleRandomize},
      {MaxStepsOp::getOperationName(), handleMaxSteps},
      {ForEachOp::getOperationName(), handleForEach},
      {RewriteOp::getOperationName(), handleRewrite},
      {CheckMutatedOp::getOperationName(), handleCheckMutated},
      {GetAttributeOp::getOperationName(), handleGetAttribute},
      {ChangeAttributeOp::getOperationName(), handleChangeAttribute},
      {GetLawOp::getOperationName(), handleGetLaw},
      {ApplyLawOp::getOperationName(), handleApplyLaw},
      {ApplyPassOp::getOperationName(), handleApplyPass},
  };
  auto it = handlers.find(op->getName().getStringRef());
  if (it != handlers.end())
    return it->second(op, state);

  StringRef dialect = op->getName().getDialectNamespace();
  if (dialect == "mutate" || dialect == "strategy") {
    op->emitOpError("unhandled plan operation; run scheduling and conversion "
                    "passes before executing the plan");
    return ExecStatus::Fail;
  }
  return ExecStatus::Continue;
}

ExecStatus handleEntry(Operation *op, PlanExecutionState &state) {
  auto entry = cast<EntryOp>(op);
  ModuleOp module = cast<ModuleOp>(entry.getBody().front().front());
  state.entries[entry.getResult()] =
      EntryBinding{module, computeDigest(module)};
  state.refreshLiveOps();
  return ExecStatus::Continue;
}

ExecStatus handleRandomize(Operation *op, PlanExecutionState &state) {
  auto randomize = cast<RandomizeOp>(op);
  auto entryIt = state.entries.find(randomize.getEntry());
  if (entryIt == state.entries.end()) {
    randomize.emitOpError("entry is not bound");
    return ExecStatus::Fail;
  }
  ModuleOp module = entryIt->getSecond().module;
  SmallVector<Operation *> candidates;
  module->walk([&](Operation *candidate) {
    if (candidate == module.getOperation())
      return WalkResult::advance();
    if (admitsGetAttribute(candidate))
      candidates.push_back(candidate);
    return WalkResult::advance();
  });
  std::shuffle(candidates.begin(), candidates.end(), state.rng);
  state.lists[randomize.getOpList()] = std::move(candidates);
  return ExecStatus::Continue;
}

ExecStatus handleMaxSteps(Operation *op, PlanExecutionState &state) {
  auto maxSteps = cast<MaxStepsOp>(op);
  state.steps[maxSteps.getResult()] = state.plan.getMaxSteps();
  return ExecStatus::Continue;
}

ExecStatus handleForEach(Operation *op, PlanExecutionState &state) {
  auto forEach = cast<ForEachOp>(op);
  auto listIt = state.lists.find(forEach.getList());
  if (listIt == state.lists.end()) {
    forEach.emitOpError("candidates are not bound");
    return ExecStatus::Fail;
  }
  auto stepsIt = state.steps.find(forEach.getBound());
  if (stepsIt == state.steps.end()) {
    forEach.emitOpError("bound is not materialized from the plan");
    return ExecStatus::Fail;
  }

  state.refreshLiveOps();
  SmallVector<Operation *> &list = listIt->getSecond();
  uint64_t budget = stepsIt->getSecond();
  Block &body = forEach.getBody().front();
  SmallVector<Operation *> executed;
  for (size_t i = 0; i < list.size() && executed.size() < budget; ++i) {
    Operation *candidate = list[i];
    if (!state.isLive(candidate))
      continue;
    state.opHandles.insert_or_assign(body.getArgument(0), candidate);
    for (Operation &bodyOp : body.getOperations()) {
      ExecStatus status = dispatchOp(&bodyOp, state);
      if (status == ExecStatus::Fail)
        return ExecStatus::Fail;
      if (status == ExecStatus::BreakIteration)
        break;
    }
    executed.push_back(candidate);
  }
  state.lists.insert_or_assign(forEach.getExecuted(), std::move(executed));
  return ExecStatus::Continue;
}

ExecStatus handleRewrite(Operation *op, PlanExecutionState &state) {
  auto rewrite = cast<RewriteOp>(op);
  auto entryIt = state.entries.find(rewrite.getEntry());
  if (entryIt == state.entries.end()) {
    rewrite.emitOpError("entry is not bound");
    return ExecStatus::Fail;
  }
  ModuleOp module = entryIt->getSecond().module;
  state.entries[rewrite.getResult()] =
      EntryBinding{module, computeDigest(module)};
  return ExecStatus::Continue;
}

ExecStatus handleCheckMutated(Operation *op, PlanExecutionState &state) {
  auto check = cast<CheckMutatedOp>(op);
  auto mutatedIt = state.entries.find(check.getMutated());
  auto originalIt = state.entries.find(check.getOriginal());
  if (mutatedIt == state.entries.end() || originalIt == state.entries.end()) {
    check.emitOpError("entry is not bound");
    return ExecStatus::Fail;
  }
  bool changed = computeDigest(mutatedIt->getSecond().module) !=
                 originalIt->getSecond().digest;
  check.setCommitted(changed);
  return ExecStatus::Continue;
}

ExecStatus handleGetAttribute(Operation *op, PlanExecutionState &state) {
  auto get = cast<GetAttributeOp>(op);
  auto targetIt = state.opHandles.find(get.getOp());
  if (targetIt == state.opHandles.end()) {
    get.emitOpError("target is not bound");
    return ExecStatus::Fail;
  }
  Operation *target = targetIt->getSecond();
  if (!state.isLive(target)) {
    state.attrHandles.erase(get.getAttr());
    return ExecStatus::Continue;
  }
  auto drawn = executeGetAttribute(target, state.rng);
  if (failed(drawn)) {
    get.emitOpError("target does not admit get_attribute");
    return ExecStatus::Fail;
  }
  state.attrHandles.insert_or_assign(get.getAttr(), *drawn);
  return ExecStatus::Continue;
}

ExecStatus handleChangeAttribute(Operation *op, PlanExecutionState &state) {
  auto change = cast<ChangeAttributeOp>(op);
  auto targetIt = state.opHandles.find(change.getOp());
  if (targetIt == state.opHandles.end()) {
    change.emitOpError("target is not bound");
    return ExecStatus::Fail;
  }
  auto attrIt = state.attrHandles.find(change.getAttr());
  if (attrIt == state.attrHandles.end()) {
    change.emitOpError("drawn attribute is not bound by any get_attribute");
    return ExecStatus::Fail;
  }
  Operation *target = targetIt->getSecond();
  if (!state.isLive(target))
    return ExecStatus::Continue;
  ++*state.numAttempts;
  if (executeChangeAttribute(target, attrIt->getSecond(), state.rng)) {
    ++*state.numHits;
    return ExecStatus::Continue;
  }
  ++*state.numRestores;
  return ExecStatus::BreakIteration;
}

ExecStatus handleGetLaw(Operation *op, PlanExecutionState &state) {
  auto getLaw = cast<GetLawOp>(op);
  auto entryIt = state.entries.find(getLaw.getEntry());
  if (entryIt == state.entries.end()) {
    getLaw.emitOpError("entry is not bound");
    return ExecStatus::Fail;
  }
  Operation *target = nullptr;
  const RewritePattern *law =
      state.getLawTable(op->getContext())
          .draw(entryIt->getSecond().module, state.rng, target);
  if (law) {
    state.lawHandles[getLaw.getLaw()] = {target, law};
    getLaw.setChosenAttr(
        StringAttr::get(op->getContext(), law->getDebugName()));
  } else {
    state.lawHandles[getLaw.getLaw()] = {nullptr, nullptr};
    getLaw.setChosenAttr(StringAttr());
  }
  return ExecStatus::Continue;
}

ExecStatus handleApplyLaw(Operation *op, PlanExecutionState &state) {
  auto applyLaw = cast<ApplyLawOp>(op);
  auto entryIt = state.entries.find(applyLaw.getEntry());
  if (entryIt == state.entries.end()) {
    applyLaw.emitOpError("entry is not bound");
    return ExecStatus::Fail;
  }
  auto lawIt = state.lawHandles.find(applyLaw.getLaw());
  if (lawIt == state.lawHandles.end()) {
    applyLaw.emitOpError("law handle is not bound by any get_law");
    return ExecStatus::Fail;
  }

  Operation *target = lawIt->getSecond().target;
  const RewritePattern *law = lawIt->getSecond().law;
  auto setOutcome = [&](StringRef outcome) {
    applyLaw.setOutcomeAttr(StringAttr::get(op->getContext(), outcome));
  };
  if (!target || !law) {
    setOutcome("exhausted");
    return ExecStatus::Continue;
  }
  if (!state.isLive(target)) {
    setOutcome("stale");
    return ExecStatus::Continue;
  }
  if (!entryIt->getSecond().module->isAncestor(target)) {
    applyLaw.emitOpError("drawn law target is outside the given entry module");
    return ExecStatus::Fail;
  }

  ++*state.numAttempts;
  if (ArithLawTable::apply(target, law)) {
    ++*state.numHits;
    setOutcome("hit");
    // Law rewrites may erase or replace ops; drop dangling handle pointers.
    state.refreshLiveOps();
  } else {
    ++*state.numRestores;
    setOutcome("restored");
  }
  return ExecStatus::Continue;
}

std::string serializePassOptions(DictionaryAttr options) {
  std::string text;
  llvm::raw_string_ostream os(text);
  std::function<void(Attribute)> appendValue = [&](Attribute valueAttr) {
    if (auto arrayAttr = dyn_cast<ArrayAttr>(valueAttr)) {
      llvm::interleave(arrayAttr, os, appendValue, ",");
    } else if (auto strAttr = dyn_cast<StringAttr>(valueAttr)) {
      os << strAttr.getValue();
    } else {
      valueAttr.print(os, /*elideType=*/true);
    }
  };
  llvm::interleave(
      options, os,
      [&](NamedAttribute namedAttr) {
        os << namedAttr.getName().str() << "=";
        appendValue(namedAttr.getValue());
      },
      " ");
  return text;
}

ExecStatus handleApplyPass(Operation *op, PlanExecutionState &state) {
  auto applyPass = cast<ApplyPassOp>(op);
  Operation *target = nullptr;
  if (auto entryIt = state.entries.find(applyPass.getTarget());
      entryIt != state.entries.end()) {
    target = entryIt->getSecond().module.getOperation();
  } else if (auto handleIt = state.opHandles.find(applyPass.getTarget());
             handleIt != state.opHandles.end()) {
    target = handleIt->getSecond();
    if (!state.isLive(target))
      return ExecStatus::Continue;
  } else {
    applyPass.emitOpError("target handle is not bound");
    return ExecStatus::Fail;
  }

  // Payload/schedule separation: only live ops inside entry payloads (never
  // schedule IR or the plan op itself) may receive nested pipelines.
  if (!state.isLive(target) || target == state.plan.getOperation() ||
      !state.plan.getOperation()->isAncestor(target) ||
      target->isAncestor(applyPass.getOperation())) {
    applyPass.emitOpError(
        "target must be a live payload operation inside entry");
    return ExecStatus::Fail;
  }
  if (!target->hasTrait<OpTrait::IsIsolatedFromAbove>()) {
    applyPass.emitOpError("target operation must be isolated from above");
    return ExecStatus::Fail;
  }

  ModuleOp entryModule = state.findEntryModule(target);
  if (!entryModule) {
    applyPass.emitOpError("target is not inside a bound entry module");
    return ExecStatus::Fail;
  }

  StringRef passName = applyPass.getPassName();
  const PassRegistryEntry *info = PassPipelineInfo::lookup(passName);
  if (!info)
    info = PassInfo::lookup(passName);
  if (!info) {
    applyPass.emitOpError("unknown pass or pass pipeline: ") << passName;
    return ExecStatus::Fail;
  }

  std::string options = serializePassOptions(applyPass.getOptions());
  OpPassManager pipeline(target->getName(), OpPassManager::Nesting::Implicit);
  if (failed(info->addToPipeline(pipeline, options, [&](const Twine &msg) {
        applyPass.emitOpError(msg);
        return failure();
      }))) {
    applyPass.emitOpError("failed to add pass or pass pipeline: ") << passName;
    return ExecStatus::Fail;
  }

  state.ensureSnapshot(entryModule);
  // A fresh OpPassManager per run ensures each leaf pass instance runs once so
  // PassInstrumentation records its statistics exactly once.
  if (failed(state.runPipeline(pipeline, target)) ||
      failed(mlir::verify(target))) {
    state.restoreSnapshot(entryModule);
    applyPass.emitOpError("leaf pass pipeline failed on payload target");
    return ExecStatus::Fail;
  }

  state.refreshLiveOps();
  return ExecStatus::Continue;
}

} // namespace

struct MutateExecutePlanPass
    : impl::MutateExecutePlanPassBase<MutateExecutePlanPass> {
  using impl::MutateExecutePlanPassBase<
      MutateExecutePlanPass>::MutateExecutePlanPassBase;

  void runOnOperation() override {
    PlanModuleOp plan = getOperation();
    auto runPipeline = [this](OpPassManager &pm, Operation *target) {
      return this->runPipeline(pm, target);
    };
    PlanExecutionState state(plan, runPipeline, plan.getRngSeed(), &numAttempts,
                             &numHits, &numRestores);
    for (Operation &op : plan.getBody().front().getOperations()) {
      if (dispatchOp(&op, state) == ExecStatus::Fail) {
        signalPassFailure();
        return;
      }
    }
  }
};

} // namespace mlir::mutator
