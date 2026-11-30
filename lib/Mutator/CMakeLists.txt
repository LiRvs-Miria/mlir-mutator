
# Fuzzer entry: exports the strong LLVMFuzzerCustomMutator symbol that
# libFuzzer resolves at link time.
add_library(MutatorFuzzer STATIC FuzzerCustomMutator.cpp)
