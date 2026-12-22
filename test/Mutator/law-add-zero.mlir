// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %z = arith.constant 0 : i32
    %0 = arith.addi %x, %z : i32
    return %0 : i32
  }
}

// add-zero: addi(x, c=0) rewrites to x; the dead zero constant stays
// (no canonicalizer runs in the mutator).
// CHECK-LABEL: func.func @f
// CHECK: arith.constant 7 : i32
// CHECK: arith.constant 0 : i32
// CHECK-NOT: arith.addi
// CHECK: return
