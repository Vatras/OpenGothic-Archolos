cmake_minimum_required(VERSION 3.20)
project(OpenGothicTests LANGUAGES CXX)

enable_testing()
set(CMAKE_CXX_EXTENSIONS OFF)

foreach(test IN ITEMS legostring containercontents)
  add_executable(test-${test} ${test}.cpp)
  target_compile_features(test-${test} PRIVATE cxx_std_20)
  target_include_directories(test-${test} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
  add_test(NAME ${test} COMMAND test-${test})
endforeach()
