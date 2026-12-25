//===- MutationRegistry.h - Process-wide mutation registry -------------*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Ownership contract for the mutator's process-wide state:
//
// - One MLIRContext per process, built by mutationContext() on first use.
//   It lives until process exit and is never destructed, so its address is
//   stable for the lifetime of the process. It must not be called during
//   the static initialization of other globals.
// - Multithreading is disabled on it. mutate() and everything in this
//   header are not safe for concurrent use; callers must serialize.
// - mutationContext() returns a non-const reference because MLIR building
//   and parsing APIs require one; do not treat mutability as permission to
//   reconfigure the shared context.
// - One MutationStatsCollector per process via mutationStatsCollector();
//   every mutate() call feeds its counters.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATIONPOOL_H
#define MUTATOR_MUTATIONPOOL_H

#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Pass/Pass.h"

#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mlir::mutator {

MLIRContext &mutationContext();

const std::vector<std::string> &mutationRegistry();

/// Aggregated mutation strategy counters over every mutate() call made by
/// this process. Zero unless the build compiles LLVM statistics in.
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

} // namespace mlir::mutator

#endif // MUTATOR_MUTATIONPOOL_H
