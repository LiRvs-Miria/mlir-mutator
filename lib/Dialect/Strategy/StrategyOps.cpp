//===- StrategyOps.cpp - Strategy dialect ops ------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyOps.h"

using namespace mlir;
using namespace mlir::mutator;

#define GET_OP_CLASSES
#include "Dialect/Strategy/StrategyOps.cpp.inc"

namespace mlir::mutator {

//===----------------------------------------------------------------------===//
// Memory effects: reads and writes on the handles, an unassociated write
// for the payload (after the transform dialect).
//===----------------------------------------------------------------------===//

void BitflipOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
  effects.emplace_back(MemoryEffects::Write::get());
}

void GetAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Write::get(),
                       getOperation()->getResult(0));
}

void ChangeAttributeOp::getEffects(
    llvm::SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(), &getOpMutable());
  effects.emplace_back(MemoryEffects::Read::get(), &getAttrMutable());
  effects.emplace_back(MemoryEffects::Write::get());
}

} // namespace mlir::mutator
