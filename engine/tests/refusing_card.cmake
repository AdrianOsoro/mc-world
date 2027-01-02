include(${CMAKE_CURRENT_LIST_DIR}/shared_programs.cmake)
# Lets the program refuse what the engine asks of SDL: tests/refusing_card.hpp. The functions here are the ones that it stands before.
function(engine_refuse_card program)
  engine_share_programs(${program})
  foreach(function InitSubSystem CreateGPUDeviceWithProperties CreateWindow ClaimWindowForGPUDevice CreateProperties CreateGPUBuffer CreateGPUTexture CreateGPUTransferBuffer
          CreateGPUSampler BeginGPUComputePass MapGPUTransferBuffer AcquireGPUCommandBuffer BeginGPURenderPass BeginGPUCopyPass WaitAndAcquireGPUSwapchainTexture
          SubmitGPUCommandBuffer SubmitGPUCommandBufferAndAcquireFence WaitForGPUIdle WaitForGPUFences GPUTextureSupportsSampleCount GPUTextureSupportsFormat)
    target_link_options(${program} PRIVATE -Wl,--wrap=SDL_${function})
  endforeach()
endfunction()
