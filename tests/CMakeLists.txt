cmake_minimum_required(VERSION 3.20)
project(OpenGothicTests LANGUAGES C CXX)

enable_testing()
set(CMAKE_CXX_EXTENSIONS OFF)

foreach(test IN ITEMS assetindex drawindex cpu32args legostring numericarray containercontents containerrepair doorreset scriptinventory triggerticks spritemap lockcast routineresume npcbounds playerstatus stxt startpose)
  add_executable(test-${test} ${test}.cpp)
  target_compile_features(test-${test} PRIVATE cxx_std_20)
  target_include_directories(test-${test} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
  add_test(NAME ${test} COMMAND test-${test})
endforeach()

add_executable(test-boardpreview boardpreview.cpp)
target_compile_features(test-boardpreview PRIVATE cxx_std_20)
target_include_directories(test-boardpreview PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
add_test(NAME boardpreview COMMAND test-boardpreview)

add_executable(test-tablemotion tablemotion.cpp)
target_compile_features(test-tablemotion PRIVATE cxx_std_20)
target_include_directories(test-tablemotion PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
add_test(NAME tablemotion COMMAND test-tablemotion)

set(miniz_dir "${CMAKE_CURRENT_SOURCE_DIR}/../lib/miniz")
add_executable(test-protection protection.cpp "${miniz_dir}/miniz.c")
target_compile_features(test-protection PRIVATE cxx_std_20)
target_compile_definitions(test-protection PRIVATE MINIZ_NO_STDIO MINIZ_NO_TIME)
target_include_directories(test-protection PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common" "${miniz_dir}")
add_test(NAME protection COMMAND test-protection)

if(APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(test-savehistory savehistory.cpp "${miniz_dir}/miniz.c")
  target_compile_features(test-savehistory PRIVATE cxx_std_20)
  target_compile_definitions(test-savehistory PRIVATE MINIZ_NO_TIME)
  target_include_directories(test-savehistory PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common" "${miniz_dir}")
  add_test(NAME savehistory COMMAND test-savehistory)
endif()

add_executable(test-mem32reuse mem32reuse.cpp ../common/game/compatibility/mem32.cpp)
target_compile_features(test-mem32reuse PRIVATE cxx_std_20)
target_include_directories(test-mem32reuse PRIVATE stubs ../common)
add_test(NAME mem32reuse COMMAND test-mem32reuse)

add_executable(test-worldtimer worldtimer.cpp ../common/game/compatibility/mem32.cpp)
target_compile_features(test-worldtimer PRIVATE cxx_std_20)
target_include_directories(test-worldtimer PRIVATE stubs ../common)
add_test(NAME worldtimer COMMAND test-worldtimer)

add_executable(test-npcattributes npcattributes.cpp
  ../common/game/compatibility/instancehandles.cpp ../common/game/compatibility/mem32.cpp)
target_compile_features(test-npcattributes PRIVATE cxx_std_20)
target_include_directories(test-npcattributes PRIVATE stubs ../common)
add_test(NAME npcattributes COMMAND test-npcattributes)
