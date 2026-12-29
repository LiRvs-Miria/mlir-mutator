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

def MutateImplementPass : Pass<"mutate-implement", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Schedule the plan slot";
  let description = [{
    Scheduling pass over the plan: rewrites the generic `mutate.schedule`
    slots into the scheduled strategy action (currently hardcoded to
    `strategy.bitflip`, declared with its primitive program). The action
    is executed by its lowering pass (`strategy-bitflip`); the plan
    bookkeeping ops (`randomize`/`front`/`rewrite`/`check_mutated`) are
    resolved by the executing passes.
  }];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def StrategyBitflipPass : Pass<"strategy-bitflip", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Execute the scheduled strategy.bitflip actions";
  let description = [{
    Lowering of the `strategy.bitflip` action. For each action in the
    plan, resolves the target from its handle chain (`mutate.front` ->
    `mutate.randomize` -> `mutate.entry`: deterministic candidate
    collection over the entry's module, seeded shuffle, head), then
    executes the action's primitive program (`strategy.get_attribute` +
    `strategy.change_attribute`) against the target: seeded draw,
    one-bit flip, invariant re-check, restore. Runs after
    `mutate-implement`.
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

#endif // MUTATOR_STRATEGIES_PASSES
