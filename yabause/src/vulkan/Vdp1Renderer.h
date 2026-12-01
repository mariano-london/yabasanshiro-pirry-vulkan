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
#include <pthread.h>
#include "GpuTimer.h"
#include "ZeroAlloc.h"
#include "vidshared.h"
#include "debug.h"
#include "vdp2.h"
#include "yabause.h"
#include "ygl.h"
#include "yui.h"
#include "frameprofile.h"
}

#include "VulkanScene.h"
class VIDVulkan;
class TextureManager;
class VertexManager;
class CharTexture;
class TextureCache;
class VdpPipelineFactory;
class VdpPipeline;

#include <vector>  
using std::vector;

class Vdp1Renderer {
public:
  YABA_ZERO_NEW
private:


  // Framebuffer for offscreen rendering
  struct FrameBufferAttachment {
    VkImage image;
    VkDeviceMemory mem;
    VkImageView view;
    VkSemaphore _render_complete_semaphore;
    bool updated;
    bool readed;
  };
  struct OffscreenPass {
    int32_t width, height;
    VkFramebuffer frameBuffer[2];
    FrameBufferAttachment color[2], depth;
    VkRenderPass renderPass;
    VkSampler sampler;
    VkDescriptorImageInfo descriptor;
  } offscreenPass = {};   /* value-initialised: renderPass etc. are tested against VK_NULL_HANDLE */

  struct vdp1Ubo {
    glm::mat4 model;
    glm::vec2 texsize;
    int u_fbowidth;
    int u_fbohegiht;
    float TessLevelInner;
    float TessLevelOuter;
  };

public:
  void flushPending() { completePending(); }   /* both sets: nothing of this renderer is in flight afterwards */
  void setDeferred(bool d) { deferVdp1 = d; if (d && !vdual) createAltSet(); }   /* two frames in flight: see completePending() */
  int GetReadFrame() const { return readframe; }   /* diagnostic (Sega Rally flash hunt) */
  int GetVcur() const { return vcur; }

  Vdp1Renderer(int width, int height, VIDVulkan * vulkan);
  ~Vdp1Renderer();

  void setUp();

  bool updated = false;

  Vdp2 * fixVdp2Regs = NULL;
  float vdp1wratio = 1.0f;
  float vdp1hratio = 1.0f;

  void drawStart(void);
  void drawEnd(void);
  void NormalSpriteDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void ScaledSpriteDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void DistortedSpriteDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void PolygonDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void PolylineDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void LineDraw(u8 * ram, Vdp1 * regs, u8 * back_framebuffer);
  void UserClipping(u8 * ram, Vdp1 * regs);
  void SystemClipping(u8 * ram, Vdp1 * regs);
  void LocalCoordinate(u8 * ram, Vdp1 * regs);

  void erase();
  void change();

  void setTextureRatio(int vdp2widthratio, int vdp2heightratio);

  VkImageView getFrameBufferImage() {
    { static long lo=-2,hi=-2; if(lo==-2){const char*e=getenv("YABA_VK_LAYERDUMP"); if(e&&sscanf(e,"%ld,%ld",&lo,&hi)==2){}else{lo=hi=-1;}}
      long fc = getFrameBufferImageFrameCount();   /* VIDVulkan is an incomplete type here; the real body is in Vdp1Renderer.cpp */
      if(lo>=0 && fc>=lo && fc<=hi){
        fprintf(stderr,"GETFBIMG frame=%ld readframe=%d cpuWriteCount[readframe]=%d image=%p view=%p\n",
          fc, readframe, cpuFramebufferWriteCount[readframe],
          (void*)offscreenPass.color[readframe].image, (void*)offscreenPass.color[readframe].view); fflush(stderr);
      } }
    blitCpuWrittenFramebuffer(readframe);
    logFrameBufferAlpha();
    return offscreenPass.color[readframe].view;
  }
  long getFrameBufferImageFrameCount();
  void logFrameBufferAlpha();
  VkSemaphore getFrameBufferSem() {
    if (offscreenPass.color[readframe].updated) {
      offscreenPass.color[readframe].updated = false;
      return offscreenPass.color[readframe]._render_complete_semaphore;
    }
    else {
      return VK_NULL_HANDLE;
    }
  }

  void changeResolution(int width, int height);
  void setVdp2Resolution(int width, int height) {
    vdp2Width = width;
    vdp2Height = height;
  }

