//===- MutationRegistry.cpp - Process-wide mutation registry -----------*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationRegistry.h"
#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Strategy/StrategyDialect.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OperationSupport.h"
#include "mlir/InitAllDialects.h"

#include "llvm/ADT/Statistic.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mlir::mutator {

MLIRContext &mutationContext() {
  // Intentionally leaked; dialects are loaded lazily.
  static MLIRContext *context = [] {
    llvm::EnableStatistics(/*DoPrintOnExit=*/false);
    DialectRegistry registry;
    registerAllDialects(registry);
    registry.insert<MutateDialect>();
    registry.insert<StrategyDialect>();
    auto *ctx = new MLIRContext(registry);
    ctx->disableMultithreading();
    return ctx;
  }();
  return *context;
}

const std::vector<std::string> &mutationRegistry() {
  // Process-wide static data: built once on first use, never modified.
  // Sorted because the registry iteration order varies between processes.
  static const std::vector<std::string> pool = [] {
    MLIRContext &context = mutationContext();
    // getRegisteredOperations() only lists ops of already loaded dialects.
    context.loadAllAvailableDialects();

    std::vector<std::string> names;
    for (const RegisteredOperationName &name :
         context.getRegisteredOperations())
      if (name.hasTrait<OpTrait::ZeroRegions>() &&
          !name.hasTrait<OpTrait::IsTerminator>())
        names.push_back(name.getStringRef().str());
    std::sort(names.begin(), names.end());
    return names;
  }();
  return pool;
}

void MutationStatsCollector::recordPass(Pass &pass) {
#if LLVM_ENABLE_STATS
  for (Pass::Statistic *stat : pass.getStatistics()) {
    const std::uint64_t value = stat->getValue();
    if (StringRef(stat->getName()) == "num-attempts")
      attempts_ += value;
    else if (StringRef(stat->getName()) == "num-hits")
      hits_ += value;
    else if (StringRef(stat->getName()) == "num-restores")
      restores_ += value;
  }
#endif // NoopStatistic has no getName(); non-stats builds count zeros.
}

MutationStats MutationStatsCollector::snapshot() const {
  return {attempts_, hits_, restores_};
}

raw_ostream &operator<<(raw_ostream &os, const MutationStats &stats) {
  os << "===" << std::string(73, '-') << "===\n"
     << "                       ... Mutation Statistics ...\n"
     << "===" << std::string(73, '-') << "===\n\n"
     << llvm::format("%5llu attempts  - Number of mutation attempts\n",
                     (unsigned long long)stats.attempts)
     << llvm::format("%5llu hits      - Number of successful mutations\n",
                     (unsigned long long)stats.hits)
     << llvm::format("%5llu restores  - Number of mutations restored\n",
                     (unsigned long long)stats.restores)
     << "\n  hit-rate: "
     << llvm::format("%.2f%%", stats.attempts == 0
                                   ? 0.0
                                   : 100.0 * stats.hits / stats.attempts)
     << " (" << stats.hits << "/" << stats.attempts << ")\n";
  return os;
}

MutationStatsCollector &mutationStatsCollector() {
  static MutationStatsCollector c; // function-local: no TU-scope static ctor
  return c;
}

} // namespace mlir::mutator
