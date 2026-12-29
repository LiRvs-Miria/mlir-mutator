// RUN: mutator-mlir-opt --print-mutation-registry 2>&1 | FileCheck %s

// CHECK: arith.addi
// CHECK: arith.andi
// CHECK: arith.constant
// CHECK-NOT: func.func
// CHECK-NOT: scf.for
// CHECK-NOT: mutate.entry
