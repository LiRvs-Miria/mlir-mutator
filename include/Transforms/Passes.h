//===- Passes.h - Mutation transform pass declarations --------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_TRANSFORMS_PASSES_H
#define MUTATOR_TRANSFORMS_PASSES_H

#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/Pass.h"

namespace mlir::mutator {

#define GEN_PASS_DECL_MUTATORBITFLIPPASS
#define GEN_PASS_DECL_MUTATORSAMESIGSWAPPASS
#include "Transforms/Passes.h.inc"

} // namespace mlir::mutator

#endif // MUTATOR_TRANSFORMS_PASSES_H
