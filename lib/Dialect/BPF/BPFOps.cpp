//===- BPFOps.cpp - BPF dialect ops ---------------------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/BPF/BPFOps.h"

#include "Dialect/BPF/BPFDialect.h"

#include "Dialect/BPF/BPFCodec.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/OpImplementation.h"
#include "mlir/IR/SymbolTable.h"

using namespace mlir;

#define GET_OP_CLASSES
#include "Dialect/BPF/BPFOps.cpp.inc"

namespace mlir::mutator::bpf {

//===----------------------------------------------------------------------===//
// Instruction trait verifiers.
//===----------------------------------------------------------------------===//

LogicalResult verifyBPFInst(Operation *op) {
  if (!op->getParentOfType<FuncOp>())
    return op->emitOpError() << "must be nested in bpf.func";
  for (StringRef name : {"dst", "src"}) {
    auto attr = op->getAttr(name);
    if (!attr)
      continue;
    unsigned reg = cast<IntegerAttr>(attr).getValue().getZExtValue();
    if (reg > 15)
      return op->emitOpError()
             << name << " is outside the 4-bit register field";
  }
  return success();
}

LogicalResult verifyBPFFallthrough(Operation *op) {
  if (op->getSuccessor(1) != op->getBlock()->getNextNode())
    return op->emitOpError() << "fallthrough must be the next block";
  return success();
}

LogicalResult verifyBPFMinCpu(Operation *op, unsigned minCpu) {
  auto module = op->getParentOfType<ModuleOp>();
  if (module && module.getCpu() < minCpu)
    return op->emitOpError() << "requires cpu v" << minCpu;
  return success();
}

//===----------------------------------------------------------------------===//
// Structure and ledger boundary ops.
//===----------------------------------------------------------------------===//

ParseResult ModuleOp::parse(OpAsmParser &parser, OperationState &result) {
  StringAttr name;
  std::string visibility;
  unsigned cpu;
  if (succeeded(parser.parseOptionalString(&visibility)))
    result.addAttribute("sym_visibility", parser.getBuilder().getStringAttr(
                                              StringRef(visibility)));
  if (parser.parseSymbolName(name) || parser.parseKeyword("cpu") ||
      parser.parseEqual() || parser.parseInteger(cpu))
    return failure();
  if (cpu < 1 || cpu > 4)
    return parser.emitError(parser.getCurrentLocation(), "cpu must be v1-v4");
  Region *body = result.addRegion();
  if (parser.parseRegion(*body))
    return failure();
  result.addAttribute(::mlir::SymbolTable::getSymbolAttrName(), name);
  result.addAttribute("cpu", parser.getBuilder().getI32IntegerAttr(cpu));
  return success();
}

void ModuleOp::print(OpAsmPrinter &printer) {
  printer << " ";
  if (auto visibility = getSymVisibilityAttr())
    printer << visibility << " ";
  printer.printSymbolName(getSymName());
  printer << " cpu = " << getCpu() << " ";
  printer.printRegion(getBody(), /*printEntryBlockArgs=*/false,
                      /*printBlockTerminators=*/false);
}

LogicalResult ModuleOp::verify() {
  if (getCpu() < 1 || getCpu() > 4)
    return emitOpError() << "cpu must be v1-v4";
  unsigned funcs = 0;
  for (Operation &op : getBody().getOps()) {
    if (isa<FuncOp>(op)) {
      ++funcs;
      continue;
    }
    return emitOpError() << "expected only bpf.func ops in the module body";
  }
  if (funcs != 1)
    return emitOpError() << "v0 admits a single bpf.func per module";
  return success();
}

ParseResult FuncOp::parse(OpAsmParser &parser, OperationState &result) {
  StringAttr name;
  std::string visibility;
  if (succeeded(parser.parseOptionalString(&visibility)))
    result.addAttribute("sym_visibility", parser.getBuilder().getStringAttr(
                                              StringRef(visibility)));
  if (parser.parseSymbolName(name))
    return failure();
  result.addAttribute(::mlir::SymbolTable::getSymbolAttrName(), name);
  Region *body = result.addRegion();
  if (parser.parseRegion(*body))
    return failure();
  return success();
}

void FuncOp::print(OpAsmPrinter &printer) {
  printer << " ";
  if (auto visibility = getSymVisibilityAttr())
    printer << visibility << " ";
  printer.printSymbolName(getSymName());
  printer << " ";
  printer.printRegion(getBody(), /*printEntryBlockArgs=*/false,
                      /*printBlockTerminators=*/true);
}

LogicalResult FuncOp::verify() {
  if (!isa<ModuleOp>(getOperation()->getParentOp()))
    return emitOpError() << "must be nested in bpf.module";
  if (getBody().empty())
    return emitOpError() << "must contain at least one block";
  return success();
}

namespace {
template <class LedgerOp> LogicalResult verifyLedger(LedgerOp op) {
  Block &body = op.getBody().front();
  if (!llvm::hasSingleElement(body) || !isa<ModuleOp>(body.front()))
    return op->emitOpError() << "must hold exactly one bpf.module op";
  if (op.getImage().size() % 8 != 0)
    return op->emitOpError() << "image must be a multiple of 8 bytes";
  return success();
}
} // namespace

ParseResult LiftOp::parse(OpAsmParser &parser, OperationState &result) {
  std::string image;
  if (parser.parseKeyword("image") || parser.parseEqual() ||
      parser.parseString(&image))
    return failure();
  result.addAttribute("image",
                      parser.getBuilder().getStringAttr(StringRef(image)));
  Region *body = result.addRegion();
  if (parser.parseRegion(*body))
    return failure();
  return success();
}

void LiftOp::print(OpAsmPrinter &printer) {
  printer << " image = ";
  printer.printAttribute(StringAttr::get((*this)->getContext(), getImage()));
  printer << " ";
  printer.printRegion(getBody(), /*printEntryBlockArgs=*/false,
                      /*printBlockTerminators=*/false);
}

LogicalResult LiftOp::verify() { return verifyLedger(*this); }

ParseResult EmitOp::parse(OpAsmParser &parser, OperationState &result) {
  return LiftOp::parse(parser, result);
}

void EmitOp::print(OpAsmPrinter &printer) {
  printer << " image = ";
  printer.printAttribute(StringAttr::get((*this)->getContext(), getImage()));
  printer << " ";
  printer.printRegion(getBody(), /*printEntryBlockArgs=*/false,
                      /*printBlockTerminators=*/false);
}

LogicalResult EmitOp::verify() {
  if (failed(verifyLedger(*this)))
    return failure();
  // The emit image is a claim about the body; re-encode to check it.
  auto image = encodeImage(cast<ModuleOp>(getBody().front().front()));
  if (failed(image) ||
      StringRef(getImage()) !=
          StringRef(reinterpret_cast<const char *>(image->data()),
                    image->size()))
    return emitOpError() << "image does not match the module body";
  return success();
}

} // namespace mlir::mutator::bpf
