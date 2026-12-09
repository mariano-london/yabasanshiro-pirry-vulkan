/*
        Copyright 2021 devMiyax(smiyaxdev@gmail.com)

This file is part of YabaSanshiro.

        YabaSanshiro is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

YabaSanshiro is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

        You should have received a copy of the GNU General Public License
along with YabaSanshiro; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/

#pragma once

extern "C" {
#include "ygl.h"
#include "yui.h"
#include "vidshared.h"

  extern vdp2rotationparameter_struct  paraA;
  extern vdp2rotationparameter_struct  paraB;
  extern Vdp2 * fixVdp2Regs;

}

#include "vulkan/VIDVulkan.h"
#include "vulkan/vulkan.hpp"
#include "vulkan/GpuTimer.h"

struct RBGUniform;

class RBGGeneratorVulkan {
public:
  RBGGeneratorVulkan();
  ~RBGGeneratorVulkan();

  void init(VIDVulkan * vulkan, int width, int height);
  void resize(int width, int height);
  void update(VIDVulkan::RBGDrawInfo * rbg, const vdp2rotationparameter_struct & paraa, const vdp2rotationparameter_struct & parab);
  VkImageView getTexture(int id);
  void onFinish();

  void updateDescriptorSets(int id);

  VkSemaphore getCompleteSemaphore() {
    if (tex_surface[0].rendered) {
      tex_surface[0].rendered = false;
      return static_cast<VkSemaphore>(semaphores.complete);
    }
    return VK_NULL_HANDLE;

  }

protected:
  int getAllainedSize(int size);

  VIDVulkan * vulkan = nullptr;

  struct ImageTarget {
    vk::Image image = nullptr;
    vk::DeviceMemory mem = nullptr;
    vk::ImageView view = nullptr;
    bool rendered = false;
  };

  struct Buffer {
    vk::Buffer buf = nullptr;
    vk::DeviceMemory mem = nullptr;
  };

  vk::Sampler sampler = nullptr;

  ImageTarget tex_surface[2];

  Buffer ssbo_vram_;
  Buffer ssbo_cram_;
  Buffer ssbo_window_;
  Buffer ssbo_paraA_;
  Buffer rbgUniform;

  /* Dirty-page tracking for ssbo_vram_ (yabasanshiro-pirry-vulkan): per-INSTANCE, not a function-local static. There are two
     RBGGeneratorVulkan instances (one per frame set, see VIDVulkan.h FrameSet), each with its own physical ssbo_vram_ buffer.
     A shared/global shadow would wrongly apply instance A's "what changed since last copy" to instance B's buffer, which holds
     older contents. all-0xFFFFFFFF forces a full copy on the first call (0 is a valid real sequence number, so it cannot mean
     "never copied"). */
  uint32_t vramUploadedSeq_[128];
  bool vramFirstUpload_ = true;

  /* 2026-12-06: the compute dispatch submit in update() used to call the synchronous YabaVkSubmit,
     which blocks the CPU on vkWaitForFences until the Mali-G52 finishes the shader every single call
     (measured ~58 ms/s during RBG0-heavy Sega Rally play -- the dominant cost in the whole renderer,
     ~200x every other submit's wait combined). The result is already handed to downstream GPU work via
     getCompleteSemaphore() (a real GPU-side wait, unaffected by this change), so the CPU never actually
     needed to block here. update() is now async: it submits, stores the fence, and waits on the PREVIOUS
     call's fence (via YabaVkWaitFence) before touching tex_surface/the command buffer again, instead of
     waiting on this call's own fence immediately. This overlaps the compute shader's GPU time with
     whatever CPU work happens between two update() calls on this instance, the same pattern already used
     by Vdp1Renderer::erase/drawEnd and VIDVulkan::Vdp2DrawEnd main. */
  VkFence pendingFence_ = VK_NULL_HANDLE;

  /* 2026-12-08 (report-optimization-rk3566.txt Stage 7): settles the Stage 3a/3b workgroup-size/FP16
     questions by measurement instead of opinion. Paired with pendingFence_ the same way Vdp1Renderer
     pairs its gpuTimer with its own deferred fence (see Vdp1CompleteFences in Vdp1Renderer.cpp):
     collect() only runs once the fence that proves the timestamps were actually written has completed. */
  YabaGpuTimer gpuTimer;

  vk::PipelineLayout pipelineLayout = nullptr;
  vk::DescriptorPool descriptorPool = nullptr;
  vk::DescriptorSetLayout descriptorSetLayout = nullptr;
  vk::DescriptorSet descriptorSet = nullptr;
  vk::Pipeline pipeline = nullptr;

  int tex_width_ = 0;
  int tex_height_ = 0;

  RBGUniform * rbgUniformParam;
  int struct_size_;

  void * mapped_vram = nullptr;

  vk::Queue queue = nullptr;
  vk::CommandPool commandPool = nullptr;
  vk::CommandBuffer command = nullptr;

  struct Semaphores {
    vk::Semaphore ready = nullptr;
    vk::Semaphore complete = nullptr;
  } semaphores;

  vk::Pipeline compile_color_dot(const char * base[], int size, const char * color, const char * dot);

  vk::Pipeline prg_rbg_0_2w_bitmap_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_32bpp_ = nullptr;

  vk::Pipeline prg_rbg_1_2w_bitmap_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_32bpp_ = nullptr;

  vk::Pipeline prg_rbg_2_2w_bitmap_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_32bpp_ = nullptr;

  vk::Pipeline prg_rbg_3_2w_bitmap_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_4bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_8bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_16bpp_p_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_16bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_32bpp_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_32bpp_ = nullptr;

  vk::Pipeline prg_rbg_0_2w_bitmap_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_bitmap_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p1_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_0_2w_p2_32bpp_line_ = nullptr;

  vk::Pipeline prg_rbg_1_2w_bitmap_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_bitmap_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p1_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_1_2w_p2_32bpp_line_ = nullptr;

  vk::Pipeline prg_rbg_2_2w_bitmap_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_bitmap_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p1_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_2_2w_p2_32bpp_line_ = nullptr;

  vk::Pipeline prg_rbg_3_2w_bitmap_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_bitmap_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_4bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_8bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_16bpp_p_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_16bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p1_32bpp_line_ = nullptr;
  vk::Pipeline prg_rbg_3_2w_p2_32bpp_line_ = nullptr;


};
