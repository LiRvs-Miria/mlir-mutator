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

def MutatorBitflipPass : Pass<"mutator-bitflip", "::mlir::ModuleOp"> {
  let summary =
      "Flip one bit of a random integer attribute on a random operation";
  let statistics =
      [Statistic<"numAttempts", "num-attempts", "Number of mutation attempts">,
       Statistic<"numHits", "num-hits", "Number of successful mutations">,
       Statistic<"numRestores", "num-restores",
                 "Number of mutations reverted">];
  let options = [Option<"rngSeed", "rng-seed", "unsigned", /*default*/ "0",
                        "Seed for the mutation RNG">,
                  Option<"maxSteps", "max-steps", "unsigned",
                         /*default*/ "1", "Maximum bit flips per run">,
  ];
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
