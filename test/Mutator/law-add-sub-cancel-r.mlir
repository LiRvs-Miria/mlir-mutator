// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %s = arith.subi %a, %b : i32
    %0 = arith.addi %b, %s : i32
    return %0 : i32
  }
}

// add-sub-cancel-r: addi(b, subi(a, b)) rewrites to a.
// CHECK-LABEL: func.func @f
// CHECK: arith.subi
// CHECK-NOT: arith.addi
// CHECK: return %c5
