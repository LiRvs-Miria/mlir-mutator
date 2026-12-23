//===- Mutate.cpp - Mutator adapter core ----------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Mutator/Mutate.h"
#include "Dialect/Seed/SeedOps.h"
#include "Mutator/MutationRegistry.h"
#include "Strategies/Pipelines.h"

#include "mlir/IR/Block.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassInstrumentation.h"
#include "mlir/Pass/PassManager.h"

#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SHA1.h"
#include "llvm/Support/raw_ostream.h"

using namespace mlir;

namespace {

class MutationStatsInstrumentation : public mlir::PassInstrumentation {
public:
  void runAfterPass(mlir::Pass *pass, mlir::Operation *) override {
    mutator::mutationStatsCollector().recordPass(*pass);
  }
  void runAfterPassFailed(mlir::Pass *pass, mlir::Operation *op) override {
    runAfterPass(pass, op);
  }
};

} // namespace

llvm::FailureOr<std::string>
mlir::mutator::mutate(llvm::StringRef input, const MutateOptions &options) {
  MLIRContext &context = mutator::mutationContext();

  // Gate parsing on verification so in-tree and hook paths agree: every module
  // handed to the mutation passes is already semantically valid.
  ParserConfig parserConfig(&context, /*verifyAfterParse=*/true);
  auto module = mlir::parseSourceString<mlir::ModuleOp>(input, parserConfig);
  if (!module)
    return mlir::failure();

  llvm::SHA1 sha;
  sha.update(input);
  std::string hash = llvm::toHex(sha.final());
  OpBuilder builder(&context);

  OwningOpRef<ModuleOp> entry = mutator::ModuleOp::create(
      builder, module->getLoc(), mutator::EntryType::get(&context),
      builder.getStringAttr(hash));
  Block &body = entry->getBody().emplaceBlock();
  OpBuilder::atBlockEnd(&body).clone(*module->getOperation());

  // Transform passes over the inner module; mutationRngSeed drives the
  // per-call RNG.
  mlir::PassManager pm(&context, "builtin.module");
  pm.addInstrumentation(std::make_unique<MutationStatsInstrumentation>());
  mlir::mutator::MutationPipelineOptions pipelineOptions;
  pipelineOptions.bitflip.rngSeed = options.rngSeed;
  pipelineOptions.bitflip.maxSteps = options.maxSteps;
  pipelineOptions.sameSigSwap.rngSeed = options.rngSeed;
  pipelineOptions.arithLawWalk.rngSeed = options.rngSeed;
  pipelineOptions.arithLawWalk.maxSteps = options.maxSteps;
  mlir::mutator::buildMutationPipeline(pm, pipelineOptions);
  if (failed(pm.run(&body.front())))
    return mlir::failure();

  std::string out;
  llvm::raw_string_ostream os(out);
  body.front().print(os);
  return out;
}
