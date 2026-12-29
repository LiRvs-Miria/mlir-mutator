//===- mutator-mlir-fuzzer.cpp - Custom mutator harness ---------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/FuzzMutate/FuzzerCLI.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/LibraryOptionsContext.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" std::size_t LLVMFuzzerCustomMutator(std::uint8_t *Data,
                                               std::size_t Size,
                                               std::size_t MaxSize,
                                               unsigned Seed);

namespace {

llvm::cl::opt<unsigned> MutationRngSeed(
    "mutation-rng-seed",
    llvm::cl::desc("RNG seed passed to LLVMFuzzerCustomMutator"),
    llvm::cl::init(0));

llvm::cl::opt<std::size_t> MutationMaxSize(
    "mutation-max-size",
    llvm::cl::desc("Maximum buffer size passed to LLVMFuzzerCustomMutator "
                   "(default: max(input size, 4096))"),
    llvm::cl::init(0));

bool hadError;

int testOneMutate(const std::uint8_t *Data, std::size_t Size) {
  std::size_t maxSize = MutationMaxSize;
  if (maxSize == 0)
    maxSize = std::max(Size, std::size_t(4096));
  if (maxSize < Size) {
    llvm::errs() << "mutator-mlir-fuzzer: input size " << Size
                 << " exceeds --mutation-max-size " << maxSize << "\n";
    hadError = true;
    return 1;
  }

  std::vector<std::uint8_t> buffer(maxSize);
  std::memcpy(buffer.data(), Data, Size);

  std::size_t newSize =
      LLVMFuzzerCustomMutator(buffer.data(), Size, maxSize, MutationRngSeed);
  if (newSize == 0) {
    llvm::errs() << "mutator-mlir-fuzzer: no mutation produced\n";
    hadError = true;
    return 1;
  }

  llvm::outs().write(reinterpret_cast<const char *>(buffer.data()), newSize);
  if (buffer[newSize - 1] != '\n')
    llvm::outs() << "\n";
  return 0;
}

int parseOptions(int *argc, char ***argv) {
  static llvm::cl::LibraryOptionsContext libraryOptions;
  llvm::parseFuzzerCLOpts(libraryOptions, {}, *argc, *argv);
  return 0;
}

} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  if (int status =
          llvm::runFuzzerOnInputs(argc, argv, testOneMutate, parseOptions))
    return status;
  return hadError ? 1 : 0;
}
