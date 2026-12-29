// RUN: mutator-mlir-fuzzer %s --verify-roundtrip | FileCheck %s

// The full plan pipeline of the design (§4.2).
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
  // CHECK: %{{.+}} = mutate.randomize %{{.+}} : !mutate.op_list
  %1 = mutate.randomize %0 : !mutate.op_list
  // CHECK: %{{.+}} = mutate.max_steps : i64
  %2 = mutate.max_steps : i64
  // CHECK: %{{.+}} = mutate.for_each %{{.+}}, %{{.+}} : !mutate.op_list {
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
    // CHECK: ^bb0(%{{.+}}: !mutate.op):
    ^bb0(%t: !mutate.op):
    // CHECK: %{{.+}} = strategy.bitflip %{{.+}} : !mutate.op {
    %4 = strategy.bitflip %t : !mutate.op {
      %a = strategy.get_attribute %t : !strategy.attr
      strategy.change_attribute %t, %a
    }
    // CHECK: strategy.get_attribute %{{.+}} : !strategy.attr
    // CHECK: strategy.change_attribute %{{.+}}, %{{.+}}
  }
  // CHECK: %{{.+}} = mutate.rewrite %{{.+}}, %{{.+}} : !mutate.entry
  %5 = mutate.rewrite %3, %0 : !mutate.entry
  // CHECK: %{{.+}} = mutate.check_mutated %{{.+}}, %{{.+}} : !mutate.result
  %6 = mutate.check_mutated %5, %0 : !mutate.result
}
// CHECK: }
