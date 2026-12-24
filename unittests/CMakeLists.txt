add_executable(MutatorTests ArithLawWalkTest.cpp BitflipTest.cpp MutationRegistryTest.cpp)
target_link_libraries(MutatorTests PRIVATE
  MutatorCore
  MLIRFuncDialect
  MLIRLLVMDialect
  GTest::gtest
  GTest::gtest_main
)