  void readFrameBuffer(u32 type, u32 addr, void * out);

  void writeFrameBuffer(u32 type, u32 addr, u32 val);

  int getMsbShadowCount() {
    return msbShadowCount[readframe];
  }

  void setPolygonMode(POLYGONMODE p) {
    proygonMode = p;
  }

protected:

  VIDVulkan * vulkan;
  YabaGpuTimer gpuTimer;   /* GPU time of the offscreen pass (instrumentation) */

  /* Deferred completion (two frames in flight, YABA_VK_DEFER): the offscreen draw and the erase of a VDP1 frame are submitted without waiting.
     Everything they use (atlas staging, vertex buffers, command pool, uniform buffers, the CPU-written framebuffer staging) is only touched again
     by the next drawStart() or by the CPU-facing framebuffer accessors, which call completePending() first. The GPU executes in queue order, so
     the VDP2 scene that reads the result needs no fence of its own. */
  /* Two sets of the resources a VDP1 frame rewrites (atlas + vertex buffers, pipeline pool, command pool, uniform buffers, the erase pipeline's
     descriptor), used alternately from drawStart(). The members always belong to the CURRENT set; saveSet/loadSet copy them to and from the slot.
     Frame N+1 can then start on the CPU while the GPU still executes frame N, and the fences are waited two frames later (YABA_VK_DEFER). */
  struct Vdp1Set {
    TextureManager * tm = nullptr; VertexManager * vm = nullptr; VdpPipelineFactory * factory = nullptr;
    VkCommandPool pool = VK_NULL_HANDLE; std::vector<VkCommandBuffer> cbs; uint32_t curCb = 0;
    VkBuffer uniformBuffer = VK_NULL_HANDLE; VkDeviceMemory uniformBufferMemory = VK_NULL_HANDLE;
    vector<VdpPipeline*> pipes; VdpPipeline * current = nullptr;
    YabaGpuTimer timer;
    VkBuffer vertexBuffer = VK_NULL_HANDLE; VkDeviceMemory vertexBufferMemory = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE; VkDeviceMemory indexBufferMemory = VK_NULL_HANDLE;
    VkBuffer clearUniformBuffer = VK_NULL_HANDLE; VkDeviceMemory clearUniformBufferMemory = VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE; VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE; VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    VkShaderModule vertShaderModule = VK_NULL_HANDLE, fragShaderModule = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE; VkPipeline graphicsPipeline = VK_NULL_HANDLE;
    VkFence pendingOffscreen = VK_NULL_HANDLE, pendingErase = VK_NULL_HANDLE; bool pendingMerge = false;
  };
  Vdp1Set vsets[2];
  int vcur = 0;
  bool vdual = false;
  void saveSet(Vdp1Set & s);
  void loadSet(const Vdp1Set & s);
  void createAltSet();
  void selectNextSet();
  void completeCurrent();   /* the current set's deferred submits */
  VkFence pendingOffscreen = VK_NULL_HANDLE;
  VkFence pendingErase = VK_NULL_HANDLE;
  bool pendingMergeUpload = false;
  bool deferVdp1 = false;
  pthread_mutex_t pendingMutex = PTHREAD_MUTEX_INITIALIZER;   /* a plain pthread mutex: this header is included inside extern "C" blocks */
  void completePending();
  TextureManager * tm;
  VertexManager  * vm;
  VdpPipelineFactory * pipleLineFactory;

  int readframe = 0;
  int drawframe = 1;
  /* True once drawEnd() has produced real content for this slot during its CURRENT tenure as drawframe;
     change() resets the newly-promoted slot's flag to false right after the swap, so it demands a fresh
     draw before that slot can be shown again. Do NOT set this from erase() -- this codebase is single
     CPU-threaded (confirmed 2026-12-01: no std::thread/pthread_create in vulkan/ or retro_arena/; "deferred"
     submits are GPU-fence async only, awaited later via completeCurrent()/completePending(), not a second
     CPU thread), and vdp2.cpp's Vdp2HBlankOUT calls erase() immediately before change() in the SAME
     VBlank-OUT event, every time both fire -- an erase()-driven flag would always be freshly false right
     when change() checks it, regardless of whether a draw happened earlier in the frame (an earlier,
     wrongly-threaded version of this fix was tried and reverted because of exactly that). change() itself
     is driven by the game's own swap_frame_buffer flag via a FIFO (consumed every VBlank-OUT regardless of
     whether THIS video frame had a VDP1 draw dispatch -- that side is separately gated on vdp1_clock>0 and
     can legitimately skip a frame); when the FIFO is empty it falls back to the live swap flag, which can
     still be set on a frame with no fresh draw. Letting that swap through makes drawframe (erased, never
     redrawn this cycle) the new readframe -- the repeatable one-frame "sky-only" dropout on Sega Rally
     found 2026-12-01. hasDrawn[] lets change() refuse a swap that would expose a buffer nothing has drawn
     into since it became the back buffer; the previous (still valid) readframe just stays on screen one
     cycle longer instead. */
  bool hasDrawn[2] = { true, true };

