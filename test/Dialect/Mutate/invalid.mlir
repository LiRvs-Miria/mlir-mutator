// RUN: mutator-mlir-fuzzer -verify-diagnostics -split-input-file %s

// expected-error@+1 {{expected 'rng_seed'}}
mutate.module {
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  // expected-error@below {{invalid kind of type specified}}
  } : !mutate.op
}

// -----

mutate.module rng_seed = 0 {
  // expected-error@below {{expected the body region to contain a builtin.module}}
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    func.func @f() { return }
  } : !mutate.entry
}

// -----

// expected-error@+1 {{region should have no arguments}}
mutate.module rng_seed = 0 {
^bb0(%x: i32):
}

// -----

// expected-error@+1 {{attribute 'rng_seed' failed to satisfy constraint}}
mutate.module rng_seed = -1 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = mutate.schedule %t : !mutate.op
  }
  %5 = mutate.rewrite %3, %0 : !mutate.entry
  // expected-error@below {{invalid kind of type specified}}
  %6 = mutate.check_mutated %5, %0 : !mutate.op_list
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    // expected-error@below {{invalid kind of type specified}}
    %4 = mutate.schedule %t : !mutate.op_list
  }
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    // expected-error@below {{invalid kind of type specified}}
    %4 = strategy.bitflip %t : !mutate.op_list {
      %a = strategy.get_attribute %t : !strategy.attr
      strategy.change_attribute %t, %a
    }
  }
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  // expected-error@below {{invalid kind of type specified}}
  %1 = mutate.randomize %0 : !mutate.op
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  // expected-error@below {{must be 64-bit signless integer, but got 'i32'}}
  %2 = mutate.max_steps : i32
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = mutate.schedule %t : !mutate.op
  }
  // expected-error@below {{use of undeclared SSA value name}}
  %6 = mutate.check_mutated %5, %0 : !mutate.result
}

// -----

// The bitflip target must be the for_each iteration handle.
mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = strategy.bitflip %t : !mutate.op {}
    // expected-error@below {{requires a mutate.for_each iteration handle}}
    %5 = strategy.bitflip %4 : !mutate.op {}
  }
}

// -----

// The for_each region binds one iteration handle per target.
mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  // expected-error@below {{expects the region argument to be a mutate.op handle}}
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  }
}
