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
    `strategy.bitflip`, an action op without a body region). The conversion
    pass (`strategy-bitflip-convert`) rewrites the action into its
    primitive attribute operations, which the lowering pass
    (`mutate-execute-plan`) executes; the plan bookkeeping ops
    (`randomize`/`max_steps`/`for_each`/`rewrite`/`check_mutated`) are
    resolved by the executing passes.
  }];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def StrategyBitflipConvertPass
    : Pass<"strategy-bitflip-convert", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Rewrite bitflip actions into attribute primitives";
  let description = [{
    Rewrites each `strategy.bitflip` action into its primitive attribute
    operations (`strategy.get_attribute` + `strategy.change_attribute`)
    over the same target handle, replaces the action result uses with the
    target handle, and erases the action op. Runs between
    `mutate-implement` and `mutate-execute-plan`.
  }];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def MutateExecutePlanPass
    : Pass<"mutate-execute-plan", "::mlir::mutator::PlanModuleOp"> {
  let summary = "Execute the plan's scheduled attribute primitives";
  let description = [{
    Interprets the plan bookkeeping (`entry`, `randomize` with candidate
    admission and seeded shuffle, `max_steps`, `for_each` capped by the
    plan's step budget) and directly executes `strategy.get_attribute`
    (seeded draw of a value attribute) and `strategy.change_attribute`
    (one-bit flip, invariant re-check, restore on failure) against the
    bound target operations.
  }];
  let statistics =
      [Statistic<"numAttempts", "num-attempts", "Number of mutation attempts">,
       Statistic<"numHits", "num-hits", "Number of successful mutations">,
       Statistic<"numRestores", "num-restores",
                 "Number of mutations reverted">];
  let dependentDialects = ["mutator::MutateDialect", "mutator::StrategyDialect"];
}

def SameSigSwapConvertPass : Pass<"same-sig-swap-convert", "::mlir::ModuleOp"> {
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

def ArithLawWalkConvertPass : Pass<"arith-law-walk-convert", "::mlir::ModuleOp"> {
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
