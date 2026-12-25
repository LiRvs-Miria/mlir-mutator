// RUN: mutator-mlir %s | FileCheck %s
// RUN: mutator-mlir %s --verify-roundtrip | FileCheck %s

// CHECK: %{{.+}} = seed.module<hash = "{{[0-9a-f]+}}"> {
module {
  %0 = seed.module<hash = "5f1c8f4d0e2a"> {
    builtin.module {
      func.func @f(%arg0: i32) -> i32 {
        %1 = arith.constant 1 : i32
        %2 = arith.addi %arg0, %1 : i32
        return %2 : i32
      }
    }
  } : !seed.entry
  // CHECK: } : !seed.entry

  // CHECK: %{{.+}} = seed.bitflip %{{.+}}<hash = "{{[0-9a-f]+}}"> {
  %3 = seed.bitflip %0 <hash = "6a3f1c8d0e2b"> {
    builtin.module {
      func.func @f(%arg0: i32) -> i32 {
        %1 = arith.constant 2 : i32
        %2 = arith.addi %arg0, %1 : i32
        return %2 : i32
      }
    }
  } : !seed.entry
  // CHECK: } : !seed.entry
}
