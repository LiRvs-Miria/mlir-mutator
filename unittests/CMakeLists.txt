add_executable(MutatorTests
               ArithLawWalkTest.cpp
               BPFCodecTest.cpp
               BitflipTest.cpp
               MutateDialectTest.cpp
               MutationRegistryTest.cpp
               PlanExecutionTest.cpp)
target_link_libraries(MutatorTests PRIVATE
  MutatorCore
  MutatorBPFDialect
  MLIRFuncDialect
  MLIRLLVMDialect
  GTest::gtest
  GTest::gtest_main
)
