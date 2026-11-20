cmake_minimum_required(VERSION 3.20)
project(VulkanTest CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)
find_program(SLANGC_EXECUTABLE slangc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)

set(shader_source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shader.slang")
set(shader_binary "${CMAKE_CURRENT_BINARY_DIR}/shaders/particles.spv")
add_custom_command(
    OUTPUT "${shader_binary}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
    COMMAND "${SLANGC_EXECUTABLE}" "${shader_source}" -target spirv -profile spirv_1_4
            -emit-spirv-directly -fvk-use-entrypoint-name
            -entry vertMain -entry fragMain -entry compMain -o "${shader_binary}"
    DEPENDS "${shader_source}"
    VERBATIM
)

add_executable(VulkanTest main.cpp camera.cpp camera.h "${shader_binary}")
target_compile_definitions(VulkanTest PRIVATE VULKAN_HPP_NO_CONSTRUCTORS
    PARTICLE_SHADER_PATH="${shader_binary}")
target_link_libraries(VulkanTest PRIVATE Vulkan::Vulkan glfw glm::glm)
