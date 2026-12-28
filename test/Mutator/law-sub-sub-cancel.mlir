// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %inner = arith.subi %a, %b : i32
    %0 = arith.subi %a, %inner : i32
    return %0 : i32
  }
}

// sub-sub-cancel: subi(a, subi(a, b)) rewrites to b; the inner subi
// stays printed.
// CHECK-LABEL: func.func @f
// CHECK: arith.subi
// CHECK: return %c9
