// RUN: mutator-mlir -mlir-pass-statistics --pass-pipeline 'builtin.module(mutator-bitflip{rng-seed=42 max-steps=2})' %s 2>&1 | FileCheck %s
// REQUIRES: statistics

module {
  func.func @f() -> i32 {
    %a = arith.constant 3 : i32
    %b = arith.constant 5 : i32
    %0 = arith.addi %a, %b : i32
    return %0 : i32
  }
}

// Budget 2, two flip-able constants: both flips commit; restores stay 0.
// CHECK: 2 num-attempts
// CHECK: 2 num-hits
// CHECK: 0 num-restores
