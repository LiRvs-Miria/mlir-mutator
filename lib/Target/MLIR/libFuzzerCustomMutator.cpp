//===- libFuzzerCustomMutator.cpp - libFuzzer entry ---------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationRegistry.h"
#include "Mutator/RunMutation.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/DialectRegistry.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

#if LLVM_ENABLE_STATS
static llvm::cl::opt<bool> MutatorStats(
    "mutator-stats",
    llvm::cl::desc("print aggregated mutation statistics at process exit"),
    llvm::cl::init(false));
#endif

using namespace mlir;

extern "C" std::size_t LLVMFuzzerCustomMutator(std::uint8_t *Data,
                                               std::size_t Size,
                                               std::size_t MaxSize,
                                               unsigned mutationRngSeed) {
#if LLVM_ENABLE_STATS
  // Register the statistics printer for per-process exit dumps
  static const bool statsPrinterRegistered = [] {
    atexit(+[] {
      if (MutatorStats)
        llvm::errs() << mlir::mutator::mutationStatsCollector().snapshot();
    });
    return true;
  }();
  (void)statsPrinterRegistered;
#endif

  // Nothing to mutate
  if (Size == 0)
    return 0;

  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  // Bytecode is not supported yet.
  if (str.starts_with("ML\xefR"))
    return 0;

  mutator::MutateOptions options;
  options.rngSeed = mutationRngSeed;
  auto out = mutator::runMutation<::mlir::ModuleOp>(
      str, options,
      [](mlir::OpPassManager &pm, const mutator::MutateOptions &) {
        mutator::buildMutationPipeline(pm, mutator::MutationPipelineOptions{});
      });
  if (failed(out))
    return 0;
  if (MaxSize < out->size())
    return Size;
  memcpy(Data, out->data(), out->size());
  return out->size();
}
