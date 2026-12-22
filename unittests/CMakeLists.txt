add_executable(MutatorTests BitflipTest.cpp MutationRegistryTest.cpp)
target_link_libraries(MutatorTests PRIVATE
  MutatorCore
  MLIRLLVMDialect
  GTest::gtest
  GTest::gtest_main
)
