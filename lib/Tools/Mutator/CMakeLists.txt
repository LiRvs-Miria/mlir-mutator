add_library(MutatorCore STATIC Mutate.cpp)
target_link_libraries(MutatorCore PUBLIC
  MLIRIR
  MLIRParser
  MLIRRegisterAllDialects
  MLIRSupport
  MutatorSeedDialect
)

add_library(MutatorFuzzer STATIC FuzzerCustomMutator.cpp)
