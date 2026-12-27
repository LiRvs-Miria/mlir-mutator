//===- BPFCodec.h - eBPF image codec entry points ---------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_BPFCODEC_H
#define MUTATOR_BPFCODEC_H

#include "Dialect/BPF/BPFOps.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/Location.h"

#include "llvm/ADT/StringRef.h"

namespace mlir {
class MLIRContext;
} // namespace mlir

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"

namespace mlir::mutator::bpf {

/// Classified codec failures. The design owes a reason per rejected image
/// (docs/design/dialects/bpf.md 2, 7): lift records the reason instead of
/// guessing.
enum class CodecError {
  /// The image is empty or not a multiple of 8 bytes.
  BadLength,
  /// The opcode byte is not in the v0 op table (atomics, pseudo calls,
  /// LD_ABS and the like are out of scope).
  UnsupportedOpcode,
  /// Encoding fields an instruction form does not carry are not zero, or
  /// an lddw continuation slot is not canonical. Accepted images are the
  /// canonical encodings; exact byte round-trip is only owed for them.
  NonCanonical,
  /// A jump target is outside the image, lands inside an lddw slot pair,
  /// or points back at the entry slot (the entry block of a region may
  /// not have predecessors).
  BadJump,
  /// A block falls off the end of the image without exit or jump.
  MissingTerminator,
  /// A recomputed jump offset does not fit the 16-bit field (encode side).
  OffsetRange,
  /// The built module failed the structural verifier, e.g. cpu gating.
  Verify,
};

/// Where a codec failure was detected: `slot` is the 8-byte instruction
/// index, `reason` the class.
struct CodecFailure {
  /// The failure class.
  CodecError reason;
  /// The 8-byte instruction index where the failure was detected.
  size_t slot = 0;
};

/// The name for a CodecError, for diagnostics and scan reports.
StringRef stringifyCodecError(CodecError error);

/// Decodes an instruction image into a `bpf.module` and verifies it
/// structurally. `cpu` (v1-v4) is recorded on the module; ops gated by a
/// newer cpu reject through CodecError::Verify.
///
/// The returned module is not linked into any parent; the caller links it
/// or hands it to liftImage/emitModule. On failure the classified reason
/// goes back through `failure` when provided, and a diagnostic is
/// reported at `location` for the CLI-side consumer.
FailureOr<ModuleOp> decodeImage(MLIRContext *context, Location location,
                                ArrayRef<uint8_t> bytes, unsigned cpu,
                                CodecFailure *failure = nullptr);

/// Encodes a verified `bpf.module` back to the canonical instruction
/// image: block layout order, recomputed 16-bit jump offsets relative to
/// the next slot, canonical lddw continuation slots.
FailureOr<SmallVector<uint8_t, 0>> encodeImage(ModuleOp module);

/// Decodes bytes and wraps the module in a `bpf.lift` ledger op built at
/// the builder's insertion point, reporting failures at `location`. The
/// image attribute is the original bytes; lift verifies shape only.
FailureOr<LiftOp> liftImage(OpBuilder &builder, Location location,
                            ArrayRef<uint8_t> bytes, unsigned cpu,
                            CodecFailure *failure = nullptr);

/// Wraps a clone of `module` in a `bpf.emit` ledger op built at the
/// builder's insertion point, with the image attribute set to
/// encodeImage(body). Encode failures are reported at `location`. The
/// emit verifier re-encodes to check the claim.
FailureOr<EmitOp> emitModule(OpBuilder &builder, Location location,
                             ModuleOp module);

} // namespace mlir::mutator::bpf

#endif // MUTATOR_BPFCODEC_H
