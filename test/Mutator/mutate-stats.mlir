// RUN: mutator-mlir-opt --mutation-rng-seed=2 --mutator-stats %s 2>&1 | FileCheck %s

module {
  func.func @f() {
    %0 = arith.constant 1.0 : f32
    return
  }
}

// REQUIRES: statistics

// The input holds one flippable constant and max-steps defaults to 1, so
// the plan commits exactly one edit.
// CHECK: ==={{[-]+}}===
// CHECK: ... Mutation Statistics ...
// CHECK: ==={{[-]+}}===
// CHECK: 1 attempts - Number of mutation attempts
// CHECK: 1 hits - Number of successful mutations
// CHECK: 0 restores - Number of mutations restored
// CHECK: hit-rate: 100.00% (1/1)
