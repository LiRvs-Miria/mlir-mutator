// RUN: mutator-mlir -verify-diagnostics -split-input-file %s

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
  %2 = mutate.front %1 : !mutate.op
  %3 = mutate.schedule %2 : !mutate.op
  %4 = mutate.rewrite %3, %0 : !mutate.entry
  // expected-error@below {{invalid kind of type specified}}
  %5 = mutate.check_mutated %4, %0 : !mutate.op_list
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.front %1 : !mutate.op
  // expected-error@below {{invalid kind of type specified}}
  %3 = mutate.schedule %2 : !mutate.op_list
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.front %1 : !mutate.op
  // expected-error@below {{invalid kind of type specified}}
  %3 = strategy.bitflip %2 : !mutate.op_list {
    %a = strategy.get_attribute %2 : !strategy.attr
    strategy.change_attribute %2, %a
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
  // expected-error@below {{invalid kind of type specified}}
  %2 = mutate.front %1 : !mutate.entry
}

// -----

mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.front %1 : !mutate.op
  %3 = mutate.schedule %2 : !mutate.op
  // expected-error@below {{invalid kind of type specified}}
  %4 = mutate.rewrite %3, %0 : !mutate.result
}

// -----

// The bitflip handle chain must be front -> randomize -> entry.
mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.front %1 : !mutate.op
  %3 = strategy.bitflip %2 : !mutate.op {}
  // expected-error@below {{requires a mutate.front handle}}
  %4 = strategy.bitflip %3 : !mutate.op {}
}
