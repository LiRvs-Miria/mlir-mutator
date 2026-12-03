add_executable(MutatorTests BitflipTest.cpp MutationPoolTest.cpp)
target_link_libraries(MutatorTests PRIVATE
  MutatorCore
  GTest::gtest
  GTest::gtest_main
)
