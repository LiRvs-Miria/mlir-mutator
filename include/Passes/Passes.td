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
  let summary = "Populate and schedule the mutation plan";
  let description = [{
    Populates the plan for the scheduling strategy selected by `strategy`:
    - `bitflip` (default): builds the candidate scaffold
      (`mutate.randomize`, `mutate.max_steps`, `mutate.for_each` over a
      `mutate.schedule` slot, `mutate.rewrite`, `mutate.check_mutated`)
      when the plan contains only its entry, and rewrites each
      `mutate.schedule` slot into a `strategy.bitflip` action, which
      `strategy-bitflip-convert` then lowers into primitive attribute
      operations.
    - `arith-law-walk`: emits one plan-level `mutate.apply_pass` leaf recipe
      for `arith-law-walk-convert` over the entry payload module using the
      plan's `max_steps` and `rng_seed`, and a `mutate.check_mutated`
      comparing that entry with itself. `mutate.schedule` slots and unused
      candidate scaffold operations are removed.
    The lowering pass (`mutate-execute-plan`) interprets the resulting
    plan.
  }];
  let options = [
    Option<"strategy", "strategy", "::mlir::mutator::SchedulingStrategy",
           /*default*/ "::mlir::mutator::SchedulingStrategy::Bitflip",
           "Strategy used to fill schedule slots",
           [{::llvm::cl::values(
             clEnumValN(::mlir::mutator::SchedulingStrategy::Bitflip, "bitflip",
                        "Schedule bitflip attribute mutations"),
             clEnumValN(::mlir::mutator::SchedulingStrategy::ArithLawWalk,
                        "arith-law-walk",
                        "Schedule arith law-walk leaf pass recipe")
           )}]>,
  ];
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
  let summary = "Execute a mutation plan's schedule and leaf actions";
  let description = [{
    Interprets the plan bookkeeping (`entry`, `randomize` with candidate
    admission and seeded shuffle, `max_steps`, `for_each` over live
    candidates within the step budget, `rewrite` digest update, and
    `check_mutated` digest comparison recorded in `committed`) and executes
    leaf actions: `strategy.get_attribute`/`strategy.change_attribute`
    primitives (counted in this pass's statistics) and `mutate.apply_pass`
    recipes (nested pipelines on payload targets, reported by the leaf
    passes and restored from an entry snapshot on failure). Fails on
    unlowered `mutate` or `strategy` plan operations (run scheduling and
    conversion passes first).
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
  let summary = "Wrap the input module into a mutate.entry in a new plan";
  let description = [{
    Wraps the input module body in a `builtin.module` inside one `mutate.entry`
    of a `mutate.module` plan (recording `rng_seed` and `max_steps` on the
    plan). `mutate-implement` populates the plan body for the selected
    scheduling strategy.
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
    Moves the operations of an entry's `builtin.module` back into the
    enclosing module body and erases the `mutate.module`. The entry is
    selected by the plan's `mutate.check_mutated`: its `mutated` operand
    when `committed` is true, its `original` operand otherwise. Without
    `mutate.check_mutated`, uses the plan's first `mutate.entry`.
    Fails if the module body does not hold exactly one `mutate.module` or the
    selected entry does not hold one `builtin.module`.
  }];
  let dependentDialects = ["mutator::MutateDialect"];
}

#endif // MUTATOR_STRATEGIES_PASSES
