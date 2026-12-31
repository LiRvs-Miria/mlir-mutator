//===- Passes.td - Mutation transform pass declarations -----*- tablegen -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_STRATEGIES_PASSES
#define MUTATOR_STRATEGIES_PASSES

include "mlir/Pass/PassBase.td"

def MutateImplementPass
    : Pass<"mutate-implement", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Schedule the plan slot";
  let description = [{
    Scheduling pass over the plan: rewrites the generic `mutate.schedule`
    slots into the scheduled strategy action (currently hardcoded to
    `strategy.bitflip`, emitted without its primitive program). The
    program is filled by the same-dialect conversion pass
    (`strategy-bitflip-convert`), and the action is executed by its
    lowering pass (`strategy-bitflip`); the plan bookkeeping ops
    (`randomize`/`max_steps`/`for_each`/`rewrite`/`check_mutated`) are
    resolved by the executing passes.
  }];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def StrategyBitflipConvertPass : Pass<"strategy-bitflip-convert", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Fill bitflip actions with their primitive programs";
  let description = [{
    Same-dialect conversion of the `strategy.bitflip` action: fills the
    empty body region with the action's primitive program
    (`strategy.get_attribute` + `strategy.change_attribute`). Actions
    that already carry a primitive program, e.g. from a hand-written
    plan, pass through unchanged. Runs between `mutate-implement` a nd
    `strategy - bitflip`.
}];
let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def StrategyBitflipPass
    : Pass<"strategy-bitflip", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Execute the scheduled strategy.bitflip actions";
  let description = [{
    Lowering of the `strategy.bitflip` action: the attribute operations of
    the primitive program are applied as actual attribute value changes.
    For each action in the plan, resolves the target from its handle chain
    (candidate collection under the op-owned admission predicate, seeded
    shuffle; the `mutate.for_each` bound caps the executed targets), then executes the primitive program (`strategy.get_attribute` +
    `strategy.change_attribute`) against the target: seeded draw, one-bit
    flip, invariant re-check, restore. Runs after `strategy-bitflip-convert`.
  }];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def MutatorSameSigSwapPass : Pass<"mutator-same-sig-swap", "::mlir::ModuleOp"> {
  let summary =
      "Swap a random operation with a same-signature operation from the module";
  let statistics =
      [Statistic<"numAttempts", "num-attempts", "Number of mutation attempts">,
       Statistic<"numHits", "num-hits", "Number of successful mutations">,
       Statistic<"numRestores", "num-restores",
                 "Number of mutations reverted">];
  let options = [Option<"rngSeed", "rng-seed", "unsigned", /*default*/ "0",
                        "Seed for the mutation RNG">,
  ];
}

def MutatorArithLawWalkPass : Pass<"mutator-arith-law-walk", "::mlir::ModuleOp"> {
  let summary = "Apply seeded arith law rewrites (law-walk strategy)";
  let statistics =
      [Statistic<"numAttempts", "num-attempts",
                 "Number of law applications tried">,
       Statistic<"numHits", "num-hits",
                 "Number of successful law applications">,
       Statistic<"numRestores", "num-restores",
                 "Number of applications reverted">];
  let options = [
    Option<"rngSeed", "rng-seed", "unsigned", /*default*/ "0",
           "Seed for the mutation RNG">,
    Option<"maxSteps", "max-steps", "unsigned", /*default*/ "1",
           "Maximum law applications per run">,
  ];
}

def MutateBuildPlanPass : Pass<"mutate-build-plan", "::mlir::ModuleOp"> {
  let summary = "Wrap the input module into a mutation plan scaffold";
  let description = [{
    Wraps the input module body in a `builtin.module` inside one `mutate.entry`
    of a `mutate.module` plan, and builds the strategy-agnostic scaffold
    (`mutate.randomize`, `mutate.max_steps`, `mutate.for_each` over a
    `mutate.schedule` slot, `mutate.rewrite`, `mutate.check_mutated`).
  }];
  let options = [
    Option<"rngSeed", "rng-seed", "int64_t", /*default*/ "0",
           "Seed for the mutation RNG">,
    Option<"maxSteps", "max-steps", "int64_t", /*default*/ "1",
           "Maximum steps per plan">,
  ];
  let dependentDialects = ["mutator::MutateDialect"];
}

def MutateExtractResultPass
    : Pass<"mutate-extract-result", "::mlir::ModuleOp"> {
  let summary = "Replace the plan wrapper with the entry module body";
  let description = [{
    Moves the operations of the `builtin.module` in the plan's `mutate.entry`
    back into the enclosing module body and erases the `mutate.module`.
    Fails if the module body does not hold exactly one `mutate.module` or the
    entry does not hold one `builtin.module`.
  }];
  let dependentDialects = ["mutator::MutateDialect"];
}

#endif // MUTATOR_STRATEGIES_PASSES
