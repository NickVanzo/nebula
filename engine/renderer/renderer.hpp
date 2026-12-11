// Prepare color/depth attachments and transition the swapchain image for
// presentation
#pragma once
#include "../entities/camera.hpp"
#include "../resources/shader.hpp"
#include "../window.hpp"
#include "swapChain.hpp"
#include "vulkan/vulkan.hpp"
#include "vulkan/vulkan_raii.hpp"
#include <cstdint>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/glm.hpp>
#include <random>

struct Particle {
  alignas(16) glm::vec3 position;
  alignas(16) glm::vec3 velocity;
  alignas(16) glm::vec4 color;

  static vk::VertexInputBindingDescription getBindingDescription() {
    return {.binding = 0,
            .stride = sizeof(Particle),
            .inputRate = vk::VertexInputRate::eVertex};
  }

  static std::array<vk::VertexInputAttributeDescription, 2>
  getAttributeDescriptions() {
    return {{{.location = 0,
              .binding = 0,
              .format = vk::Format::eR32G32B32Sfloat,
              .offset = offsetof(Particle, position)},
             {.location = 1,
              .binding = 0,
              .format = vk::Format::eR32G32B32A32Sfloat,
              .offset = offsetof(Particle, color)}}};
  }
};

static_assert(sizeof(Particle) == 48 && offsetof(Particle, velocity) == 16 &&
              offsetof(Particle, color) == 32);

static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
static constexpr uint32_t PARTICLE_COUNT = 100000;

struct SimulationParameters {
  float deltaTimeMs;
  uint32_t particleCount;
  alignas(16) glm::mat4 viewProjection;
};

class Renderer {
public:
  Renderer(const vk::raii::PhysicalDevice &physicalDevice,
           const vk::raii::Device &device, const vk::raii::SurfaceKHR &surface,
           Window &window, const vk::raii::Queue &computeQueue,
           const vk::raii::Queue &graphicsQueue,
           const vk::SampleCountFlagBits msaaSamples, const Camera &camera,
           const uint32_t &graphicsAndComputeIndex)
      : swapChain(physicalDevice, device, surface, window.GetHandle()),
        physicalDevice(physicalDevice), device(device),
        computeQueue(computeQueue), graphicsQueue(graphicsQueue),
        msaaSamples(msaaSamples), camera(camera),
        graphicsAndComputeIndex(graphicsAndComputeIndex) {

    // graphics
    createColorResources();
    createDepthResources();

    // compute + pipeline setup
    createComputeDescriptorSetLayout();
    createComputePipeline();
    createGraphicsPipeline();

    createCommandPool();
    createComputeDescriptorPool();
    createComputeBuffer(); // create SSBOs
    createUniformBuffers();
    createComputeDescriptorSets();

    // shaders/common
    createBuffers();
    createSyncObjects();
  }

  void createCommandPool() {
    vk::CommandPoolCreateInfo poolInfo{
        .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = graphicsAndComputeIndex};

    commandPool = vk::raii::CommandPool(device, poolInfo);
  }

  void Render() {
    auto [result, imageIndex] = swapChain.GetSwapChain().acquireNextImage(
        UINT64_MAX, nullptr, *imageAcquired);
    if (result == vk::Result::eErrorOutOfDateKHR) {
      recreateSwapChain();
      return;
    }
    if (result != vk::Result::eSuccess &&
        result != vk::Result::eSuboptimalKHR) {
      assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
      throw std::runtime_error("failed to acquire swap chain image!");
    }
    if (device.waitForFences(*imageAcquired, vk::True, UINT64_MAX) !=
        vk::Result::eSuccess) {
      throw std::runtime_error(
          "failed to wait for swapchain image acquisition");
    }
    device.resetFences(*imageAcquired);
    const uint64_t previousFrame = timelineValue;
    const uint64_t computeDone = ++timelineValue;
    const uint64_t graphicsDone = ++timelineValue;

    drawFrameComputeStage(previousFrame, computeDone);
    drawFrameRenderStage(imageIndex, computeDone, graphicsDone);

    frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
  }

private:
  void recreateSwapChain() {
    if (!swapChain.recreateSwapChain()) {
      return;
    }
    colorImageView.clear();
    depthImageView.clear();
    createColorResources();
    createDepthResources();
  }

