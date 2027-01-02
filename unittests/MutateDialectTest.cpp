//===- MutateDialectTest.cpp - Mutate dialect tests -------------*- C++ -*-===//
//
// This file is licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Dialect/Mutate/MutateOps.h"
#include "Mutator/MutationRegistry.h"

#include "gtest/gtest.h"

#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "mlir/Parser/Parser.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

using namespace mlir;
using namespace mlir::mutator;

namespace {

std::string printOp(Operation *op) {
  std::string text;
  llvm::raw_string_ostream os(text);
  op->print(os);
  return text;
}

ParserConfig parseConfig() {
  return ParserConfig(&mutationContext(), /*verifyAfterParse=*/true);
}

struct InvalidCase {
  const char *name;
  const char *ir;
  const char *expectedError;
};

const InvalidCase invalidCases[] = {
    {"apply-pass-empty-name",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  mutate.apply_pass "" %0 options = {} : !mutate.entry
}
)mlir",
     "pass_name must not be empty"},
    {"missing-rng-seed",
     R"mlir(mutate.module {
}
)mlir",
     "expected 'rng_seed'"},
    {"entry-wrong-result-type",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.op
}
)mlir",
     "invalid kind of type specified"},
    {"entry-body-not-module",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    func.func @f() { return }
  } : !mutate.entry
}
)mlir",
     "expected the body region to contain a builtin.module"},
    {"module-region-argument",
     R"mlir(mutate.module rng_seed = 0 {
^bb0(%x: i32):
}
)mlir",
     "region should have no arguments"},
    {"negative-rng-seed",
     R"mlir(mutate.module rng_seed = -1 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
}
)mlir",
     "attribute 'rng_seed' failed to satisfy constraint"},
    {"check-mutated-wrong-type",
     R"mlir(mutate.module rng_seed = 0 {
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
  %6 = mutate.check_mutated %5, %0 : !mutate.op_list
}
)mlir",
     "invalid kind of type specified"},
    {"schedule-wrong-type",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = mutate.schedule %t : !mutate.op_list
  }
}
)mlir",
     "invalid kind of type specified"},
    {"bitflip-wrong-type",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = strategy.bitflip %t : !mutate.op_list
  }
}
)mlir",
     "invalid kind of type specified"},
    {"randomize-wrong-type",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op
}
)mlir",
     "invalid kind of type specified"},
    {"max-steps-wrong-type",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i32
}
)mlir",
     "must be 64-bit signless integer, but got 'i32'"},
    {"undeclared-value",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = mutate.schedule %t : !mutate.op
  }
  %6 = mutate.check_mutated %5, %0 : !mutate.result
}
)mlir",
     "use of undeclared SSA value name"},
    {"bitflip-requires-iteration-handle",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = strategy.bitflip %t : !mutate.op
    %5 = strategy.bitflip %4 : !mutate.op
  }
}
)mlir",
     "requires a mutate.for_each iteration handle"},
    {"for-each-missing-iteration-handle",
     R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0:
  }
}
)mlir",
     "expects the region argument to be a mutate.op handle"},
};

} // namespace

TEST(MutateDialectTest, EntryRoundTrip) {
  const char *ir = R"mlir(module {
  %0 = mutate.entry<hash = "5f1c8f4d0e2a"> {
    builtin.module {
      func.func @f(%arg0: i32) -> i32 {
        %1 = arith.constant 1 : i32
        %2 = arith.addi %arg0, %1 : i32
        return %2 : i32
      }
    }
  } : !mutate.entry
}
)mlir";
  auto op = parseSourceString<Operation *>(ir, parseConfig());
  ASSERT_TRUE(op);
  std::string printed = printOp(op.get());
  EXPECT_NE(printed.find(R"(mutate.entry<hash = "5f1c8f4d0e2a">)"),
            std::string::npos)
      << printed;
  EXPECT_NE(printed.find("} : !mutate.entry"), std::string::npos) << printed;
  auto reparsed = parseSourceString<Operation *>(printed, parseConfig());
  ASSERT_TRUE(reparsed);
  EXPECT_EQ(printOp(reparsed.get()), printed);
}

