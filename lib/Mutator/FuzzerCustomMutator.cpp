//===- FuzzerCustomMutator.cpp - LLVMFuzzerCustomMutator adapter ----------===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Dialect/Seed/SeedOps.h"

#include "mlir/IR/Block.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/DialectRegistry.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/InitAllDialects.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/Hashing.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <cstring>
#include <cstddef>
#include <cstdint>
#include <string>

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
  // Register seed dialect for mutate
  registry.insert<mutator::SeedDialect>();

  MLIRContext context(registry);
  context.disableMultithreading();
  context.getDiagEngine().registerHandler([](Diagnostic &) {});
  // Load eagerly: EntryType::get() below bypasses the parser's lazy dialect loading.
  context.getOrLoadDialect<mutator::SeedDialect>();

  auto module = parseSourceString<ModuleOp>(
      str, ParserConfig(&context, /*verifyAfterParse=*/false));
  if (!module)
    return 0;

  OpBuilder builder(&context);
  auto entry = mutator::ModuleOp::create(
    builder, module->getLoc(), mutator::EntryType::get(&context),
    builder.getI64IntegerAttr(static_cast<int64_t>(llvm::hash_value(str))));
  Block &body = entry.getBody().emplaceBlock();
  OpBuilder::atBlockEnd(&body).clone(*module->getOperation());

  std::string out;
  llvm::raw_string_ostream os(out);
  body.front().print(os);

  if (MaxSize < out.size())
    return Size;
  memcpy(Data, out.data(), out.size());
  return out.size();
}
