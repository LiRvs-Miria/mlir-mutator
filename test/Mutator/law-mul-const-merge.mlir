// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %c3 = arith.constant 3 : i32
    %c5 = arith.constant 5 : i32
    %inner = arith.muli %x, %c3 : i32
    %0 = arith.muli %inner, %c5 : i32
    return %0 : i32
  }
}

// mul-const-merge: muli(muli(x, 3), 5) rewrites to muli(x, 15); the
// inner muli and its constant stay printed.
// CHECK-LABEL: func.func @f
// CHECK: arith.constant 15 : i32
// CHECK: arith.muli %c7_i32, %c15_i32 : i32
// CHECK: return
