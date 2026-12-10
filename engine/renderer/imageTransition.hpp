#pragma once
#include "vulkan/vulkan.hpp"

struct ImageTransition {
  vk::Image image;
  vk::ImageLayout oldLayout;
  vk::ImageLayout newLayout;
  vk::ImageAspectFlags aspectMask;
  vk::PipelineStageFlags2 srcStageMask;
  vk::AccessFlags2 srcAccessMask;
  vk::PipelineStageFlags2 dstStageMask;
  vk::AccessFlags2 dstAccessMask;
};

void TransitionImageLayout(vk::CommandBuffer outBuffer,
                           const ImageTransition &transition);