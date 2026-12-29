//===- mutator-ebpf-opt.cpp - eBPF target CLI
//---------------------------------===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/BPF/BPFDialect.h"

#include "mlir/IR/DialectRegistry.h"
#include "mlir/Tools/mlir-opt/MlirOptMain.h"

#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  mlir::DialectRegistry registry;
  registry.insert<mlir::mutator::bpf::BPFDialect>();

  auto helpHeader =
      mlir::registerCLIOptions("mutator-ebpf-opt driver\n", registry);
  auto [inputFilename, outputFilename] =
      mlir::parseCLIOptions(argc, argv, helpHeader);

  auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code ec = buffer.getError()) {
    llvm::errs() << "mutator-ebpf-opt: cannot open " << inputFilename << ": "
                 << ec.message() << "\n";
    return 1;
  }
  return mlir::asMainReturnCode(
      mlir::MlirOptMain(llvm::outs(), std::move(*buffer), registry,
                        mlir::MlirOptMainConfig::createFromCLOptions()));
}
