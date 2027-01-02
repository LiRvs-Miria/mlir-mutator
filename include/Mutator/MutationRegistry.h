//===- MutationRegistry.h - Process-wide mutation registry -----*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATIONPOOL_H
#define MUTATOR_MUTATIONPOOL_H

#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Pass/Pass.h"

#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mlir {
class PassInstrumentation;
}

namespace mlir::mutator {

MLIRContext &mutationContext();

/// Sorted names of non-terminator ZeroRegions operations across registered
/// dialects (loads all available dialects on first call).
const std::vector<std::string> &mutationRegistry();

/// Aggregated mutation strategy counters over mutation runs made by this
/// process. Zero unless the build compiles LLVM statistics in.
struct MutationStats {
  std::uint64_t attempts = 0;
  std::uint64_t hits = 0;
  std::uint64_t restores = 0;
};

raw_ostream &operator<<(raw_ostream &os, const MutationStats &stats);

/// Process-wide aggregate of the strategy counters. Counters are private;
/// everything goes through recordPass/snapshot.
class MutationStatsCollector {
public:
  /// Adds the pass's strategy statistics to the aggregate.
  void recordPass(Pass &pass);

  /// Snapshot of the aggregated counters.
  MutationStats snapshot() const;

private:
  std::uint64_t attempts_ = 0;
  std::uint64_t hits_ = 0;
  std::uint64_t restores_ = 0;
};

MutationStatsCollector &mutationStatsCollector();

/// Instrumentation feeding executed passes' mutation statistics into
/// mutationStatsCollector().
std::unique_ptr<mlir::PassInstrumentation> createMutationStatsInstrumentation();

} // namespace mlir::mutator

#endif // MUTATOR_MUTATIONPOOL_H
