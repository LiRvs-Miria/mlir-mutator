//===- mutator-mlir-opt.cpp - MLIR mutation driver CLI ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationRegistry.h"
#include "Mutator/RunMutation.h"
#include "Passes/Passes.h"
#include "Passes/Pipelines.h"

#include "mlir/Support/FileUtilities.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/ToolOutputFile.h"

using namespace mlir;

namespace {

llvm::cl::OptionCategory mutatorCategory("mutator options");

llvm::cl::opt<std::string> inputFilename(llvm::cl::Positional,
                                         llvm::cl::desc("<input file>"),
                                         llvm::cl::init("-"),
                                         llvm::cl::cat(mutatorCategory));

llvm::cl::opt<std::string> outputFilename("o",
                                          llvm::cl::desc("Output filename"),
                                          llvm::cl::value_desc("filename"),
                                          llvm::cl::init("-"),
                                          llvm::cl::cat(mutatorCategory));

llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed for the mutation transform (per input file)"),
    llvm::cl::init(0), llvm::cl::cat(mutatorCategory));

llvm::cl::opt<unsigned> MutationMaxSteps(
    "mutation-max-steps",
    llvm::cl::desc("Maximum committed edits per mutation strategy"),
    llvm::cl::init(1), llvm::cl::cat(mutatorCategory));

llvm::cl::opt<bool> PrintMutationRegistry(
    "print-mutation-registry",
    llvm::cl::desc("Print the mutation registry, one operation name per line"),
    llvm::cl::init(false), llvm::cl::cat(mutatorCategory));

#if LLVM_ENABLE_STATS
llvm::cl::opt<bool> MutatorStats(
    "mutator-stats",
    llvm::cl::desc("Print aggregated mutation statistics before exit"),
    llvm::cl::init(false), llvm::cl::cat(mutatorCategory));
#endif

void enableStatsPrinting() {
#if LLVM_ENABLE_STATS
  atexit(+[] {
    if (MutatorStats)
      llvm::errs() << mlir::mutator::mutationStatsCollector().snapshot();
  });
#endif
}

LogicalResult runTool() {
  if (PrintMutationRegistry) {
    for (const std::string &name : mlir::mutator::mutationRegistry())
      llvm::outs() << name << "\n";
    return success();
  }

  std::string errorMessage;
  auto input = openInputFile(inputFilename, &errorMessage);
  if (!input) {
    llvm::errs() << errorMessage << "\n";
    return failure();
  }

  auto output = openOutputFile(outputFilename, &errorMessage);
  if (!output) {
    llvm::errs() << errorMessage << "\n";
    return failure();
  }

  mlir::mutator::MutateOptions options;
  options.rngSeed = MutationRngSeed;
  options.maxSteps = MutationMaxSteps;

  mlir::LogicalResult passManagerCLOptionsResult = mlir::success();
  auto out = mlir::mutator::runMutation<mlir::ModuleOp>(
      input->getBuffer(), options,
      [&](mlir::PassManager &pm, const mlir::mutator::MutateOptions &options) {
        // Apply any generic pass manager command line options.
        passManagerCLOptionsResult = mlir::applyPassManagerCLOptions(pm);
        if (mlir::failed(passManagerCLOptionsResult))
          return;
        mlir::mutator::MutationPipelineOptions pipelineOptions;
        pipelineOptions.rngSeed = options.rngSeed;
        pipelineOptions.maxSteps = options.maxSteps;
        mlir::mutator::buildMutationPipeline(pm, pipelineOptions);
      });
  if (mlir::failed(passManagerCLOptionsResult))
    return failure();
  if (failed(out)) {
    llvm::errs() << "mutator-mlir-opt: input does not parse as MLIR\n";
    return failure();
  }

  output->os() << *out << "\n";
  output->keep();
  return success();
}

} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  enableStatsPrinting();

  llvm::cl::HideUnrelatedOptions(mutatorCategory);
  mlir::mutator::registerMutatorPasses();
  mlir::registerPassManagerCLOptions();
  llvm::cl::ParseCommandLineOptions(argc, argv, "mutator-mlir-opt\n");

  return asMainReturnCode(runTool());
}
