//===- FuzzerCustomMutator.cpp - LLVMFuzzerCustomMutator adapter ----------===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Tools/Mutator/Mutate.h"

#include "llvm/ADT/StringRef.h"

#include <cstring>
#include <cstddef>
#include <cstdint>

using namespace mlir;

extern "C" std::size_t LLVMFuzzerCustomMutator(std::uint8_t *Data,
                                               std::size_t Size,
                                               std::size_t MaxSize,
                                               unsigned mutationRngSeed) {
  // Nothing to mutate
  if (Size == 0)
    return 0;

  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  // Bytecode is not supported yet.
  if (str.starts_with("ML\xefR"))
    return 0;

  auto out = mutator::mutate(str, mutationRngSeed);
  if (failed(out))
    return 0;
  if (MaxSize < out->size())
    return Size;
  memcpy(Data, out->data(), out->size());
  return out->size();
}
