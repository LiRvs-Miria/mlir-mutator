//===- Bitflip.cpp - Bitflip-attr mutation pass ---------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#include "Transforms/Bitflip.h"

#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallVector.h"

#include <random>
#include <utility>

mlir::mutator::BitflipPass::BitflipPass(MutatorBitflipPassOptions options) {
  rngSeed = options.rngSeed;
  rng.seed(rngSeed);
}

void mlir::mutator::BitflipPass::runOnOperation() {
  rng.seed(rngSeed);

  ModuleOp root = getOperation();
  Operation *rootOp = root.getOperation();

  llvm::SmallVector<std::pair<Operation *, NamedAttribute>> pool;
  root->walk([&](Operation *op) {
    if (op == rootOp)
      return WalkResult::advance();
    if (op->getNumRegions() != 0)
      return WalkResult::advance();
    for (NamedAttribute attr : op->getAttrs())
      if (isa<IntegerAttr>(attr.getValue()))
        pool.push_back({op, attr});
    return WalkResult::advance();
  });

  if (pool.empty())
    return;
  auto [op, namedAttr] = pool[std::uniform_int_distribution<size_t>(
      0, pool.size() - 1)(rng)];
  auto attr = cast<IntegerAttr>(namedAttr.getValue());
  APInt value = attr.getValue();
  unsigned bit = std::uniform_int_distribution<unsigned>(
      0, value.getBitWidth() - 1)(rng);
  op->setAttr(namedAttr.getName(),
              IntegerAttr::get(attr.getType(),
                               value ^ APInt::getOneBitSet(value.getBitWidth(), bit)));
}
