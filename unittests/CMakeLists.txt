add_executable(MutatorTests BitflipTest.cpp)
target_link_libraries(MutatorTests PRIVATE
  MutatorCore
  GTest::gtest
  GTest::gtest_main
)
