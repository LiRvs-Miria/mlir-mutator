//===- mutator-mlir-fuzz.cpp - Mutation driver over input files -*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The fuzzer-contract driver: runs the mutation adapter over plain MLIR
// input files, the same `mutate()` entry that LLVMFuzzerCustomMutator
// serves when linked into a fuzz target.
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationDriverMain.h"

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Strategy/StrategyDialect.h"
#include "Mutator/Mutate.h"
#include "Mutator/MutationRegistry.h"
#include "Passes/Passes.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorPipelines();

  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  registry.insert<mlir::mutator::MutateDialect>();
  registry.insert<mlir::mutator::StrategyDialect>();

  // Driver-owned options must register before command-line parsing.
  mlir::mutator::enableStatsPrinting(mlir::mutator::mutatorDriverOptions());

  // runFuzzerOnInputs does not parse options; the driver flags are parsed
  // here, after which it walks the positional input files.
  llvm::cl::HideUnrelatedOptions(mlir::mutator::mutatorDriverOptions());
  llvm::cl::ParseCommandLineOptions(argc, argv, "mutator-mlir-fuzz\n");

  if (mlir::mutator::mutationDriverPrintRegistry())
    return 0;

  return mlir::mutator::mutationDriverRunMutate(argc, argv, "mutator-mlir-fuzz",
                                                mlir::mutator::mutate);
}
