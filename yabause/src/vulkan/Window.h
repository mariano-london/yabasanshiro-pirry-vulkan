/* -----------------------------------------------------
This source code is public domain ( CC0 )
The code is provided as-is without limitations, requirements and responsibilities.
Creators and contributors to this source code are provided as a token of appreciation
and no one associated with this source code can be held responsible for any possible
damages or losses of any kind.

Original file creator:  Niko Kauppi (Code maintenance)
Contributors:
Teagan Chouinard (GLFW)
----------------------------------------------------- */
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

#include "ZeroAlloc.h"
#include "Platform.h"

#include <vector>
#include <string>

class Renderer;

class Window
{
public:
  YABA_ZERO_NEW
private:
public:
  Window(Renderer * renderer, uint32_t size_x, uint32_t size_y, std::string name, void * nativeWindow);
  ~Window();

  void Close();
  bool Update();

  int								BeginRender();
  void								EndRender(std::vector<VkSemaphore> wait_semaphores);
  void								RecordPresentTransition(VkCommandBuffer cmd);
  /* Call before vkCmdBeginRenderPass with GetVulkanKeepRenderPass(): fixes up the active swapchain image's real
     layout if a present left it at PRESENT_SRC_KHR and no main pass has run yet this frame (see
     _swapchain_image_layout). No-op (no barrier) when the tracked layout is already COLOR_ATTACHMENT_OPTIMAL. */
  void								EnsureSwapchainColorAttachment(VkCommandBuffer cmd);
  /* Call right after vkCmdEndRenderPass for the MAIN (non-keep) pass: its finalLayout guarantees
     COLOR_ATTACHMENT_OPTIMAL regardless of what the image held before, so the tracked state must follow. */
  void								MarkSwapchainColorAttachment();

  VkRenderPass	 GetVulkanRenderPass();
  VkRenderPass   GetVulkanKeepRenderPass();
  VkFramebuffer						GetVulkanActiveFramebuffer();
  VkExtent2D							GetVulkanSurfaceSize();
  VkSwapchainKHR getSwapChain() { return _swapchain; }
  uint32_t     GetFrameBufferCount() { return _swapchain_image_count; }
  VkImageView getDepthStencilImageView() { return _depth_stencil_image_view; }

  VkImage getCurrentImage() {
    return _swapchain_images[_active_swapchain_image_id];
  }
  VkFormat getColorFormat() {
    return _surface_format.format;
  }
#if defined(__ANDROID__)  
  void setNativeWindow(void * nativeWindow) {
    window = (ANativeWindow*)nativeWindow;
  }
  ANativeWindow*             window;
#else
  void setNativeWindow(void * nativeWindow) { }
#if BUILD_USE_GLFW
  /* Only meaningful on the GLFW backend; the SDL and VK_KHR_display backends
     have no GLFWwindow type available at all. */
  GLFWwindow * getWindowHandle() { return _glfw_window; }
#endif
#endif

  void resize(int width, int height);
  void cleanupSwapChain();

private:
  void								_InitOSWindow();
  void								_DeInitOSWindow();
  void								_UpdateOSWindow();
  void								_InitOSSurface();

  void								_InitSurface();
  void								_DeInitSurface();

  void								_InitSwapchain();
  void								_DeInitSwapchain();

  void								_InitSwapchainImages();
  void								_DeInitSwapchainImages();

  void								_InitDepthStencilImage();
  void								_DeInitDepthStencilImage();

  void								_InitRenderPass();
  void								_DeInitRenderPass();

  void								_InitFramebuffers();
  void								_DeInitFramebuffers();

  void								_InitSynchronizations();
  void								_DeInitSynchronizations();

  Renderer						*	_renderer = nullptr;

  VkSurfaceKHR						_surface = VK_NULL_HANDLE;
  VkSwapchainKHR						_swapchain = VK_NULL_HANDLE;
  VkRenderPass						_render_pass = VK_NULL_HANDLE;
  VkRenderPass				   _render_pass_keep = VK_NULL_HANDLE;

  uint32_t							_surface_size_x = 512;
  uint32_t							_surface_size_y = 512;
  std::string							_window_name;
  uint32_t							_swapchain_image_count = 2;
  uint32_t							_active_swapchain_image_id = UINT32_MAX;

  VkFence								_swapchain_image_available = VK_NULL_HANDLE;

  std::vector<VkImage>				_swapchain_images;
  std::vector<VkImageView>			_swapchain_image_views;
  std::vector<VkFramebuffer>			_framebuffers;

  /* Real, tracked layout of each swapchain image (VERSION-1.1-GOALS.txt item 16): the "keep" render pass
     (initialLayout = COLOR_ATTACHMENT_OPTIMAL, LOAD) assumes the image is already in that layout, which is only
     true if the main (CLEAR) pass ran earlier THIS frame. A "keep"-only pass -- e.g. renderWithLineEffectToMainTarget
     during a scene-transition effect, confirmed by GPUAV correlating VUID-vkCmdDraw-None-09600 with VdpPipelinePerLine
     -- can be the first thing to touch the image after a present, when it is still PRESENT_SRC_KHR. Initialised to
     COLOR_ATTACHMENT_OPTIMAL in _InitSwapchainImages() (matches the warm-up barrier there); kept current by
     EnsureSwapchainColorAttachment() (called before any "keep" pass begin) and by RecordPresentTransition(). */
  std::vector<VkImageLayout>			_swapchain_image_layout;

