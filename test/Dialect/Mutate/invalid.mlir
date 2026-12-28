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
