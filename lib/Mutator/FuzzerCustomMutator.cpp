//===- FuzzerCustomMutator.cpp - LLVMFuzzerCustomMutator adapter ----------===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/InitAllDialects.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/StringRef.h"

#include <cstddef>
#include <cstdint>

using namespace mlir;

extern "C" std::size_t LLVMFuzzerCustomMutator(std::uint8_t *Data,
                                               std::size_t Size,
                                               std::size_t MaxSize,
                                               unsigned Seed) {
  // Nothing to mutate.
  if (Size == 0)
    return 0;

  llvm::StringRef str(reinterpret_cast<const char *>(Data), Size);
  // Bytecode is not supported yet.
  if (str.starts_with("ML\xefR"))
    return 0;

  DialectRegistry registry;
  registerAllDialects(registry);
  MLIRContext context(registry);
  context.disableMultithreading();
  context.getDiagEngine().registerHandler([](Diagnostic &) {});

  auto module = parseSourceString<ModuleOp>(
      str, ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module)
    return 0;

  // Identity for now; to be filled in by later development.
  (void)MaxSize;
  (void)Seed;
  return Size;
}
