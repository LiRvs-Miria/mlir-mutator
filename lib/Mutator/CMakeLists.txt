add_library(MutatorDriver STATIC
  MutationDriverMain.cpp)
target_link_libraries(MutatorDriver PUBLIC MutatorCore)

add_library(MutatorCore STATIC
  MutationRegistry.cpp
  RunMutation.cpp)

target_link_libraries(MutatorCore PUBLIC
  LLVMFuzzerCLI
  MLIRArithDialect
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorMutateDialect
  MutatorStrategyDialect
)
