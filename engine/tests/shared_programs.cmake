# Lets the program compile each program for the card only once: tests/shared_programs.hpp. The functions here are the ones that it stands before.
function(engine_share_programs program)
  foreach(function CreateGPUShader CreateGPUGraphicsPipeline CreateGPUComputePipeline ReleaseGPUShader ReleaseGPUGraphicsPipeline ReleaseGPUComputePipeline DestroyGPUDevice
          BindGPUGraphicsPipeline BindGPUComputePipeline)
    target_link_options(${program} PRIVATE -Wl,--wrap=SDL_${function})
  endforeach()
endfunction()
