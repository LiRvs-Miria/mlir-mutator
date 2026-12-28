// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %z = arith.constant 0 : i32
    %0 = arith.subi %x, %z : i32
    return %0 : i32
  }
}

// sub-zero: subi(x, c=0) rewrites to x.
// CHECK-LABEL: func.func @f
// CHECK: arith.constant 7 : i32
// CHECK: arith.constant 0 : i32
// CHECK-NOT: arith.subi
// CHECK: return
