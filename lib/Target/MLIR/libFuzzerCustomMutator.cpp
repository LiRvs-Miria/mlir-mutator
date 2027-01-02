//===- libFuzzerCustomMutator.cpp - libFuzzer entry -----------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationRegistry.h"
#include "Mutator/RunMutation.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/DialectRegistry.h"
#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Compiler.h"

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

extern "C" LLVM_ATTRIBUTE_USED std::size_t
LLVMFuzzerCustomMutator(std::uint8_t *Data, std::size_t Size,
                        std::size_t MaxSize, unsigned mutationRngSeed) {
#if LLVM_ENABLE_STATS
  // Register the statistics printer once, to dump stats when the process exits.
  // Initialize errs() and the collector first so their lifetimes outlast the
  // atexit handler under reverse-order static destruction.
  static const bool statsPrinterRegistered = [] {
    (void)llvm::errs();
    (void)mlir::mutator::mutationStatsCollector();
    atexit(+[] {
      if (MutatorStats)
        llvm::errs() << mlir::mutator::mutationStatsCollector().snapshot();
    });
    return true;
  }();
  (void)statsPrinterRegistered;
#endif

  // Skip empty inputs.
  if (Size == 0)
    return 0;

  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  // Skip bytecode inputs; not supported yet.
  if (str.starts_with("ML\xefR"))
    return 0;

  mutator::MutationPipelineOptions options;
  options.rngSeed = mutationRngSeed;
  // Expected rejections in fuzzing: silence diagnostics only for this call.
  mlir::ScopedDiagnosticHandler silence(
      &mutator::mutationContext(),
      [](mlir::Diagnostic &) { return mlir::success(); });
  bool changed = false;
  auto out = mutator::runMutation(
      str, options,
      [](mlir::PassManager &pm,
         const mutator::MutationPipelineOptions &options) {
        mutator::buildMutationPipeline(pm, options);
      },
      &changed);
  // Unchanged payload is an empty mutation result: reject without writing.
  if (failed(out) || !changed)
    return 0;
  if (MaxSize < out->size())
    return Size;
  memcpy(Data, out->data(), out->size());
  return out->size();
}
