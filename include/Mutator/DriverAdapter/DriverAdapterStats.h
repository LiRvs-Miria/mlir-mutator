//===- DriverAdapterStats.h - CLI driver statistics wiring ----*- C++ -*-===//
//
// Part of the mlir-mutator project under the Apache License v2.0 with LLVM
// Exceptions. See the LICENSE file for details.
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_DRIVERADAPTERSTATS_H
#define MUTATOR_DRIVERADAPTERSTATS_H

#include "llvm/Support/CommandLine.h"

namespace mlir::mutator::driver_adapter {

/// Declares --mutator-stats in the tool's category and arranges for the
/// aggregated line to print at process exit when the flag is set. Call
/// before command-line options are parsed.
void enableStatsPrinting(llvm::cl::OptionCategory &cat);

} // namespace mlir::mutator::driver_adapter

#endif // MUTATOR_DRIVERADAPTERSTATS_H
