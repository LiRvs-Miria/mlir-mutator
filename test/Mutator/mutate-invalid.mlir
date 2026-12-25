// RUN: mutator-mlir --mutate %s 2>&1 | FileCheck --check-prefix=ERR %s

this is not mlir at all

// ERR: does not parse as MLIR
