cmake_minimum_required(VERSION 3.20.0)
project(lpo)

find_package(LLVM REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

include_directories(${LLVM_INCLUDE_DIRS})
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
add_definitions(${LLVM_DEFINITIONS_LIST})

llvm_map_components_to_libnames(llvm_libs passes)

set(LLVM_CXXFLAGS "${LLVM_CXXFLAGS} -std=c++23")

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-fno-omit-frame-pointer -fsanitize=undefined -g)
    add_link_options(-fsanitize=undefined)
endif()

include_directories("${CMAKE_SOURCE_DIR}/include")

set(LPO_EXTRACTOR_FILES
    lib/Extractor.cpp
    lib/Deduplicator.cpp
    include/lpo/Extractor.h
    include/lpo/Deduplicator.h
)

set(LPO_UTILS_FILES
    lib/Utils.cpp
    include/lpo/Utils.h
)

add_library(lpoExtractor STATIC
    ${LPO_EXTRACTOR_FILES}
)

add_library(lpoUtils STATIC
    ${LPO_UTILS_FILES}
)

add_executable(lpo-extractor
    tools/lpo-extractor.cpp
)

add_executable(lpo-dedup
    tools/lpo-dedup.cpp
)

foreach(target lpo-extractor lpoUtils lpoExtractor lpo-dedup)
  set_target_properties(${target} PROPERTIES COMPILE_FLAGS "${LLVM_CXXFLAGS}")
endforeach()

target_link_libraries(lpo-extractor lpoUtils lpoExtractor ${llvm_libs})
target_link_libraries(lpo-dedup lpoUtils lpoExtractor ${llvm_libs})

include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
)
FetchContent_MakeAvailable(googletest)

# Add test executable
add_executable(lpo_tests
  test/DeduplicatorTest.cpp
)

target_link_libraries(lpo_tests
  gtest_main
  lpoExtractor
  lpoUtils
  ${llvm_libs}
)

# Register tests
include(GoogleTest)
gtest_discover_tests(lpo_tests)