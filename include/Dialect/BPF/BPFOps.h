//===- BPFOps.h - BPF dialect ops -----------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_BPFOPS_H
#define MUTATOR_BPFOPS_H

#include "mlir/IR/OpDefinition.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#include "Dialect/BPF/BPFDialect.h"

namespace mlir::mutator::bpf {

::mlir::LogicalResult verifyBPFInst(::mlir::Operation *op);
::mlir::LogicalResult verifyBPFFallthrough(::mlir::Operation *op);
::mlir::LogicalResult verifyBPFMinCpu(::mlir::Operation *op, unsigned minCpu);

} // namespace mlir::mutator::bpf

namespace mlir::OpTrait {

/// This class verifies that an instruction is nested in bpf.func and that
/// its register fields fit the 4-bit encoding field.
template <typename ConcreteType>
class BPFInstTrait : public TraitBase<ConcreteType, BPFInstTrait> {
public:
  static ::mlir::LogicalResult verifyTrait(::mlir::Operation *op) {
    return ::mlir::mutator::bpf::verifyBPFInst(op);
  }
};

/// This class verifies that a conditional jump's fallthrough is the
/// lexically next block.
template <typename ConcreteType>
class BPFFallthroughTrait
    : public TraitBase<ConcreteType, BPFFallthroughTrait> {
public:
  static ::mlir::LogicalResult verifyTrait(::mlir::Operation *op) {
    return ::mlir::mutator::bpf::verifyBPFFallthrough(op);
  }
};

/// This class verifies that the enclosing module's cpu attribute admits the
/// instruction on cpu v2.
template <typename ConcreteType>
class BPFMinCpuV2Trait : public TraitBase<ConcreteType, BPFMinCpuV2Trait> {
public:
  static ::mlir::LogicalResult verifyTrait(::mlir::Operation *op) {
    return ::mlir::mutator::bpf::verifyBPFMinCpu(op, 2);
  }
};

/// This class verifies that the enclosing module's cpu attribute admits the
/// instruction on cpu v3.
template <typename ConcreteType>
class BPFMinCpuV3Trait : public TraitBase<ConcreteType, BPFMinCpuV3Trait> {
public:
  static ::mlir::LogicalResult verifyTrait(::mlir::Operation *op) {
    return ::mlir::mutator::bpf::verifyBPFMinCpu(op, 3);
  }
};

} // namespace mlir::OpTrait

#define GET_OP_CLASSES
#include "Dialect/BPF/BPFOps.h.inc"

#endif // MUTATOR_BPFOPS_H
