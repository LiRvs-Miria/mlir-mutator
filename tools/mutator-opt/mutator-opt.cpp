//===- mutator-opt.cpp ------------------------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Seed/SeedDialect.h"
#include "Mutator/Mutate.h"
#include "Mutator/MutationPool.h"
#include "Strategies/Passes.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/ADT/Statistic.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"

static llvm::cl::OptionCategory MutatorOptions("mutator-opt options");

static llvm::cl::opt<bool>
    MutateMode("mutate",
               llvm::cl::desc("Run the mutation adapter over the input files"),
               llvm::cl::init(false), llvm::cl::cat(MutatorOptions));

static llvm::cl::opt<bool> PrintMutationPool(
    "print-mutation-pool",
    llvm::cl::desc("Print the mutation pool, one operation name per line"),
    llvm::cl::init(false), llvm::cl::cat(MutatorOptions));

static llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed for the mutation transform (per input file)"),
    llvm::cl::init(0), llvm::cl::cat(MutatorOptions));

#if LLVM_ENABLE_STATS
static llvm::cl::opt<bool> MutatorStats(
    "mutator-stats",
    llvm::cl::desc("Print aggregated mutation statistics before exit"),
    llvm::cl::init(false), llvm::cl::cat(MutatorOptions));
#endif

// The output must parse under the consumer's registry.
static int testOneMutate(const uint8_t *Data, size_t Size) {
  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  auto out = mlir::mutator::mutate(str, MutationRngSeed);
  if (mlir::failed(out)) {
    llvm::errs() << "mutator-opt: input does not parse as MLIR\n";
    return 1;
  }

  mlir::MLIRContext &context = mlir::mutator::mutationContext();
  auto module = mlir::parseSourceString<mlir::ModuleOp>(
      *out, mlir::ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module) {
    llvm::errs() << "mutator-opt: mutated output does not parse\n";
    return 1;
  }

  llvm::outs() << *out;
  return 0;
}

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  // mutate() builds passes directly; these registrations serve the CLI names.
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorBitflipPass();
  mlir::mutator::registerMutatorSameSigSwapPass();

  // Driver registry for parsing inputs and -p pipelines.
  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  registry.insert<mlir::mutator::SeedDialect>();

  auto helpHeader = mlir::registerCLIOptions("MLIR mutator driver\n", registry);
  // Keep --help focused on the driver's own options. Unrelated LLVM/MLIR
  // options stay registered and functional; they are hidden from the listing.
  llvm::cl::HideUnrelatedOptions(MutatorOptions);
  auto [inputFilename, outputFilename] =
      mlir::parseCLIOptions(argc, argv, helpHeader);

  if (PrintMutationPool) {
    for (const std::string &name : mlir::mutator::mutationPool())
      llvm::outs() << name << "\n";
    return 0;
  }

  if (MutateMode) {
    int status = llvm::runFuzzerOnInputs(argc, argv, testOneMutate);
#if LLVM_ENABLE_STATS
    if (MutatorStats)
      llvm::errs() << mlir::mutator::mutationStatsCollector().snapshot();
#endif
    return status;
  }

  auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code ec = buffer.getError()) {
    llvm::errs() << "mutator-opt: cannot open " << inputFilename << ": "
                 << ec.message() << "\n";
    return 1;
  }
  return mlir::asMainReturnCode(
      mlir::MlirOptMain(llvm::outs(), std::move(*buffer), registry,
                        mlir::MlirOptMainConfig::createFromCLOptions()));
}