TEST(MutateDialectTest, PlanModuleRoundTrip) {
  const char *ir = R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {
      func.func @f(%arg0: i32) -> i32 {
        %1 = arith.constant 1 : i32
        %2 = arith.addi %arg0, %1 : i32
        return %2 : i32
      }
    }
  } : !mutate.entry
  %1 = mutate.randomize %0 : !mutate.op_list
  %2 = mutate.max_steps : i64
  %3 = mutate.for_each %1, %2 : !mutate.op_list {
  ^bb0(%t: !mutate.op):
    %4 = strategy.bitflip %t : !mutate.op
    %attr = strategy.get_attribute %t : !strategy.attr
    strategy.change_attribute %t, %attr
  }
  %5 = mutate.rewrite %3, %0 : !mutate.entry
  %6 = mutate.check_mutated %5, %0 : !mutate.result
}
)mlir";
  auto op = parseSourceString<Operation *>(ir, parseConfig());
  ASSERT_TRUE(op);
  std::string printed = printOp(op.get());
  EXPECT_NE(printed.find("mutate.module rng_seed = 0 {"), std::string::npos)
      << printed;
  EXPECT_NE(printed.find(R"(= mutate.entry<hash = "5f1c8f4d0e2a">)"),
            std::string::npos)
      << printed;
  EXPECT_NE(printed.find("} : !mutate.entry"), std::string::npos) << printed;
  EXPECT_NE(printed.find(": !mutate.op_list"), std::string::npos) << printed;
  EXPECT_NE(printed.find("mutate.max_steps : i64"), std::string::npos)
      << printed;
  EXPECT_NE(printed.find("mutate.for_each"), std::string::npos) << printed;
  EXPECT_NE(printed.find("^bb0(%"), std::string::npos) << printed;
  EXPECT_NE(printed.find("strategy.bitflip"), std::string::npos) << printed;
  EXPECT_NE(printed.find("strategy.get_attribute"), std::string::npos)
      << printed;
  EXPECT_NE(printed.find("strategy.change_attribute"), std::string::npos)
      << printed;
  EXPECT_NE(printed.find("mutate.rewrite"), std::string::npos) << printed;
  EXPECT_NE(printed.find("mutate.check_mutated"), std::string::npos) << printed;
  auto reparsed = parseSourceString<Operation *>(printed, parseConfig());
  ASSERT_TRUE(reparsed);
  EXPECT_EQ(printOp(reparsed.get()), printed);
}

TEST(MutateDialectTest, InvalidPlanDiagnostics) {
  MLIRContext &context = mutationContext();
  for (const InvalidCase &testCase : invalidCases) {
    SCOPED_TRACE(testCase.name);
    std::string diagnostics;
    {
      ScopedDiagnosticHandler capture(&context, [&](Diagnostic &diag) {
        diagnostics += diag.str();
        diagnostics += "\n";
      });
      auto op = parseSourceString<Operation *>(testCase.ir, parseConfig());
      EXPECT_FALSE(op);
    }
    EXPECT_NE(diagnostics.find(testCase.expectedError), std::string::npos)
        << "diagnostics:\n"
        << diagnostics;
  }
}

TEST(MutateDialectTest, ApplyPassRoundTrip) {
  const char *ir = R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  mutate.apply_pass "arith-law-walk-convert" %0 options = {"max-steps" = 3 : i64, "rng-seed" = 7 : i64} : !mutate.entry
}
)mlir";
  auto op = parseSourceString<Operation *>(ir, parseConfig());
  ASSERT_TRUE(op);
  std::string printed = printOp(op.get());
  EXPECT_NE(printed.find("mutate.apply_pass \"arith-law-walk-convert\""),
            std::string::npos)
      << printed;
  EXPECT_NE(printed.find(
                "options = {\"max-steps\" = 3 : i64, \"rng-seed\" = 7 : i64}"),
            std::string::npos)
      << printed;
  EXPECT_NE(printed.find(": !mutate.entry"), std::string::npos) << printed;
  auto reparsed = parseSourceString<Operation *>(printed, parseConfig());
  ASSERT_TRUE(reparsed);
  EXPECT_EQ(printOp(reparsed.get()), printed);

  const char *defaultIr = R"mlir(mutate.module rng_seed = 0 {
  %0 = mutate.entry <hash = "5f1c8f4d0e2a"> {
    builtin.module {}
  } : !mutate.entry
  mutate.apply_pass "canonicalize" %0 : !mutate.entry
}
)mlir";
  auto defaultOp = parseSourceString<Operation *>(defaultIr, parseConfig());
  ASSERT_TRUE(defaultOp);
  std::string defaultPrinted = printOp(defaultOp.get());
  EXPECT_EQ(defaultPrinted.find("options ="), std::string::npos)
      << defaultPrinted;
  auto defaultReparsed =
      parseSourceString<Operation *>(defaultPrinted, parseConfig());
  ASSERT_TRUE(defaultReparsed);
  Operation *defaultRoot = defaultReparsed.get();
  ApplyPassOp defaultApply = nullptr;
  defaultRoot->walk([&](ApplyPassOp apply) { defaultApply = apply; });
  ASSERT_TRUE(defaultApply);
  EXPECT_TRUE(defaultApply.getOptions().empty());
}
