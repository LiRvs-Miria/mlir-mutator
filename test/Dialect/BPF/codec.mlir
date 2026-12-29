// RUN: mutator-ebpf-opt -verify-diagnostics -split-input-file %s

// The emit image is a claim about the body: an image that encodes to the
// same bytes passes the verifier. An exit is the 8 bytes 95 00 00 00 00
// 00 00 00.
bpf.emit image = "\95\00\00\00\00\00\00\00" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.exit
    }
  }
}

// -----

// expected-error@+1 {{image does not match the module body}}
bpf.emit image = "abcdefgh" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.exit
    }
  }
}

// -----

// expected-error@+1 {{image must be a multiple of 8 bytes}}
bpf.emit image = "abc" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.exit
    }
  }
}

// -----

// expected-error@+1 {{image does not match the module body}}
bpf.emit image = "\95\00\00\00\00\00\00\00" {
  bpf.module @m cpu = 1 {
    bpf.func @f {
      bpf.mov64.ri dst = 1, imm = 42
      bpf.exit
    }
  }
}
