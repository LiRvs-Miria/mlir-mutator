//===- BPFDialect.cpp - BPF dialect ---------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/BPF/BPFDialect.h"

#include "Dialect/BPF/BPFOps.h"

using namespace mlir;
using namespace mlir::mutator::bpf;

#include "Dialect/BPF/BPFOpsDialect.cpp.inc"

//===----------------------------------------------------------------------===//
// BPF dialect.
//===----------------------------------------------------------------------===//

void BPFDialect::initialize() {
  addOperations<
#define GET_OP_LIST
#include "Dialect/BPF/BPFOps.cpp.inc"
      >();
}
