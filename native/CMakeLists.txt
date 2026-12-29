cmake_minimum_required(VERSION 3.10)

project(native)

set(CMAKE_CXX_STANDARD 23)

add_subdirectory(${VECTOR_ROOT}/external external)

file(GLOB_RECURSE NATIVE_SOURCES "src/*.cpp")
add_library(${PROJECT_NAME} STATIC ${NATIVE_SOURCES})

set(IGNORED_WARNINGS
    -Wno-c99-extensions
    -Wno-extra-semi
    -Wno-gnu-flexible-array-initializer
    -Wno-gnu-string-literal-operator-template
    -Wno-gnu-zero-variadic-macro-arguments
    -Wno-variadic-macros
    -Wno-zero-length-array
)

# --- Include Directories ---
# Add the 'include' directory as a PUBLIC include path. This means any
# target that links against vector_native will also inherit this include path.
target_include_directories(${PROJECT_NAME} PUBLIC include)

# Add the 'src' directory and external XZ library includes as PRIVATE.
# These are only needed to build vector_native itself.
target_include_directories(${PROJECT_NAME} PRIVATE src ${VECTOR_ROOT}/external/xz-embedded/linux/include)

# --- Version Macro ---
# VERSION_NAME is a string macro consumed by include/common/config.h. It is passed
# from Gradle as the CMake variable VECTOR_VERSION_NAME and quoted here by CMake so
# the value survives as a proper string literal on every platform (including Windows,
# where shell-style quote escaping of compiler flags is not available).
if (NOT DEFINED VECTOR_VERSION_NAME)
    set(VECTOR_VERSION_NAME "unknown")
endif()
target_compile_definitions(${PROJECT_NAME} PUBLIC VERSION_NAME="${VECTOR_VERSION_NAME}")

# --- Compiler Options ---
# Apply the standard pedantic warnings and the ignored warnings list.
target_compile_options(${PROJECT_NAME} PRIVATE -Wpedantic ${IGNORED_WARNINGS})

# --- Library Linking ---
# Link against required external and system libraries.
# PUBLIC libraries are propagated to targets that link against this one.
# PRIVATE libraries are only used for the compilation of this target.
target_link_libraries(${PROJECT_NAME} PUBLIC
    dobby_static
    lsplant_static
    xz_static
    log # Android logging library
    fmt-header-only
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    dex_builder_static
)