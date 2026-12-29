set(LIBS
    LLVMFuzzerCLI
    MLIRArithDialect
    MLIRFuncDialect
    MLIRRegisterAllDialects
    MLIRIR
    MLIROptLib
    MLIRParser
    MLIRRegisterAllPasses
    MLIRSupport
    MutatorMLIRLibFuzzerCustomMutator
    MutatorMutateDialect
    MutatorStrategyDialect
  )
add_llvm_executable(mutator-mlir-fuzzer
  mutator-mlir-fuzzer.cpp
  MutationDriverMain.cpp)

llvm_update_compile_flags(mutator-mlir-fuzzer)
target_link_libraries(mutator-mlir-fuzzer PRIVATE ${LIBS})

mlir_check_all_link_libraries(mutator-mlir-fuzzer)
