//===- StrategyOps.h - Strategy dialect ops -------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_STRATEGYOPS_H
#define MUTATOR_STRATEGYOPS_H

#include "mlir/IR/Dialect.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Mutate/MutateTypes.h"
#include "Dialect/Strategy/StrategyDialect.h"
#include "Dialect/Strategy/StrategyTypes.h"

#define GET_OP_CLASSES
#include "Dialect/Strategy/StrategyOps.h.inc"

#endif // MUTATOR_STRATEGYOPS_H
