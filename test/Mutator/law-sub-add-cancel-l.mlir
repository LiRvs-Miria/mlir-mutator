// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %s = arith.addi %a, %b : i32
    %0 = arith.subi %s, %b : i32
    return %0 : i32
  }
}

// sub-add-cancel-l: subi(addi(a, b), b) rewrites to a; the inner addi
// stays printed.
// CHECK-LABEL: func.func @f
// CHECK: arith.addi
// CHECK-NOT: arith.subi
// CHECK: return %c5
