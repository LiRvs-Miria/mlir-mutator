// REQUIRES: statistics
// The hook's --mutator-stats option follows the libFuzzer CLI convention of
// options passed after -ignore_remaining_args=1.
// RUN: mutator-mlir-fuzzer %s -ignore_remaining_args=1 --mutator-stats > /dev/null 2> %t.err
// RUN: FileCheck %s < %t.err

// CHECK: ... Mutation Statistics ...
// CHECK: 1 attempts - Number of mutation attempts
// CHECK: 1 hits - Number of successful mutations
// CHECK: 0 restores - Number of mutations restored
// CHECK: hit-rate: 100.00% (1/1)

module {
  func.func @f() {
    %cst = arith.constant 1 : i32
    return
  }
}
