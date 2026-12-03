//===- mutator-opt.cpp ------------------------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Seed/SeedDialect.h"
#include "Mutator/Mutate.h"
#include "Mutator/MutationPool.h"
#include "Strategies/Passes.h"

#include "mlir/Dialect/Arith/IR/ArithDialect.h"
#include "mlir/Dialect/Func/IR/FuncDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllPasses.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"

static llvm::cl::opt<bool>
    MutateMode("mutate",
               llvm::cl::desc("Run the mutation adapter over the input files"),
               llvm::cl::init(false));

static llvm::cl::opt<bool> PrintSignaturePool(
    "print-mutation-pool",
    llvm::cl::desc("Print the mutation pool, one operation name per line"),
    llvm::cl::init(false));

static llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed for the mutation transform (per input file)"),
    llvm::cl::init(0));

// the output must parse under the consumer's registry.
static int testOneMutate(const uint8_t *Data, size_t Size) {
  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  auto out = mlir::mutator::mutate(str, MutationRngSeed);
  if (mlir::failed(out)) {
    llvm::errs() << "mutator-opt: input does not parse as MLIR\n";
    return 1;
  }

  mlir::DialectRegistry registry;
  mlir::registerAllDialects(registry);
  mlir::MLIRContext context(registry);
  context.disableMultithreading();
  context.getDiagEngine().registerHandler([](mlir::Diagnostic &) {});
  auto module = mlir::parseSourceString<mlir::ModuleOp>(
      *out, mlir::ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module) {
    llvm::errs() << "mutator-opt: mutated output does not parse\n";
    return 1;
  }

  llvm::outs() << *out;
  return 0;
}

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  mlir::registerAllPasses();
  mlir::mutator::registerMutatorBitflipPass();
  mlir::mutator::registerMutatorSameSigSwapPass();

  mlir::DialectRegistry registry;
  registry.insert<mlir::mutator::SeedDialect, mlir::arith::ArithDialect,
                  mlir::func::FuncDialect>();

  auto [inputFilename, outputFilename] = mlir::registerAndParseCLIOptions(
      argc, argv, "MLIR mutator driver\n", registry);

  if (PrintSignaturePool) {
    for (const std::string &name : mlir::mutator::mutationPool())
      llvm::outs() << name << "\n";
    return 0;
  }

  if (MutateMode)
    return llvm::runFuzzerOnInputs(argc, argv, testOneMutate);

  auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code ec = buffer.getError()) {
    llvm::errs() << "mutator-opt: cannot open " << inputFilename << ": "
                 << ec.message() << "\n";
    return 1;
  }
  return mlir::asMainReturnCode(
      mlir::MlirOptMain(llvm::outs(), std::move(*buffer), registry,
                        mlir::MlirOptMainConfig::createFromCLOptions()));
}
