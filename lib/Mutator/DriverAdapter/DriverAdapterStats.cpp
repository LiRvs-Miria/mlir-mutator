//===- DriverAdapterStats.cpp - CLI driver statistics wiring --*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Mutator/DriverAdapter/DriverAdapterStats.h"

#include "Mutator/MutationRegistry.h"

#include "llvm/ADT/Statistic.h"

namespace mlir::mutator::driver_adapter {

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

} // namespace mlir::mutator::driver_adapter
