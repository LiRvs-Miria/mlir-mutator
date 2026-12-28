// RUN: mutator-mlir %s --verify-roundtrip | FileCheck %s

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
  // CHECK: %{{.+}} = mutate.front %{{.+}} : !mutate.op
  %2 = mutate.front %1 : !mutate.op
  // CHECK: %{{.+}} = strategy.bitflip %{{.+}} : !mutate.op {
  %3 = strategy.bitflip %2 : !mutate.op {
    %a = strategy.get_attribute %2 : !strategy.attr
    strategy.change_attribute %2, %a
  }
  // CHECK: strategy.get_attribute %{{.+}} : !strategy.attr
  // CHECK: strategy.change_attribute %{{.+}}, %{{.+}}
  // CHECK: %{{.+}} = mutate.rewrite %{{.+}}, %{{.+}} : !mutate.entry
  %4 = mutate.rewrite %3, %0 : !mutate.entry
  // CHECK: %{{.+}} = mutate.check_mutated %{{.+}}, %{{.+}} : !mutate.result
  %5 = mutate.check_mutated %4, %0 : !mutate.result
}
// CHECK: }
