//===- mutator-mlir-fuzzer.cpp - Plan IR test shell ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Strategy/StrategyDialect.h"
#include "Mutator/MutationRegistry.h"
#include "Passes/Passes.h"
#include "Passes/Pipelines.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorPipelines();

  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  registry.insert<mlir::mutator::MutateDialect>();
  registry.insert<mlir::mutator::StrategyDialect>();

  auto helpHeader = mlir::registerCLIOptions("mutator-mlir-fuzzer\n", registry);
  auto [inputFilename, outputFilename] =
      mlir::parseCLIOptions(argc, argv, helpHeader);

  auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code ec = buffer.getError()) {
    llvm::errs() << "mutator-mlir-fuzzer: cannot open " << inputFilename << ": "
                 << ec.message() << "\n";
    return 1;
  }
  return mlir::asMainReturnCode(
      mlir::MlirOptMain(llvm::outs(), std::move(*buffer), registry,
                        mlir::MlirOptMainConfig::createFromCLOptions()));
}
