#pragma once
#include "resource.hpp"
#include "vulkan/vulkan.hpp"
#include "vulkan/vulkan_raii.hpp"
#include <cstddef>
#include <fstream>

// Shader resource
class Shader : public Resource {
private:
  vk::raii::ShaderModule shaderModule = nullptr;
  vk::ShaderStageFlagBits stage;
  const vk::raii::Device &device;
  std::string filePath;

public:
  Shader(const std::string &id, vk::ShaderStageFlagBits shaderStage,
         const vk::raii::Device &device, std::string filePath)
      : Resource(id), stage(shaderStage), device(device), filePath(filePath) {}

  ~Shader() override { Unload(); }

  // Getters for Vulkan resources
  vk::ShaderModule GetShaderModule() const { return shaderModule; }
  vk::ShaderStageFlagBits GetStage() const { return stage; }

private:
  bool doLoad() override {
    // Determine file extension based on shader stage
    std::string extension;
    switch (stage) {
    case vk::ShaderStageFlagBits::eVertex:
      extension = ".vert";
      break;
    case vk::ShaderStageFlagBits::eFragment:
      extension = ".frag";
      break;
    case vk::ShaderStageFlagBits::eCompute:
      extension = ".comp";
      break;
    default:
      return false;
    }

    // Read shader code
    std::vector<char> shaderCode;
    if (!ReadFile(filePath, shaderCode)) {
      return false;
    }

    // Create shader module
    CreateShaderModule(shaderCode);

    return true;
  }

  bool doUnload() override {
    // Destroy Vulkan resources
    if (IsLoaded()) {
      // Get device from somewhere (e.g., singleton or parameter)
      shaderModule.clear();
    }
    return true;
  }

  bool ReadFile(const std::string &filePath, std::vector<char> &buffer) {
    std::ifstream file(filePath, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
      throw std::runtime_error("failed to open file!");
    }

    const auto fileSize = file.tellg();
    buffer.resize(static_cast<std::size_t>(fileSize));
    
    file.seekg(0, std::ios::beg);
    file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    file.close();
    return true;
  }

  void CreateShaderModule(const std::vector<char> &code) {
    vk::ShaderModuleCreateInfo createInfo{
        .codeSize = code.size() * sizeof(char),
        .pCode = reinterpret_cast<const uint32_t *>(code.data())};
    shaderModule = {device, createInfo};
  }
};