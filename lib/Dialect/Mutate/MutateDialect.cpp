//===- MutateDialect.cpp - Mutate dialect --------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateDialect.h"
#include "Dialect/Mutate/MutateOps.h"
#include "Dialect/Mutate/MutateTypes.h"

using namespace mlir;
using namespace mlir::mutator;

#include "Dialect/Mutate/MutateOpsDialect.cpp.inc"
