// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %one = arith.constant 1 : i32
    %0 = arith.muli %x, %one : i32
    return %0 : i32
  }
}

// mul-one: muli(x, c=1) rewrites to x.
// CHECK-LABEL: func.func @f
// CHECK: arith.constant 7 : i32
// CHECK: arith.constant 1 : i32
// CHECK-NOT: arith.muli
// CHECK: return