  VkImage								_depth_stencil_image = VK_NULL_HANDLE;
  VkDeviceMemory						_depth_stencil_image_memory = VK_NULL_HANDLE;
  VkImageView							_depth_stencil_image_view = VK_NULL_HANDLE;

  VkSurfaceFormatKHR					_surface_format = {};
  VkSurfaceCapabilitiesKHR			_surface_capabilities = {};

  VkFormat							_depth_stencil_format = VK_FORMAT_UNDEFINED;
  bool								_stencil_available = false;

  bool								_window_should_run = true;

  /* Frame dump (instrumentation, off unless YABA_VK_FRAMEDUMP=N is set):
     writes every Nth presented frame as a PPM into YABA_VK_FRAMEDUMP_DIR. */
  int								_fd_every = 0;
  bool								_fd_usage_ok = false;
  uint64_t							_fd_frame = 0;
  VkCommandPool						_fd_pool = VK_NULL_HANDLE;
  VkBuffer							_fd_buf = VK_NULL_HANDLE;
  VkDeviceMemory					_fd_mem = VK_NULL_HANDLE;
  VkSemaphore						_fd_sem = VK_NULL_HANDLE;
  VkFence							_fd_fence = VK_NULL_HANDLE;
  VkDeviceSize						_fd_size = 0;
  bool								_DumpFrame(const std::vector<VkSemaphore> & wait_semaphores);
  void								_DeInitFrameDump();

  /* Auto-detect mode (YABA_VK_FRAMEDUMP_AUTO=1): readback + a cheap 8x8-grid brightness signature run
     EVERY frame (no file I/O), looking for a "flash and revert" pattern -- one frame whose signature
     jumps far from its neighbours and then returns close to where it was two frames back. On a hit, the
     last FD_RING raw frames (already sitting in a small fixed-size ring, continuously overwritten) are
     written out once a few more frames of after-context have been captured. Disk writes only happen on
     an actual detection, so a clean run costs zero file I/O -- unlike YABA_VK_FRAMEDUMP=N, which can miss
     a flash that lasts only a few frames, or (at N=1) tanks fps by writing every single frame. */
  static const int FD_RING = 12;
  static const int FD_GRID = 64;   /* 8x8 */
  bool								_fd_auto = false;
  unsigned int						_fd_thresh = 40;   /* per-cell avg-brightness-units; tune via YABA_VK_FRAMEDUMP_THRESH */
  /* The full-resolution GPU readback + fence round trip was measured CHEAP on the rig (lavapipe, a
     software rasterizer sharing CPU/RAM) but crushed real Mali-G52 hardware to ~3-5 fps even run every
     frame -- the rig cannot predict this cost at all, it is real-hardware-only. _fd_stride (default 1,
     i.e. every frame) lets the readback run only every Nth frame instead, to find a rate that is both
     affordable AND dense enough to still likely catch a flash that lasts only a few frames. Tune via
     YABA_VK_FRAMEDUMP_STRIDE. */
  unsigned int						_fd_stride = 1;
  std::vector<std::vector<unsigned char>>	_fd_ring_raw;   /* FD_RING slots, each w*h*3 RGB bytes */
  std::vector<uint64_t>				_fd_ring_frameno;   /* which _fd_frame each ring slot holds */
  int								_fd_ring_pos = 0;
  bool								_fd_ring_full = false;
  uint32_t							_fd_sig[3][FD_GRID] = {};   /* [0]=two frames back, [1]=one frame back, [2]=current */
  int								_fd_pending_flush = -1;   /* >=0: frames left to capture before writing the ring */
  int								_fd_event_n = 0;
  uint64_t							_fd_cooldown_until = 0;
  bool								_DumpFrameAuto(const std::vector<VkSemaphore> & wait_semaphores);
  void								_FdComputeSignatureAndStore(const void * mapped, uint32_t w, uint32_t h, int ring_slot);
  void								_FdWriteRing(uint32_t w, uint32_t h);
  void								_FdWritePPM(const unsigned char * rgb, uint32_t w, uint32_t h, const char * name);


#if USE_FRAMEWORK_GLFW
  GLFWwindow						*	_glfw_window = nullptr;
#elif VK_USE_PLATFORM_WIN32_KHR
  HINSTANCE							_win32_instance = NULL;
  HWND								_win32_window = NULL;
  std::string							_win32_class_name;
  static uint64_t						_win32_class_id_counter;
#elif VK_USE_PLATFORM_XCB_KHR
  xcb_connection_t				*	_xcb_connection = nullptr;
  xcb_screen_t					*	_xcb_screen = nullptr;
  xcb_window_t						_xcb_window = 0;
  xcb_intern_atom_reply_t			*	_xcb_atom_window_reply = nullptr;
#endif
};