  void drawFrameComputeStage(uint64_t computeWaitValue,
                             uint64_t computeSignalValue) {
    updateUniformBuffer(frameIndex);
    computeCommandBuffers[frameIndex].reset();
    recordComputeCommandBuffer();
    vk::TimelineSemaphoreSubmitInfo computeTimelineInfo{
        .waitSemaphoreValueCount = 1,
        .pWaitSemaphoreValues = &computeWaitValue,
        .signalSemaphoreValueCount = 1,
        .pSignalSemaphoreValues = &computeSignalValue};
    vk::PipelineStageFlags waitStages[] = {
        vk::PipelineStageFlagBits::eComputeShader};

    vk::SubmitInfo computeSubmitInfo{.pNext = &computeTimelineInfo,
                                     .waitSemaphoreCount = 1,
                                     .pWaitSemaphores = &*semaphore,
                                     .pWaitDstStageMask = waitStages,
                                     .commandBufferCount = 1,
                                     .pCommandBuffers =
                                         &*computeCommandBuffers[frameIndex],
                                     .signalSemaphoreCount = 1,
                                     .pSignalSemaphores = &*semaphore};

    computeQueue.submit(computeSubmitInfo, nullptr);
  }

  void drawFrameRenderStage(uint32_t imageIndex, uint64_t graphicsWaitValue,
                            uint64_t graphicsSignalValue) {
    renderCommandBuffers[frameIndex].reset();
    recordGraphicsCommandBuffer(imageIndex);

    vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eVertexInput;
    vk::TimelineSemaphoreSubmitInfo graphicsTimelineInfo{
        .waitSemaphoreValueCount = 1,
        .pWaitSemaphoreValues = &graphicsWaitValue,
        .signalSemaphoreValueCount = 1,
        .pSignalSemaphoreValues = &graphicsSignalValue};
    vk::SubmitInfo graphicsSubmitInfo{.pNext = &graphicsTimelineInfo,
                                      .waitSemaphoreCount = 1,
                                      .pWaitSemaphores = &*semaphore,
                                      .pWaitDstStageMask = &waitStage,
                                      .commandBufferCount = 1,
                                      .pCommandBuffers =
                                          &*renderCommandBuffers[frameIndex],
                                      .signalSemaphoreCount = 1,
                                      .pSignalSemaphores = &*semaphore};

    graphicsQueue.submit(graphicsSubmitInfo, nullptr);

    vk::SemaphoreWaitInfo waitInfo{.semaphoreCount = 1,
                                   .pSemaphores = &*semaphore,
                                   .pValues = &graphicsSignalValue};

    // Wait for graphics to complete before presenting
    auto resulWaiting = device.waitSemaphores(waitInfo, UINT64_MAX);
    if (resulWaiting != vk::Result::eSuccess) {
      throw std::runtime_error("failed to wait for semaphore!");
    }

    const vk::PresentInfoKHR presentInfoKHR{.waitSemaphoreCount = 0,
                                            .pWaitSemaphores = nullptr,
                                            .swapchainCount = 1,
                                            .pSwapchains =
                                                &*swapChain.GetSwapChain(),
                                            .pImageIndices = &imageIndex};

    auto result = graphicsQueue.presentKHR(presentInfoKHR);
    if (result == vk::Result::eSuboptimalKHR ||
        result == vk::Result::eErrorOutOfDateKHR || framebufferResized) {
      framebufferResized = false;
      recreateSwapChain();
    } else {
      // There are no other success codes than eSuccess; on any error code,
      // presentKHR already threw an exception.
      assert(result == vk::Result::eSuccess);
    }
  }

