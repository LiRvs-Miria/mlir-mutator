//===- MutationDriverMain.cpp - Shared driver main -------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationDriverMain.h"
#include "Mutator/MutationRegistry.h"

#include "mlir/IR/MLIRContext.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/Statistic.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"

using namespace mlir;

namespace mlir::mutator {

namespace {

llvm::cl::OptionCategory mutatorDriverCategory("mutator options");

static llvm::cl::opt<bool>
    MutateMode("mutate",
               llvm::cl::desc("Run the mutation adapter over the input files"),
               llvm::cl::init(false), llvm::cl::cat(mutatorDriverCategory));

static llvm::cl::opt<bool> PrintMutationRegistry(
    "print-mutation-registry",
    llvm::cl::desc("Print the mutation registry, one operation name per line"),
    llvm::cl::init(false), llvm::cl::cat(mutatorDriverCategory));

static llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed for the mutation transform (per input file)"),
    llvm::cl::init(0), llvm::cl::cat(mutatorDriverCategory));

static llvm::cl::opt<unsigned> MutationMaxSteps(
    "mutation-max-steps",
    llvm::cl::desc("Maximum committed edits per mutation strategy"),
    llvm::cl::init(1), llvm::cl::cat(mutatorDriverCategory));

// llvm::runFuzzerOnInputs takes a plain function pointer, so the target
// entry and tool name ride on file-scope statics for the process lifetime.
StringRef gToolName;
MutateEntry gEntry;

// The output must parse under the consumer's registry.
int testOneMutate(const uint8_t *Data, size_t Size) {
  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  MutateOptions options;
  options.rngSeed = MutationRngSeed;
  options.maxSteps = MutationMaxSteps;
  auto out = gEntry(str, options);
  if (llvm::failed(out)) {
    llvm::errs() << gToolName << ": input does not parse as MLIR\n";
    return 1;
  }

  MLIRContext &context = mutationContext();
  auto module = mlir::parseSourceString<mlir::ModuleOp>(
      *out, mlir::ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module) {
    llvm::errs() << gToolName << ": mutated output does not parse\n";
    return 1;
  }

  llvm::outs() << *out << "\n";
  return 0;
}

} // namespace

llvm::cl::OptionCategory &mutatorDriverOptions() {
  return mutatorDriverCategory;
}

void enableStatsPrinting(llvm::cl::OptionCategory &cat) {
#if LLVM_ENABLE_STATS
  static llvm::cl::opt<bool> statsOpt(
      "mutator-stats",
      llvm::cl::desc("Print aggregated mutation statistics before exit"),
      llvm::cl::init(false), llvm::cl::cat(cat));
  atexit(+[] {
    if (statsOpt)
      llvm::errs() << mutationStatsCollector().snapshot();
  });
#endif
}

bool mutationDriverPrintRegistry() {
  if (!PrintMutationRegistry)
    return false;
  for (const std::string &name : mutationRegistry())
    llvm::outs() << name << "\n";
  return true;
}

std::optional<int> mutationDriverRunMutate(int argc, char **argv,
                                           llvm::StringRef toolName,
                                           MutateEntry entry) {
  if (!MutateMode)
    return std::nullopt;
  gToolName = toolName;
  gEntry = entry;
  return llvm::runFuzzerOnInputs(argc, argv, testOneMutate);
}

} // namespace mlir::mutator
