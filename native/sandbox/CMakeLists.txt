add_library(sandbox STATIC
  adapter.cpp
  edit_store.cpp
  interaction.cpp
  raycast.cpp
)

target_include_directories(sandbox PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(sandbox PUBLIC cxx_std_20)

if (MSVC)
  target_compile_options(sandbox PRIVATE /W4 /permissive-)
else()
  target_compile_options(sandbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

if (BUILD_TESTING)
  add_executable(sandbox_tests tests/sandbox_tests.cpp)
  target_link_libraries(sandbox_tests PRIVATE sandbox)
  add_test(NAME sandbox_tests COMMAND sandbox_tests)
endif()