  void updateUniformBuffer(uint32_t slot) {
    using Clock = std::chrono::steady_clock;
    static auto previous = Clock::now();
    const auto now = Clock::now();

    const float aspect =
        static_cast<float>(swapChain.GetSwapChainExtent().width) /
        static_cast<float>(swapChain.GetSwapChainExtent().height);
    const glm::mat4 projection =
        glm::perspectiveRH_ZO(glm::radians(70.f), aspect, 0.1f, 10000.f);

    const SimulationParameters parameters{
        std::chrono::duration<float, std::milli>(now - previous).count(),
        PARTICLE_COUNT, projection * camera.GetViewMatrix()};
    previous = now;
    std::memcpy(uniformBuffersMapped[slot], &parameters, sizeof(parameters));
  }

  void createComputeDescriptorSetLayout() {
    std::array<vk::DescriptorSetLayoutBinding, 3> bindings{
        {{.binding = 0,
          .descriptorType = vk::DescriptorType::eUniformBuffer,
          .descriptorCount = 1,
          .stageFlags = vk::ShaderStageFlagBits::eCompute |
                        vk::ShaderStageFlagBits::eVertex},
         {.binding = 1,
          .descriptorType = vk::DescriptorType::eStorageBuffer,
          .descriptorCount = 1,
          .stageFlags = vk::ShaderStageFlagBits::eCompute},
         {.binding = 2,
          .descriptorType = vk::DescriptorType::eStorageBuffer,
          .descriptorCount = 1,
          .stageFlags = vk::ShaderStageFlagBits::eCompute}}};

    vk::DescriptorSetLayoutCreateInfo layoutInfo{
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data()};
    computeDescriptorSetLayout =
        vk::raii::DescriptorSetLayout(device, layoutInfo);
  }

  void createGraphicsPipeline() {
    Shader shaderVert{"vertMain", vk::ShaderStageFlagBits::eVertex, device,
                      PARTICLE_SHADER_PATH};
    Shader shaderFrag{"fragMain", vk::ShaderStageFlagBits::eFragment, device,
                      PARTICLE_SHADER_PATH};

    shaderVert.Load();
    shaderFrag.Load();

    vk::PipelineShaderStageCreateInfo vertShaderStageInfo{
        .stage = vk::ShaderStageFlagBits::eVertex,
        .module = shaderVert.GetShaderModule(),
        .pName = "vertMain"};

    vk::PipelineShaderStageCreateInfo fragShaderStageInfo{
        .stage = vk::ShaderStageFlagBits::eFragment,
        .module = shaderFrag.GetShaderModule(),
        .pName = "fragMain"};

    vk::PipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo,
                                                        fragShaderStageInfo};

    std::vector<vk::DynamicState> dynamicStates = {vk::DynamicState::eViewport,
                                                   vk::DynamicState::eScissor};

    vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
        .topology = vk::PrimitiveTopology::ePointList};

    // Rasterizer
    vk::PipelineRasterizationStateCreateInfo rasterizer{
        .depthClampEnable = vk::False,
        .rasterizerDiscardEnable = vk::False,
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = vk::CullModeFlagBits::eBack,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .depthBiasEnable = vk::False,
        .lineWidth = 1.0f};

    // Multisampling
    vk::PipelineMultisampleStateCreateInfo multisampling{
        .rasterizationSamples = msaaSamples,
        .sampleShadingEnable = vk::True,
        .minSampleShading = 0.2f};

    // Color blending
    // Per-framebuffer Attachment
    vk::PipelineColorBlendAttachmentState colorBlendAttachment{
        .blendEnable = vk::False,
        .colorWriteMask =
            vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
            vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA};

    // Global pipeline config
    vk::PipelineColorBlendStateCreateInfo colorBlending{
        .logicOpEnable = vk::False,
        .logicOp = vk::LogicOp::eCopy,
        .attachmentCount = 1,
        .pAttachments = &colorBlendAttachment};

    vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data()};

    vk::PipelineLayoutCreateInfo pipelineLayoutInfo{
        .setLayoutCount = 1, .pSetLayouts = &*computeDescriptorSetLayout};

    pipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);

    vk::PipelineViewportStateCreateInfo viewportState{.viewportCount = 1,
                                                      .scissorCount = 1};

    auto bindingDescription = Particle::getBindingDescription();
    auto attributeDescriptions = Particle::getAttributeDescriptions();

    vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDescription,
        .vertexAttributeDescriptionCount =
            static_cast<uint32_t>(attributeDescriptions.size()),
        .pVertexAttributeDescriptions = attributeDescriptions.data()};

    vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = vk::True,
        .depthWriteEnable = vk::True,
        .depthCompareOp = vk::CompareOp::eLess,
        .depthBoundsTestEnable = vk::False,
        .stencilTestEnable = vk::False};

    vk::StructureChain<vk::GraphicsPipelineCreateInfo,
                       vk::PipelineRenderingCreateInfo>
        pipelineCreateInfoChain = {
            {.stageCount = 2, // number of programmable shaders in the pipeline
             .pStages = shaderStages,
             .pVertexInputState = &vertexInputInfo,
             .pInputAssemblyState = &inputAssembly,
             .pViewportState = &viewportState,
             .pRasterizationState = &rasterizer,
             .pMultisampleState = &multisampling,
             .pDepthStencilState = &depthStencil,
             .pColorBlendState = &colorBlending,
             .pDynamicState = &dynamicState,
             .layout = pipelineLayout,
             .renderPass = nullptr},
            {.colorAttachmentCount = 1,
             .pColorAttachmentFormats = &swapChain.GetColorFormat(),
             .depthAttachmentFormat = depthFormat}};

    graphicsPipeline = vk::raii::Pipeline(
        device, nullptr,
        pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());
  }

  void createComputePipeline() {
    Shader shader{"compute-shader", vk::ShaderStageFlagBits::eCompute, device,
                  PARTICLE_SHADER_PATH};
    shader.Load();

    vk::PipelineShaderStageCreateInfo computeShaderStageInfo{
        .stage = vk::ShaderStageFlagBits::eCompute,
        .module = shader.GetShaderModule(),
        .pName = "compMain",
    };

    vk::PipelineLayoutCreateInfo pipelineLayoutInfo{
        .setLayoutCount = 1, .pSetLayouts = &*computeDescriptorSetLayout};

    computePipelineLayout =
        vk::raii::PipelineLayout(device, pipelineLayoutInfo);

    vk::ComputePipelineCreateInfo pipelineInfo{.flags = {},
                                               .stage = computeShaderStageInfo,
                                               .layout =
                                                   *computePipelineLayout};
    computePipeline =
        vk::raii::Pipeline(device.createComputePipeline(nullptr, pipelineInfo));
  }

  void recordGraphicsCommandBuffer(uint32_t imageIndex) {
    auto &commandBuffer = renderCommandBuffers[frameIndex];
    commandBuffer.begin({});

    // Before starting rendering, transition the swapchain image to
    // vk::ImageLayout::eColorAttachmentOptimal
    TransitionImageLayout(
        swapChain.GetSwapChain().getImages()[imageIndex],
        vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
        {}, // srcAccessMask (no need to wait for previous operations)
        vk::AccessFlagBits2::eColorAttachmentWrite,         // dstAccessMask
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, // srcStage
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, // dstStage
        vk::ImageAspectFlagBits::eColor);

    TransitionImageLayout(*depthImage, vk::ImageLayout::eUndefined,
                            vk::ImageLayout::eDepthAttachmentOptimal,
                            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                            vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                                vk::PipelineStageFlagBits2::eLateFragmentTests,
                            vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                                vk::PipelineStageFlagBits2::eLateFragmentTests,
                            vk::ImageAspectFlagBits::eDepth);

    // Transition the multisampled color image to
    // vk::ImageLayout::eColorAttachmentOptimal
    TransitionImageLayout(*colorImage, vk::ImageLayout::eUndefined,
                            vk::ImageLayout::eColorAttachmentOptimal,
                            vk::AccessFlagBits2::eColorAttachmentWrite,
                            vk::AccessFlagBits2::eColorAttachmentWrite,
                            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                            vk::ImageAspectFlagBits::eColor);

    vk::ClearColorValue clearColorValue{
        std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f}};
    vk::ClearValue clearColor = {.color = clearColorValue};
    vk::ClearValue clearDepth = {.depthStencil =
                                     vk::ClearDepthStencilValue{1.0f, 0}};

    vk::RenderingAttachmentInfo depthInfo = {
        .imageView = depthImageView,
        .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = clearDepth};

    vk::RenderingAttachmentInfo colorAttachment = {
        .imageView = colorImageView,
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .resolveMode = vk::ResolveModeFlagBits::eAverage,
        .resolveImageView = swapChain.GetImageView(imageIndex),
        .resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor};

    vk::RenderingInfo renderingInfo = {
        .renderArea = {.offset = {0, 0},
                       .extent = swapChain.GetSwapChainExtent()},
        .layerCount = 1, // individual 2D image slice inside an Array
                         // texture, typical for screens
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
        .pDepthAttachment = &depthInfo,
    };

    commandBuffer.beginRendering(renderingInfo);
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics,
                               *graphicsPipeline);

    // we specified viewport and scissor to be dynamic so we have to set
    // them
    commandBuffer.setViewport(
        0, vk::Viewport(
               0.0f, static_cast<float>(swapChain.GetSwapChainExtent().height),
               static_cast<float>(swapChain.GetSwapChainExtent().width),
               -static_cast<float>(swapChain.GetSwapChainExtent().height), 0.0f,
               1.0f));

    commandBuffer.setScissor(
        0, vk::Rect2D(vk::Offset2D(0, 0), swapChain.GetSwapChainExtent()));

    commandBuffer.bindVertexBuffers(0, {*shaderStorageBuffers[frameIndex]},
                                    {0});
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,
                                     *pipelineLayout, 0,
                                     {computeDescriptorSets[frameIndex]}, {});
    commandBuffer.draw(PARTICLE_COUNT, 1, 0, 0);

    commandBuffer.endRendering();

    // After rendering, transition the swapchain image to
    // vk::ImageLayout::ePresentSrcKHR
    TransitionImageLayout(
        swapChain.GetImage(imageIndex),
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits2::eColorAttachmentWrite,         // srcAccessMask
        {},                                                 // dstAccessMask
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, // srcStage
        vk::PipelineStageFlagBits2::eBottomOfPipe,          // dstStage
        vk::ImageAspectFlagBits::eColor);
    commandBuffer.end();
  }

  void TransitionImageLayout(vk::Image image, vk::ImageLayout old_layout,
                               vk::ImageLayout new_layout,
                               vk::AccessFlags2 src_access_mask,
                               vk::AccessFlags2 dst_access_mask,
                               vk::PipelineStageFlags2 src_stage_mask,
                               vk::PipelineStageFlags2 dst_stage_mask,
                               vk::ImageAspectFlags imageAspectFlags) {
    vk::ImageMemoryBarrier2 barrier = {
        .srcStageMask = src_stage_mask,
        .srcAccessMask = src_access_mask,
        .dstStageMask = dst_stage_mask,
        .dstAccessMask = dst_access_mask,
        .oldLayout = old_layout,
        .newLayout = new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {
            .aspectMask = imageAspectFlags,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1,
        }};
    vk::DependencyInfo dependency_info = {.dependencyFlags = {},
                                          .imageMemoryBarrierCount = 1,
                                          .pImageMemoryBarriers = &barrier};
    auto &commandBuffer = renderCommandBuffers[frameIndex];
    commandBuffer.pipelineBarrier2(dependency_info);
  }

  void recordComputeCommandBuffer() {
    auto &commandBuffer = computeCommandBuffers[frameIndex];
    commandBuffer.begin({});

    commandBuffer.bindPipeline(vk::PipelineBindPoint::eCompute,
                               *computePipeline);
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eCompute,
                                     *computePipelineLayout, 0,
                                     {computeDescriptorSets[frameIndex]}, {});
    commandBuffer.dispatch((PARTICLE_COUNT + 255) / 256, 1, 1);

    commandBuffer.end();
  }

  void createComputeDescriptorSets() {
    std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT,
                                                 *computeDescriptorSetLayout);
    vk::DescriptorSetAllocateInfo allocInfo{
        .descriptorPool = computeDescriptorPool,
        .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
        .pSetLayouts = layouts.data()};
    computeDescriptorSets = device.allocateDescriptorSets(allocInfo);

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vk::DescriptorBufferInfo bufferInfo(uniformBuffers[i], 0,
                                          sizeof(SimulationParameters));

      vk::DescriptorBufferInfo storageBufferInfoLastFrame(
          shaderStorageBuffers[(i + MAX_FRAMES_IN_FLIGHT - 1) %
                               MAX_FRAMES_IN_FLIGHT],
          0, sizeof(Particle) * PARTICLE_COUNT);
      vk::DescriptorBufferInfo storageBufferInfoCurrentFrame(
          shaderStorageBuffers[i], 0, sizeof(Particle) * PARTICLE_COUNT);

      std::array<vk::WriteDescriptorSet, 3> descriptorWrites{
          {{.dstSet = computeDescriptorSets[i],
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = vk::DescriptorType::eUniformBuffer,
            .pBufferInfo = &bufferInfo},
           {.dstSet = computeDescriptorSets[i],
            .dstBinding = 1,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = vk::DescriptorType::eStorageBuffer,
            .pBufferInfo = &storageBufferInfoLastFrame},
           {.dstSet = computeDescriptorSets[i],
            .dstBinding = 2,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = vk::DescriptorType::eStorageBuffer,
            .pBufferInfo = &storageBufferInfoCurrentFrame}}};

      device.updateDescriptorSets(descriptorWrites, {});
    }
  }

  void createUniformBuffers() {
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vk::DeviceSize bufferSize = sizeof(SimulationParameters);
      auto [buffer, bufferMem] =
          createBuffer(bufferSize, vk::BufferUsageFlagBits::eUniformBuffer,
                       vk::MemoryPropertyFlagBits::eHostVisible |
                           vk::MemoryPropertyFlagBits::eHostCoherent);
      uniformBuffers.emplace_back(std::move(buffer));
      uniformBuffersMemory.emplace_back(std::move(bufferMem));
      uniformBuffersMapped.emplace_back(
          uniformBuffersMemory.back().mapMemory(0, bufferSize));
    }
  }

  void createComputeBuffer() {
    shaderStorageBuffers.clear();
    shaderStorageBuffersMemory.clear();

    // Initialize particles
    std::default_random_engine rndEngine((unsigned)time(nullptr));
    std::uniform_real_distribution<float> rndDist(0.0f, 1.0f);

    // Initial particle positions on a circle
    std::vector<Particle> particles(PARTICLE_COUNT);
    for (auto &particle : particles) {
      float r = 0.25f * sqrtf(rndDist(rndEngine));
      float theta = rndDist(rndEngine) * 2.0f * 3.14159265358979323846f;
      float x = r * cosf(theta) * swapChain.GetSwapChainExtent().height /
                swapChain.GetSwapChainExtent().width;
      float y = r * sinf(theta);
      float z = sqrtf(0.25f * 0.25 - r * r);
      particle.position = glm::vec3(x, y, z);
      particle.velocity = normalize(glm::vec3(x, y, z)) * 0.015f;
      particle.color = glm::vec4(rndDist(rndEngine), rndDist(rndEngine),
                                 rndDist(rndEngine), 1.0f);
    }

    vk::DeviceSize bufferSize = sizeof(Particle) * PARTICLE_COUNT;

    auto [stagingBuffer, stagingBufferMemory] =
        createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc,
                     vk::MemoryPropertyFlagBits::eHostVisible |
                         vk::MemoryPropertyFlagBits::eHostCoherent);

    void *dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
    memcpy(dataStaging, particles.data(), (size_t)bufferSize);
    stagingBufferMemory.unmapMemory();

    // Copy initial particle data to all storage buffers
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vk::raii::Buffer shaderStorageBufferTemp({});
      vk::raii::DeviceMemory shaderStorageBufferTempMemory({});

      std::tie(shaderStorageBufferTemp, shaderStorageBufferTempMemory) =
          createBuffer(bufferSize,
                       vk::BufferUsageFlagBits::eStorageBuffer |
                           vk::BufferUsageFlagBits::eVertexBuffer |
                           vk::BufferUsageFlagBits::eTransferDst,
                       vk::MemoryPropertyFlagBits::eDeviceLocal);

      copyBuffer(stagingBuffer, shaderStorageBufferTemp, bufferSize);
      shaderStorageBuffers.emplace_back(std::move(shaderStorageBufferTemp));
      shaderStorageBuffersMemory.emplace_back(
          std::move(shaderStorageBufferTempMemory));
    }
  }

  void copyBuffer(vk::raii::Buffer &srcBuffer, vk::raii::Buffer &dstBuffer,
                  vk::DeviceSize size) {
    vk::raii::CommandBuffer commandCopyBuffer = beginSingleTimeCommands();
    commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer,
                                 vk::BufferCopy{.size = size});
    endSingleTimeCommands(std::move(commandCopyBuffer));
  }

  vk::raii::CommandBuffer beginSingleTimeCommands() {
    vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1};
    vk::raii::CommandBuffer commandBuffer =
        std::move(vk::raii::CommandBuffers(device, allocInfo).front());

    vk::CommandBufferBeginInfo beginInfo{
        .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
    commandBuffer.begin(beginInfo);

    return commandBuffer;
  }

  void endSingleTimeCommands(vk::raii::CommandBuffer &&commandBuffer) {
    commandBuffer.end();

    vk::SubmitInfo submitInfo{.commandBufferCount = 1,
                              .pCommandBuffers = &*commandBuffer};
    computeQueue.submit(submitInfo, nullptr);
    computeQueue.waitIdle();
  }

  void createComputeDescriptorPool() {
    std::array<vk::DescriptorPoolSize, 2> poolSize{
        {{.type = vk::DescriptorType::eUniformBuffer,
          .descriptorCount = MAX_FRAMES_IN_FLIGHT},
         {.type = vk::DescriptorType::eStorageBuffer,
          .descriptorCount = MAX_FRAMES_IN_FLIGHT * 2}}};
    vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = MAX_FRAMES_IN_FLIGHT,
        .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
        .pPoolSizes = poolSize.data()};
    computeDescriptorPool = vk::raii::DescriptorPool(device, poolInfo);
  }

  void createBuffers() {
    vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = MAX_FRAMES_IN_FLIGHT};
    renderCommandBuffers = vk::raii::CommandBuffers(device, allocInfo);
    computeCommandBuffers = vk::raii::CommandBuffers(device, allocInfo);
  }

  std::pair<vk::raii::Buffer, vk::raii::DeviceMemory>
  createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage,
               vk::MemoryPropertyFlags properties) {

    vk::BufferCreateInfo bufferInfo{.size = size,
                                    .usage = usage,
                                    .sharingMode = vk::SharingMode::eExclusive};
    vk::raii::Buffer buffer = vk::raii::Buffer(device, bufferInfo);

    vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{
        .allocationSize = memRequirements.size,
        .memoryTypeIndex =
            findMemoryType(memRequirements.memoryTypeBits, properties)};
    vk::raii::DeviceMemory bufferMemory =
        vk::raii::DeviceMemory(device, allocInfo);

    buffer.bindMemory(*bufferMemory, 0);
    return {std::move(buffer), std::move(bufferMemory)};
  }

  uint32_t findMemoryType(uint32_t typeFilter,
                          vk::MemoryPropertyFlags properties) {
    vk::PhysicalDeviceMemoryProperties memProperties =
        physicalDevice.getMemoryProperties();

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
      if ((typeFilter & (1 << i)) &&
          (memProperties.memoryTypes[i].propertyFlags & properties) ==
              properties) {
        return i;
      }
    }

    throw std::runtime_error("failed to find suitable memory type!");
  }

  void createDepthResources() {
    vk::Extent2D swapChainExtent = swapChain.GetSwapChainExtent();

    depthFormat = findDepthFormat();
    std::tie(depthImage, depthImageMemory) = swapChain.createImage(
        swapChainExtent.width, swapChainExtent.height, 1, msaaSamples,
        depthFormat, vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eDepthStencilAttachment,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    depthImageView = swapChain.createImageView(
        depthImage, depthFormat, vk::ImageAspectFlagBits::eDepth, 1);
  }

  vk::Format findDepthFormat() {
    return findSupportedFormat(
        {vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint,
         vk::Format::eD24UnormS8Uint},
        vk::ImageTiling::eOptimal,
        vk::FormatFeatureFlagBits::eDepthStencilAttachment);
  }

  vk::Format findSupportedFormat(const std::vector<vk::Format> &candidates,
                                 vk::ImageTiling tiling,
                                 vk::FormatFeatureFlags features) {
    for (const auto format : candidates) {
      vk::FormatProperties props = physicalDevice.getFormatProperties(format);

      if (((tiling == vk::ImageTiling::eLinear) &&
           ((props.linearTilingFeatures & features) == features)) ||
          ((tiling == vk::ImageTiling::eOptimal) &&
           ((props.optimalTilingFeatures & features) == features))) {
        return format;
      }
    }

    throw std::runtime_error("failed to find supported format!");
  }

  void createColorResources() {
    vk::Format colorFormat = swapChain.GetColorFormat();
    vk::Extent2D swapChainExtent = swapChain.GetSwapChainExtent();

    std::tie(colorImage, colorImageMemory) = swapChain.createImage(
        swapChainExtent.width, swapChainExtent.height, 1, msaaSamples,
        colorFormat, vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eTransientAttachment |
            vk::ImageUsageFlagBits::eColorAttachment,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    colorImageView = swapChain.createImageView(
        colorImage, colorFormat, vk::ImageAspectFlagBits::eColor, 1);
  }

  void createSyncObjects() {
    imageAcquired = vk::raii::Fence(device, vk::FenceCreateInfo{});
    vk::SemaphoreTypeCreateInfo semaphoreType{
        .semaphoreType = vk::SemaphoreType::eTimeline, .initialValue = 0};
    semaphore = vk::raii::Semaphore(device, {.pNext = &semaphoreType});
    timelineValue = 0;
  }

  SwapChain swapChain;

  const vk::raii::PhysicalDevice &physicalDevice;
  const vk::raii::Device &device;

  const vk::raii::Queue computeQueue;
  const vk::raii::Queue graphicsQueue;

  vk::raii::DescriptorSetLayout computeDescriptorSetLayout = nullptr;
  vk::raii::PipelineLayout pipelineLayout = nullptr;
  vk::raii::PipelineLayout computePipelineLayout = nullptr;
  vk::raii::Pipeline computePipeline = nullptr;
  vk::raii::Pipeline graphicsPipeline = nullptr;

  std::vector<vk::raii::Buffer> uniformBuffers;
  std::vector<vk::raii::DeviceMemory> uniformBuffersMemory;
  std::vector<void *> uniformBuffersMapped;

  vk::raii::DescriptorPool computeDescriptorPool = nullptr;
  std::vector<vk::raii::DescriptorSet> computeDescriptorSets;

  // selects a set of tools needed for drawng a frame, imageIndex selects the
  // image we draw into
  uint32_t frameIndex = 0;
  bool framebufferResized = false;

  vk::raii::Image depthImage = nullptr;
  vk::raii::DeviceMemory depthImageMemory = nullptr;
  vk::raii::ImageView depthImageView = nullptr;
  vk::Format depthFormat;

  vk::raii::Image colorImage = nullptr;
  vk::raii::DeviceMemory colorImageMemory = nullptr;
  vk::raii::ImageView colorImageView = nullptr;

  vk::raii::CommandPool commandPool = nullptr;
  std::vector<vk::raii::CommandBuffer> renderCommandBuffers;
  std::vector<vk::raii::CommandBuffer> computeCommandBuffers;

  std::vector<vk::raii::Buffer> shaderStorageBuffers;
  std::vector<vk::raii::DeviceMemory> shaderStorageBuffersMemory;

  vk::raii::Fence imageAcquired{nullptr};
  vk::raii::Semaphore semaphore{nullptr};
  uint64_t timelineValue =
      0; // counter used to assign values to vulkan timeline semaphore

  const vk::SampleCountFlagBits msaaSamples;
  const Camera &camera;

  const uint32_t &graphicsAndComputeIndex;
};
