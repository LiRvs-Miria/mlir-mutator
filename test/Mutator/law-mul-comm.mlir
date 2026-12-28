// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 7 : i32
    %b = arith.constant 3 : i32
    %0 = arith.muli %a, %b : i32
    return %0 : i32
  }
}

// muli(a, b) -> muli(b, a)
// CHECK-LABEL: func.func @f
// CHECK: arith.muli %c3_i32, %c7_i32 : i32
// CHECK: return
