//===- mutator-mlir-opt.cpp - MLIR mutation driver CLI ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Strategy/StrategyDialect.h"
#include "Mutator/MutationRegistry.h"
#include "Passes/Passes.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Support/FileUtilities.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/ADT/Statistic.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/raw_ostream.h"

namespace {

llvm::cl::OptionCategory mutatorCategory("mutator options");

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

} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);

  // Register passes and pipelines before registerCLIOptions constructs the
  // PassPipelineCLParser singleton, which snapshots registered passes.
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorPasses();
  mlir::mutator::registerMutatorPipelines();

  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  registry.insert<mlir::mutator::MutateDialect>();
  registry.insert<mlir::mutator::StrategyDialect>();

  std::string helpHeader = mlir::registerCLIOptions(
      "mutator-mlir-opt (MLIR mutation driver)\n", registry);
  auto [inputFilename, outputFilename] =
      mlir::parseCLIOptions(argc, argv, helpHeader);

  if (PrintMutationRegistry) {
    for (const std::string &name : mlir::mutator::mutationRegistry())
      llvm::outs() << name << "\n";
    return 0;
  }

  mlir::MlirOptMainConfig config =
      mlir::MlirOptMainConfig::createFromCLOptions();
  // Copy before overriding: keeps the CLI callback for --pass-pipeline / flags.
  mlir::MlirOptMainConfig cliPipelineConfig = config;
  config.setPassPipelineSetupFn(
      [cliPipelineConfig](mlir::PassManager &pm) -> mlir::LogicalResult {
        if (mlir::failed(cliPipelineConfig.setupPassPipeline(pm)))
          return mlir::failure();
        if (pm.empty()) {
          mlir::mutator::MutationPipelineOptions options;
          options.rngSeed = MutationRngSeed;
          options.maxSteps = MutationMaxSteps;
          mlir::mutator::buildMutationPipeline(pm, options);
        }
        pm.addInstrumentation(
            mlir::mutator::createMutationStatsInstrumentation());
        return mlir::success();
      });

  int status = 1;
  {
    std::string errorMessage;
    auto input = mlir::openInputFile(inputFilename, &errorMessage);
    if (!input) {
      llvm::errs() << errorMessage << "\n";
      return 1;
    }
    auto output = mlir::openOutputFile(outputFilename, &errorMessage,
                                       /*isText=*/!config.shouldEmitBytecode());
    if (!output) {
      llvm::errs() << errorMessage << "\n";
      return 1;
    }

    status = mlir::asMainReturnCode(
        mlir::MlirOptMain(output->os(), std::move(input), registry, config));
    if (status == 0)
      output->keep();
  }

#if LLVM_ENABLE_STATS
  // Print before static destruction so errs() and the collector are alive.
  if (MutatorStats)
    llvm::errs() << mlir::mutator::mutationStatsCollector().snapshot();
#endif
  return status;
}
