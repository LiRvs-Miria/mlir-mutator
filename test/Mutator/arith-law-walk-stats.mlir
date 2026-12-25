// RUN: mutator-mlir -mlir-pass-statistics --pass-pipeline 'builtin.module(mutator-arith-law-walk{rng-seed=42 max-steps=3})' %s 2>&1 | FileCheck %s
// REQUIRES: statistics

module {
  func.func @f() -> i32 {
    %x = arith.constant 7 : i32
    %z = arith.constant 0 : i32
    %0 = arith.addi %x, %z : i32
    return %0 : i32
  }
}

// Budget 3, three admittable ops: all attempts commit; restores stay 0.
// CHECK: 3 num-attempts
// CHECK: 3 num-hits
// CHECK: 0 num-restores
