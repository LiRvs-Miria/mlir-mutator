// RUN: mutator-mlir --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42})' %s | FileCheck %s

module {
  func.func @f() -> i32 {
    %a = arith.constant 5 : i32
    %b = arith.constant 9 : i32
    %0 = arith.addi %a, %b : i32
    return %0 : i32
  }
}

// addi(a, b) -> addi(b, a)
// CHECK-LABEL: func.func @f
// CHECK: arith.addi %c9_i32, %c5_i32 : i32
// CHECK: return
