//===- BPFDialect.cpp - BPF dialect ---------------------------*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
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
