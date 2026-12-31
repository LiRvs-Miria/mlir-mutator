//===- RunMutation.cpp - Mutation flow entry -----------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Mutator/RunMutation.h"
#include "Mutator/MutationRegistry.h"

#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassInstrumentation.h"
#include "mlir/Pass/PassManager.h"

#include "llvm/Support/raw_ostream.h"

using namespace mlir;

namespace mlir::mutator {

namespace {

class MutationStatsInstrumentation : public mlir::PassInstrumentation {
public:
  void runAfterPass(mlir::Pass *pass, mlir::Operation *) override {
    mutationStatsCollector().recordPass(*pass);
  }
  void runAfterPassFailed(mlir::Pass *pass, mlir::Operation *op) override {
    runAfterPass(pass, op);
  }
};

} // namespace

template <typename RootOpTy>
llvm::FailureOr<std::string> runMutation(llvm::StringRef input,
                                         const MutateOptions &options,
                                         BuildPipelineFn buildPipeline) {
  MLIRContext &context = mutationContext();

  // Gate parsing on verification so in-tree and hook paths agree: every root
  // handed to the mutation passes is already structurally valid.
  ParserConfig parserConfig(&context, /*verifyAfterParse=*/true);
  auto root = mlir::parseSourceString<RootOpTy>(input, parserConfig);
  if (!root)
    return mlir::failure();

  PassManager pm(&context, RootOpTy::getOperationName());
  pm.addInstrumentation(std::make_unique<MutationStatsInstrumentation>());
  buildPipeline(pm, options);
  if (failed(pm.run(root->getOperation())))
    return mlir::failure();

  std::string out;
  llvm::raw_string_ostream os(out);
  root->getOperation()->print(os);
  // Top-level printing appends a newline; keep runMutation's no-newline
  // return contract so CLI and custom-mutator outputs stay byte-identical.
  if (!out.empty() && out.back() == '\n')
    out.pop_back();
  return out;
}

// One explicit instantiation per supported input root.
template llvm::FailureOr<std::string>
runMutation<::mlir::ModuleOp>(llvm::StringRef input,
                              const MutateOptions &options,
                              BuildPipelineFn buildPipeline);

} // namespace mlir::mutator
