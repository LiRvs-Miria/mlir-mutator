//===- MutationDriverMain.cpp - Shared driver main -------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationDriverMain.h"
#include "Mutator/MutationRegistry.h"

#include "llvm/ADT/Statistic.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"

using namespace mlir;

namespace mlir::mutator {

namespace {

llvm::cl::OptionCategory mutatorDriverCategory("mutator options");

// llvm::runFuzzerOnInputs takes a plain function pointer, so the tool name
// and the option values ride on file-scope statics for the process lifetime.
StringRef gToolName;
MutateEntry gEntry;
MutateOptions gOptions;

// The output must parse under the consumer's registry.
int testOneMutate(const uint8_t *Data, size_t Size) {
  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  auto out = gEntry(str, gOptions);
  if (llvm::failed(out)) {
    llvm::errs() << gToolName << ": input does not parse as MLIR\n";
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

void mutationDriverPrintRegistry() {
  for (const std::string &name : mutationRegistry())
    llvm::outs() << name << "\n";
}

int mutationDriverRunMutate(int argc, char **argv, llvm::StringRef toolName,
                            MutateEntry entry, const MutateOptions &options) {
  gToolName = toolName;
  gEntry = entry;
  gOptions = options;
  return llvm::runFuzzerOnInputs(argc, argv, testOneMutate);
}

} // namespace mlir::mutator
