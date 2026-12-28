//===- MutateTypes.h - Mutate dialect types -----------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATETYPES_H
#define MUTATOR_MUTATETYPES_H

#include "mlir/IR/BuiltinTypes.h"

#define GET_TYPEDEF_CLASSES
#include "Dialect/Mutate/MutateOpsTypes.h.inc"

#endif // MUTATOR_MUTATETYPES_H
