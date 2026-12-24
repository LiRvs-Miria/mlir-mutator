// RUN: mutator-opt --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %s = arith.addi %a, %b : i32
    %0 = arith.subi %s, %a : i32
    return %0 : i32
  }
}

// sub-add-cancel-r: subi(addi(a, b), a) rewrites to b.
// CHECK-LABEL: func.func @f
// CHECK: arith.addi
// CHECK-NOT: arith.subi
// CHECK: return %c9
