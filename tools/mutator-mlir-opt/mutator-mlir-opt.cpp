//===- mutator-mlir-opt.cpp - MLIR mutation driver CLI ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationDriverMain.h"
#include "Mutator/RunMutation.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"

using namespace mlir;

namespace {

llvm::cl::OptionCategory &mutatorDriverCategory =
    mlir::mutator::mutatorDriverOptions();

static llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed for the mutation transform (per input file)"),
    llvm::cl::init(0), llvm::cl::cat(mutatorDriverCategory));

// Positional inputs: consumed by runFuzzerOnInputs' own scan over argv;
// registered so that cl parsing accepts them as files, not errors.
static llvm::cl::list<std::string>
    MutationInputs(llvm::cl::Positional, llvm::cl::Optional,
                   llvm::cl::desc("<input files>"));

static llvm::cl::opt<unsigned> MutationMaxSteps(
    "mutation-max-steps",
    llvm::cl::desc("Maximum committed edits per mutation strategy"),
    llvm::cl::init(1), llvm::cl::cat(mutatorDriverCategory));

static llvm::cl::opt<bool> PrintMutationRegistry(
    "print-mutation-registry",
    llvm::cl::desc("Print the mutation registry, one operation name per line"),
    llvm::cl::init(false), llvm::cl::cat(mutatorDriverCategory));

} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorPipelines();

  mlir::mutator::enableStatsPrinting(mutatorDriverCategory);

  llvm::cl::HideUnrelatedOptions(mutatorDriverCategory);
  llvm::cl::ParseCommandLineOptions(argc, argv, "mutator-mlir-opt\n");

  if (PrintMutationRegistry) {
    mlir::mutator::mutationDriverPrintRegistry();
    return 0;
  }

  mlir::mutator::MutateOptions options;
  options.rngSeed = MutationRngSeed;
  options.maxSteps = MutationMaxSteps;

  return mlir::mutator::mutationDriverRunMutate(
      argc, argv, "mutator-mlir-opt",
      [](llvm::StringRef str, const mlir::mutator::MutateOptions &options) {
        return mlir::mutator::runMutation<mlir::ModuleOp>(
            str, options,
            [](mlir::OpPassManager &pm, const mlir::mutator::MutateOptions &) {
              mlir::mutator::buildMutationPipeline(
                  pm, mlir::mutator::MutationPipelineOptions{});
            });
      },
      options);
}
