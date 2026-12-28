//===- StrategyTypes.cpp - Strategy dialect types -------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Strategy/StrategyTypes.h"

#include "Dialect/Strategy/StrategyDialect.h"
#include "mlir/IR/DialectImplementation.h"

using namespace mlir;
using namespace mlir::mutator;

#define GET_TYPEDEF_CLASSES
#include "Dialect/Strategy/StrategyOpsTypes.cpp.inc"
