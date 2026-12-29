// REQUIRES: statistics
// The hook's --mutator-stats option follows the libFuzzer CLI convention of
// options passed after -ignore_remaining_args=1.
// RUN: mutator-mlir-fuzzer %s -ignore_remaining_args=1 --mutator-stats > /dev/null 2> %t.err
// RUN: FileCheck %s < %t.err

// CHECK: ... Mutation Statistics ...
// CHECK: attempts - Number of mutation attempts
// CHECK: hits - Number of successful mutations
// CHECK: restores - Number of mutations restored
// CHECK: hit-rate: {{[0-9]+\.[0-9]+}}% ({{[0-9]+}}/{{[0-9]+}})

module {
  func.func @f() {
    %cst = arith.constant 1 : i32
    return
  }
}
