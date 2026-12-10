// Record a barrier into a supplied command buffer
#include "vulkan/vulkan.hpp"
#include "imageTransition.hpp"


// register an image transition in the command buffer
void TransitionImageLayout(vk::CommandBuffer outBuffer,
                           const ImageTransition &transition) {
  vk::ImageMemoryBarrier2 barrier = {
      .srcStageMask = transition.srcStageMask,
      .srcAccessMask = transition.srcAccessMask,
      .dstStageMask = transition.dstStageMask,
      .dstAccessMask = transition.dstAccessMask,
      .oldLayout = transition.oldLayout,
      .newLayout = transition.newLayout,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = transition.image,
      .subresourceRange = {
          .aspectMask = transition.aspectMask,
          .baseMipLevel = 0,
          .levelCount = 1,
          .baseArrayLayer = 0,
          .layerCount = 1,
      }};
  vk::DependencyInfo dependencyInfo = {.imageMemoryBarrierCount = 1,
                                       .pImageMemoryBarriers = &barrier};
  outBuffer.pipelineBarrier2(dependencyInfo);
}