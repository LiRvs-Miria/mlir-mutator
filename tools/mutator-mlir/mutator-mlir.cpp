//===- mutator-mlir.cpp - MLIR target CLI ---------------------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Strategy/StrategyDialect.h"
#include "Mutator/Mutate.h"
#include "Mutator/MutationDriverMain.h"
#include "Mutator/MutationRegistry.h"
#include "Passes/Passes.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  // mutate() builds passes directly; these registrations serve the CLI names.
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorSameSigSwapPass();
  mlir::mutator::registerMutatorArithLawWalkPass();
  mlir::mutator::registerMutateImplementPass();
  mlir::mutator::registerStrategyBitflipConvertPass();
  mlir::mutator::registerStrategyBitflipPass();

  // Driver registry for parsing inputs and -p pipelines.
  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  registry.insert<mlir::mutator::MutateDialect>();
  registry.insert<mlir::mutator::StrategyDialect>();

  // Driver-owned options must register before command-line parsing.
  mlir::mutator::enableStatsPrinting(mlir::mutator::mutatorDriverOptions());

  auto helpHeader = mlir::registerCLIOptions("MLIR mutator driver\n", registry);
  // Keep --help focused on the driver's own options. Unrelated LLVM/MLIR
  // options stay registered and functional; they are hidden from the listing.
  llvm::cl::HideUnrelatedOptions(mlir::mutator::mutatorDriverOptions());
  auto [inputFilename, outputFilename] =
      mlir::parseCLIOptions(argc, argv, helpHeader);

  if (mlir::mutator::mutationDriverPrintRegistry())
    return 0;

  if (auto code = mlir::mutator::mutationDriverRunMutate(
          argc, argv, "mutator-mlir", mlir::mutator::mutate))
    return *code;

  auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code ec = buffer.getError()) {
    llvm::errs() << "mutator-mlir: cannot open " << inputFilename << ": "
                 << ec.message() << "\n";
    return 1;
  }
  return mlir::asMainReturnCode(
      mlir::MlirOptMain(llvm::outs(), std::move(*buffer), registry,
                        mlir::MlirOptMainConfig::createFromCLOptions()));
}
