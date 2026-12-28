//===- MutateOps.h - Mutate dialect ops ---------------------------*- C++
//-*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATEOPS_H
#define MUTATOR_MUTATEOPS_H

#include "mlir/IR/Attributes.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/Dialect.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Mutate/MutateTypes.h"

#define GET_OP_CLASSES
#include "Dialect/Mutate/MutateOps.h.inc"

namespace mlir::mutator {

/// Element-wise dense-flip cut-off, shared by the dialect gate and the
/// flip machinery (Strategies/Bitflip).
inline constexpr int64_t kMaxElementwiseDenseElements = 4096;

} // namespace mlir::mutator

#endif // MUTATOR_MUTATEOPS_H
