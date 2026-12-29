cmake_minimum_required(VERSION 3.5)
project(unbounded_world)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_subdirectory(external)

include_directories(
    external/glfw-3.1.2/include/
    external/glm-0.9.7.1/
    external/glad-3.3/include/
    external/tinygltf-2.9.3/
    project/
)

add_executable(unbounded_world
    project/src/main.cpp
    project/src/tinygltf_impl.cpp
    project/render/shader.cpp
)

target_link_libraries(unbounded_world
    ${OPENGL_LIBRARY}
    glfw
    glad
    Threads::Threads
)