  VdpPipeline *currentPipeLine = nullptr;

  VkBuffer _uniformBuffer;
  VkDeviceMemory _uniformBufferMemory;

  vector<VdpPipeline*> piplelines;

  void createCommandPool();
  VkCommandPool _command_pool = VK_NULL_HANDLE;
  std::vector<VkCommandBuffer> _command_buffers;
  uint32_t _current_command_buffer = 0;

  VkCommandBuffer getNextCommandBuffer() {
    VkCommandBuffer rtn = _command_buffers[_current_command_buffer];
    _current_command_buffer += 1;
    if (_current_command_buffer >= _command_buffers.size()) {
      _current_command_buffer = 0;
    }
    return rtn;
  }

  uint32_t _current_frame = 0;

  

  VkSubmitInfo submitInfo;

  s16 localX;
  s16 localY;

  void createUniformBuffer();
  void prepareOffscreen();
  void initVdp1Layouts();
  VkFormat vdp1DepthFormat = VK_FORMAT_UNDEFINED;

  int width;
  int height;
  int vdp2Width;
  int vdp2Height;

  void readPriority(vdp1cmd_struct *cmd, int * priority, int * colorcl, int * normal_shadow);
  void readTexture(vdp1cmd_struct *cmd, YglSprite *sprite, CharTexture *texture);
  u32 readPolygonColor(vdp1cmd_struct *cmd);

  int genPolygon(YglSprite * input, CharTexture * output, float * colors, TextureCache * c, int cash_flg);

  void makeLinePolygon(s16 *v1, s16 *v2, float *outv);

  void genClearPipeline();

  struct ClearUbo {
    glm::vec4 clearColor;
  } clearUbo;


  std::string get_shader_header() {
#if defined(ANDROID)
    return "#version 310 es\n precision highp float; \n precision highp int;\n";
#else
    return "#version 450\n";
#endif
  }


  VkBuffer _vertexBuffer;
  VkDeviceMemory _vertexBufferMemory;
  VkBuffer _indexBuffer;
  VkDeviceMemory _indexBufferMemory;
  VkBuffer _clearUniformBuffer;
  VkDeviceMemory _clearUniformBufferMemory;
  VkDescriptorSet _descriptorSet;
  VkDescriptorSetLayout _descriptorSetLayout;
  VkDescriptorPool _descriptorPool;
  VkShaderModule _vertShaderModule;
  VkShaderModule _fragShaderModule;
  VkPipelineLayout _pipelineLayout;
  VkPipeline _graphicsPipeline;

  Vdp2 baseVdp2Regs;
  void * frameBuffer;

  VkImage dstDeviceImage = VK_NULL_HANDLE;
  VkDeviceMemory dstDeviceImageMemory = VK_NULL_HANDLE;
  VkImage dstImage = VK_NULL_HANDLE;
  VkDeviceMemory dstImageMemory = VK_NULL_HANDLE;
  int dstWidth = -1;
  int dstHeight = -1;

  int cpuFramebufferWriteCount[2];
  uint32_t * cpuWriteBuffer = nullptr;
  int cpuWidth = -1;
  int cpuHeight = -1;

  VkImage writeDeviceImage = VK_NULL_HANDLE;
  VkDeviceMemory writeDeviceImageMemory = VK_NULL_HANDLE;
  VkImage writeImage = VK_NULL_HANDLE;
  VkDeviceMemory writeImageMemory = VK_NULL_HANDLE;
  int writeWidth = -1;
  int writeHeight = -1;

  void blitCpuWrittenFramebuffer(int target);

  int msbShadowCount[2] = {};

  POLYGONMODE proygonMode = PERSPECTIVE_CORRECTION;

};
