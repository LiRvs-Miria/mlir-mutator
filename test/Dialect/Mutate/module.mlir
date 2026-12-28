// RUN: mutator-mlir %s --verify-roundtrip | FileCheck %s

// CHECK: mutate.module rng_seed = 0 {
mutate.module rng_seed = 0 {
  // CHECK: %{{.+}} = mutate.entry<hash = "{{[0-9a-f]+}}"> {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {
      func.func @f(%arg0: i32) -> i32 {
        %1 = arith.constant 1 : i32
        %2 = arith.addi %arg0, %1 : i32
        return %2 : i32
      }
    }
  } : !mutate.entry
  // CHECK: } : !mutate.entry
}
// CHECK: }
