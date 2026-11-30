
# Adapter core: the parse -> seed.module wrap -> print pipeline shared by
# the libFuzzer hook and the mutator-opt driver.
add_library(MutatorCore STATIC Mutate.cpp)
target_link_libraries(MutatorCore PUBLIC
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorSeedDialect
)

# Fuzzer entry: exports the strong LLVMFuzzerCustomMutator symbol that
# libFuzzer resolves at link time.
add_library(MutatorFuzzer STATIC FuzzerCustomMutator.cpp)
