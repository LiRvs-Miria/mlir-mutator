//===- Passes.h - Mutate pipeline pass declarations -----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATE_PASSES_H
#define MUTATOR_MUTATE_PASSES_H

#include "Dialect/Mutate/MutateOps.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/Pass.h"

namespace mlir::mutator {

enum class SchedulingStrategy {
  Bitflip,
  ArithLawWalk,
};

#define GEN_PASS_DECL_MUTATEIMPLEMENTPASS
#define GEN_PASS_DECL_MUTATERECIPECONVERTPASS
#define GEN_PASS_DECL_STRATEGYBITFLIPCONVERTPASS
#define GEN_PASS_DECL_MUTATEEXECUTEPLANPASS
#define GEN_PASS_DECL_SAMESIGSWAPCONVERTPASS
#define GEN_PASS_DECL_ARITHLAWWALKCONVERTPASS
#define GEN_PASS_DECL_MUTATEBUILDPLANPASS
#define GEN_PASS_DECL_MUTATEEXTRACTRESULTPASS
#include "Passes/Passes.h.inc"

#define GEN_PASS_REGISTRATION
#include "Passes/Passes.h.inc"

} // namespace mlir::mutator

#endif // MUTATOR_MUTATE_PASSES_H
