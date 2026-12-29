// The scheduling pass rewrites the generic `mutate.schedule` slots into
// `strategy.bitflip` (hardcoded choice for now); conversion fills their
// primitive programs; the lowering interprets the plan and executes the
// actions per for_each iteration. One candidate and a one-bit value keep
// the outcome seed-independent.
// RUN: mutator-mlir-fuzzer -p 'builtin.module(mutate.module(mutate-plan))' %s | FileCheck %s

module {
  mutate.module rng_seed = 0 {
    %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
      builtin.module {
        func.func @f() {
          %c = arith.constant true
          return
        }
      }
    } : !mutate.entry
    %1 = mutate.randomize %0 : !mutate.op_list
    %2 = mutate.max_steps : i64
    %3 = mutate.for_each %1, %2 : !mutate.op_list {
    ^bb0(%t: !mutate.op):
      %4 = mutate.schedule %t : !mutate.op
    }
    %5 = mutate.rewrite %3, %0 : !mutate.entry
    %6 = mutate.check_mutated %5, %0 : !mutate.result
  }
}

// CHECK: arith.constant false
// CHECK: strategy.bitflip %{{.+}} : !mutate.op {
// CHECK: strategy.get_attribute %{{.+}} : !strategy.attr
// CHECK: strategy.change_attribute %{{.+}}, %{{.+}}
