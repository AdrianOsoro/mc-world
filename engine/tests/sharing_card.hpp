// shared_programs.hpp for tests that refuse nothing. The others have it from refusing_card.hpp.
#pragma once

#include "engine/tests/shared_programs.hpp"

extern "C" {
SDL_GPUShader* __wrap_SDL_CreateGPUShader(SDL_GPUDevice* device, const SDL_GPUShaderCreateInfo* info);
SDL_GPUGraphicsPipeline* __wrap_SDL_CreateGPUGraphicsPipeline(SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo* info);
SDL_GPUComputePipeline* __wrap_SDL_CreateGPUComputePipeline(SDL_GPUDevice* device, const SDL_GPUComputePipelineCreateInfo* info);

SDL_GPUShader* __wrap_SDL_CreateGPUShader(SDL_GPUDevice* device, const SDL_GPUShaderCreateInfo* info) { return shared_CreateGPUShader(device, info); }
SDL_GPUGraphicsPipeline* __wrap_SDL_CreateGPUGraphicsPipeline(SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo* info) { return shared_CreateGPUGraphicsPipeline(device, info); }
SDL_GPUComputePipeline* __wrap_SDL_CreateGPUComputePipeline(SDL_GPUDevice* device, const SDL_GPUComputePipelineCreateInfo* info) { return shared_CreateGPUComputePipeline(device, info); }
}
