# The MLIR target compiles into MutatorCore, following the shared-engine
# pattern: the target body ships with the shared engine library.
target_sources(MutatorCore PRIVATE Mutate.cpp)

# The libFuzzer entry library: LLVMFuzzerCustomMutator is linked by the
# in-tree fuzz target (M1); mutator-mlir-fuzz exercises it standalone.
add_library(MutatorMLIRLibFuzzerCustomMutator STATIC
  libFuzzerCustomMutator.cpp)
target_link_libraries(MutatorMLIRLibFuzzerCustomMutator PUBLIC MutatorCore)


