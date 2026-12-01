//===- Mutate.cpp - Mutator adapter core ----------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Tools/Mutator/Mutate.h"

#include "Dialect/Seed/SeedOps.h"
#include "Transforms/Passes.h"

#include "mlir/IR/Block.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/InitAllDialects.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/Hashing.h"
#include "llvm/Support/raw_ostream.h"

using namespace mlir;

llvm::FailureOr<std::string> mlir::mutator::mutate(llvm::StringRef input,
                                                   unsigned mutationRngSeed) {
  (void)mutationRngSeed; // consumed by the transform pass in a later step.
  DialectRegistry registry;
  registerAllDialects(registry);
  // Register seed dialect for mutate
  registry.insert<mutator::SeedDialect>();
  MLIRContext context(registry);
  context.disableMultithreading();
  context.getDiagEngine().registerHandler([](Diagnostic &) {});
  // Load eagerly: EntryType::get() below bypasses the parser's lazy dialect loading.
  context.getOrLoadDialect<mutator::SeedDialect>();

  auto module = mlir::parseSourceString<mlir::ModuleOp>(
      input, ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module)
    return mlir::failure();

  OpBuilder builder(&context);
  auto entry = mutator::ModuleOp::create(
      builder, module->getLoc(), mutator::EntryType::get(&context),
      builder.getI64IntegerAttr(static_cast<int64_t>(llvm::hash_value(input))));
  Block &body = entry.getBody().emplaceBlock();
  OpBuilder::atBlockEnd(&body).clone(*module->getOperation());

  // Transform passes over the inner module; mutationRngSeed drives the
  // per-call RNG.
  mlir::PassManager pm(&context, "builtin.module");
  MutatorBitflipPassOptions options;
  options.rngSeed = mutationRngSeed;
  pm.addPass(createMutatorBitflipPass(options));
  (void)pm.run(&body.front());

  std::string out;
  llvm::raw_string_ostream os(out);
  body.front().print(os);
  return out;
}
