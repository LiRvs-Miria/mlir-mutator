//===- ArithLaws.h - Arith law-walk pattern set -----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_PASSES_ARITHLAWS_H
#define MUTATOR_PASSES_ARITHLAWS_H

#include <memory>
#include <random>

namespace mlir {
class MLIRContext;
class Operation;
class RewritePattern;
} // namespace mlir

namespace mlir::mutator {

/// Set of named arith law rewrite patterns for single-step seeded law walks.
/// Debug names carry the law labels traced in `strategy.get_law`'s `chosen`.
class ArithLawTable {
public:
  explicit ArithLawTable(MLIRContext *ctx);
  ~ArithLawTable();

  ArithLawTable(const ArithLawTable &) = delete;
  ArithLawTable &operator=(const ArithLawTable &) = delete;

  /// Draws a uniformly random op under `root` among those currently matching
  /// at least one law, then one of its matching laws uniformly. Returns the
  /// chosen law pattern and sets `target`, or returns nullptr and sets `target`
  /// to null when the feasible pool is empty.
  const RewritePattern *draw(Operation *root, std::mt19937 &rng,
                             Operation *&target) const;

  /// Returns true when applying `law` to `target` rewrites it.
  static bool apply(Operation *target, const RewritePattern *law);

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
};

} // namespace mlir::mutator

#endif // MUTATOR_PASSES_ARITHLAWS_H
