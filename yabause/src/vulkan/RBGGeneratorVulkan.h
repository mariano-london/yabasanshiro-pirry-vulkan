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

  /* Diagnostic (2026-12-01, LOGGING ONLY, zero behavior change): measures how often consecutive
     update() calls have IDENTICAL rotation parameters and VRAM dirty state, to see whether a future
     skip-cache (reuse the last RBG0 output texture instead of re-dispatching) would actually fire often
     enough to matter, before building it. Deliberately does NOT touch dispatch, fences, buffers, or the
     descriptor set -- this is pure observation on top of the known-good fixY source, specifically to
     avoid the class of real-hardware resource-lifetime hazard that broke fixAB and fixAC (both touched
     the dispatch/sync machinery itself; this does not). Per-instance, same reasoning as vramUploadedSeq_
     above (two RBGGeneratorVulkan instances, one per frame set, must not share "what changed" state). */
  vdp2rotationparameter_struct diagLastParaA_{};
  vdp2rotationparameter_struct diagLastParaB_{};
  uint32_t diagLastVramSeq_[128] = {};
  bool diagFirstCall_ = true;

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
