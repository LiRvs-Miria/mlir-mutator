//===- MutateEffects.h - Plan memory effect resources ----------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef MUTATOR_MUTATEEFFECTS_H
#define MUTATOR_MUTATEEFFECTS_H

#include "mlir/IR/Operation.h"
#include "mlir/IR/Value.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#include "llvm/ADT/SmallVector.h"

namespace mlir::mutator {

/// Side effect resource for plan handle bindings (analogous to
/// TransformMappingResource). Kept separate from DefaultResource so handle
/// effects do not alias ordinary memory effects.
struct MutateHandleResource
    : public SideEffects::Resource::Base<MutateHandleResource> {
  StringRef getName() const override { return "mutate.handle"; }
};

/// Side effect resource for the payload IR itself (after PayloadIRResource).
/// Only Read and Write effects are expected, Write always with Read.
struct MutatePayloadResource
    : public SideEffects::Resource::Base<MutatePayloadResource> {
  StringRef getName() const override { return "mutate.payload"; }
};

/// Populates `effects` with handle effects: Read on each operand handle or
/// Allocate + Write on each produced handle.
inline void
onlyReadsHandles(MutableArrayRef<OpOperand> handles,
                 SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  for (OpOperand &handle : handles)
    effects.emplace_back(MemoryEffects::Read::get(), &handle,
                         MutateHandleResource::get());
}
inline void
producesHandles(ResultRange handles,
                SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  for (OpResult handle : handles) {
    effects.emplace_back(MemoryEffects::Allocate::get(), handle,
                         MutateHandleResource::get());
    effects.emplace_back(MemoryEffects::Write::get(), handle,
                         MutateHandleResource::get());
  }
}

/// Unassociated Write on MutateHandleResource for ops that bind handles in the
/// environment or draw from plan RNG; not removable when results are unused.
inline void modifiesHandleBindings(
    SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Write::get(),
                       MutateHandleResource::get());
}

/// Populates `effects` with access to the payload IR resource.
inline void
modifiesPayload(SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(),
                       MutatePayloadResource::get());
  effects.emplace_back(MemoryEffects::Write::get(),
                       MutatePayloadResource::get());
}
inline void
onlyReadsPayload(SmallVectorImpl<MemoryEffects::EffectInstance> &effects) {
  effects.emplace_back(MemoryEffects::Read::get(),
                       MutatePayloadResource::get());
}

} // namespace mlir::mutator

#endif // MUTATOR_MUTATEEFFECTS_H
