//===- BPFOps.td - BPF dialect ops -------------------------*- tablegen -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef BPF_OPS
#define BPF_OPS

include "mlir/IR/OpBase.td"
include "mlir/Interfaces/SideEffectInterfaces.td"

def BPF_Dialect : Dialect {
  let name = "bpf";
  let summary = "Instruction-level representation of one eBPF program image";
  let description = [{
    One program image per module, modelled on the RFC 9669 ISA with CPU
    versions v1-v4. There is no SSA form and the kernel verifier is not
    modelled; it sits on the oracle side of the contract.
  }];
  let cppNamespace = "::mlir::mutator::bpf";
}

include "Dialect/BPF/BPFBase.td"
include "Dialect/BPF/BPFALU.td"
include "Dialect/BPF/BPFJMP.td"
include "Dialect/BPF/BPFMem.td"
include "Dialect/BPF/BPFBoundary.td"

#endif // BPF_OPS
