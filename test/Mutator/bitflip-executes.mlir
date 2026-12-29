// A pre-scheduled action (carrying its primitive program) passes through
// the conversion unchanged; the lowering interprets the plan, iterating
// the for_each region over the shuffled candidates under the budget.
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
      %4 = strategy.bitflip %t : !mutate.op {
        %a = strategy.get_attribute %t : !strategy.attr
        strategy.change_attribute %t, %a
      }
    }
    %5 = mutate.rewrite %3, %0 : !mutate.entry
    %6 = mutate.check_mutated %5, %0 : !mutate.result
  }
}

// CHECK: arith.constant false
