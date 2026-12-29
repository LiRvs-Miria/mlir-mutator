# The libFuzzer entry library: LLVMFuzzerCustomMutator is linked by the
# in-tree fuzz target (M1); mutator-mlir-fuzz exercises it standalone.
add_library(MutatorMLIRLibFuzzerCustomMutator STATIC
  libFuzzerCustomMutator.cpp)
target_link_libraries(MutatorMLIRLibFuzzerCustomMutator PUBLIC MutatorCore)


