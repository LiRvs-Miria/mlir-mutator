// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f(%arg0: i32) -> i32 {
    %0 = arith.subi %arg0, %arg0 : i32
    return %0 : i32
  }
}

// sub-self: same-Value operands rewrite to a fresh constant 0.
// CHECK-LABEL: func.func @f
// CHECK-NOT: arith.subi
// CHECK: arith.constant 0 : i32
// CHECK: return
