// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=2})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %z = arith.constant 0 : i32
    %0 = arith.muli %x, %z : i32
    return %0 : i32
  }
}

// mul-zero: muli(x, c=0) rewrites to a fresh constant 0; the operand
// zero constant stays printed (no canonicalizer runs in the mutator).
// CHECK-LABEL: func.func @f
// CHECK: arith.constant 7 : i32
// CHECK: arith.constant 0 : i32
// CHECK-NOT: arith.muli
// CHECK: return
