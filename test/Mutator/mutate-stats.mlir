// RUN: mutator-opt --mutate --mutation-rng-seed=2 --mutator-stats %s 2>&1 | FileCheck %s

module {
  func.func @f() {
    %0 = arith.constant 1.0 : f32
    return
  }
}

// REQUIRES: statistics

// The aggregated line must stay well-formed for campaign log parsing;
// values depend on the seed and input.
// CHECK: mutation stats: attempts={{[0-9]+}} hits={{[0-9]+}} restores={{[0-9]+}}
