//===- MutationPool.cpp - Process-wide mutation pool -----------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Mutator/MutationPool.h"
#include "Dialect/Seed/SeedDialect.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OperationSupport.h"
#include "mlir/InitAllDialects.h"

#include "llvm/ADT/Statistic.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace mlir::mutator {

MLIRContext &mutationContext() {
  static std::unique_ptr<MLIRContext> context = [] {
    llvm::EnableStatistics(/*DoPrintOnExit=*/false);
    DialectRegistry registry;
    registerAllDialects(registry);
    registry.insert<SeedDialect>();
    auto ctx = std::make_unique<MLIRContext>(registry);
    ctx->disableMultithreading();
    ctx->getDiagEngine().registerHandler([](Diagnostic &) {});
    ctx->loadAllAvailableDialects();
    return ctx;
  }();
  return *context;
}

const std::vector<std::string> &mutationPool() {
  // Process-wide static data: built once on first use, never modified.
  // Sorted because the registry iteration order varies between processes.
  static const std::vector<std::string> pool = [] {
    MLIRContext &context = mutationContext();

    std::vector<std::string> names;
    for (const RegisteredOperationName &name :
         context.getRegisteredOperations())
      if (name.hasTrait<OpTrait::ZeroRegions>())
        names.push_back(name.getStringRef().str());
    std::sort(names.begin(), names.end());
    return names;
  }();
  return pool;
}

} // namespace mlir::mutator
