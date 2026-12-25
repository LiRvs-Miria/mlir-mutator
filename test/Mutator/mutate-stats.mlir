// RUN: mutator-mlir --mutate --mutation-rng-seed=2 --mutator-stats %s 2>&1 | FileCheck %s

module {
  func.func @f() {
    %0 = arith.constant 1.0 : f32
    return
  }
}

// REQUIRES: statistics

// The aggregated block must stay well-formed for campaign log parsing;
// values depend on the seed and input.
// CHECK: ==={{[-]+}}===
// CHECK: ... Mutation Statistics ...
// CHECK: ==={{[-]+}}===
// CHECK: {{[0-9]+}} attempts - Number of mutation attempts
// CHECK: {{[0-9]+}} hits - Number of successful mutations
// CHECK: {{[0-9]+}} restores - Number of mutations restored
// CHECK: hit-rate: {{[0-9]+\.[0-9]+}}% ({{[0-9]+}}/{{[0-9]+}})
