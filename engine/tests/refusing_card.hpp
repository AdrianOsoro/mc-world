// A graphics card that refuses what the test wants it to refuse. SDL cannot be made to fail, so the linker puts the functions below
// between it and the engine. For one source file of a program, which refusing_card.cmake links:
//
//   calls = 0, fail_at = 57;   // the call number 57 is refused, and all that come after it if for_ever is true
#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <string>
#include <string_view>
#include <thread>

#include "engine/tests/shared_programs.hpp"

namespace {

int calls = 0, fail_at = -1;  // which call is refused, counted from 0
int fail_many = 1;            // and how many with it, one after another
int pictures_taken = 0;       // by the card, without a refusal
// CardWatch waits for the card in threads of its own. When they ask is chance, so they are not counted among the others: then
// call 57 is the same one in every game.
const std::thread::id drawing_thread = std::this_thread::get_id();
std::atomic<int> watch_calls = 0;
std::atomic<bool> watch_refused = false;
bool for_ever = false;        // and all after it
std::string last_refused;
constexpr Uint32 kLarge = 64U << 20;  // bytes of the buffers that hold many meshes
int large_left = -1;                  // how many of those the card has room for; below 0: any number
bool meshes_refused = false;          // one of those was the call that was refused

SDL_GPUSampleCount most_samples = SDL_GPU_SAMPLECOUNT_8;  // that the card can do for a pixel. To ask for it is no call that is counted

bool knows_packed = true;  // pictures of blocks. This is no call that is counted either
bool is_packed(SDL_GPUTextureFormat format) { return format == SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM || format == SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB || format == SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM || format == SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM; }

bool refuse(const char* name) {
    if (std::this_thread::get_id() != drawing_thread) {
        ++watch_calls;
        if (watch_refused) {
            SDL_SetError("the test refuses %s to a thread that watches", name);
        }
        return watch_refused;
    }
    const int call = calls++;
    if (fail_at < 0 || call < fail_at || (call >= fail_at + fail_many && !for_ever)) {
        pictures_taken += std::string_view(name) == "SDL_SubmitGPUCommandBufferAndAcquireFence" ? 1 : 0;
        return false;
    }
    if (call == fail_at) {
        last_refused = name;
        watch_refused = for_ever;  // a lost card is lost for all
    }
    SDL_SetError("the test refuses %s", name);
    return true;
}
bool refuse_buffer(Uint32 bytes) {
    if (bytes >= kLarge && large_left == 0) {
        SDL_SetError("the test's card is full");
        return true;
    }
    if (refuse("SDL_CreateGPUBuffer")) {
        meshes_refused = meshes_refused || bytes >= kLarge;
        return true;
    }
    large_left -= bytes >= kLarge && large_left > 0 ? 1 : 0;
    return false;
}

}  // namespace

// Before the call: nothing is made. A test that lets a command buffer or a texture come into being and then says it had not
// would lose it itself.
#define REFUSE_IF(condition, Result, name, parameters, arguments) \
    extern "C" Result __real_##name parameters;                  \
    extern "C" Result __wrap_##name parameters;                  \
    extern "C" Result __wrap_##name parameters { return (condition) ? static_cast<Result>(0) : __real_##name arguments; }
#define REFUSE_BEFORE(Result, name, parameters, arguments) REFUSE_IF(refuse(#name), Result, name, parameters, arguments)
// After it: the card did it, or at least it was handed in, and only the answer is bad.
#define REFUSE_AFTER(Result, name, parameters, arguments) \
    extern "C" Result __real_##name parameters;           \
    extern "C" Result __wrap_##name parameters;           \
    extern "C" Result __wrap_##name parameters {          \
        const Result out = __real_##name arguments;       \
        return refuse(#name) ? static_cast<Result>(0) : out;            \
    }
// What the card does may have been done before: shared_programs.hpp.
#define REFUSE_PROGRAM(Program, name, Info)                                                       \
    extern "C" Program* __wrap_SDL_##name(SDL_GPUDevice* device, const Info* info);                \
    extern "C" Program* __wrap_SDL_##name(SDL_GPUDevice* device, const Info* info) { return refuse("SDL_" #name) ? nullptr : shared_##name(device, info); }

REFUSE_IF(count > most_samples, bool, SDL_GPUTextureSupportsSampleCount, (SDL_GPUDevice * device, SDL_GPUTextureFormat format, SDL_GPUSampleCount count), (device, format, count))
REFUSE_IF(!knows_packed && is_packed(format), bool, SDL_GPUTextureSupportsFormat, (SDL_GPUDevice * device, SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage), (device, format, type, usage))
REFUSE_BEFORE(bool, SDL_InitSubSystem, (SDL_InitFlags flags), (flags))
REFUSE_BEFORE(SDL_GPUDevice*, SDL_CreateGPUDeviceWithProperties, (SDL_PropertiesID wishes), (wishes))
REFUSE_BEFORE(SDL_Window*, SDL_CreateWindow, (const char* title, int w, int h, SDL_WindowFlags flags), (title, w, h, flags))
REFUSE_BEFORE(bool, SDL_ClaimWindowForGPUDevice, (SDL_GPUDevice * device, SDL_Window* window), (device, window))
REFUSE_IF(refuse_buffer(info->size), SDL_GPUBuffer*, SDL_CreateGPUBuffer, (SDL_GPUDevice * device, const SDL_GPUBufferCreateInfo* info), (device, info))
REFUSE_BEFORE(SDL_PropertiesID, SDL_CreateProperties, (), ())
REFUSE_BEFORE(SDL_GPURenderPass*, SDL_BeginGPURenderPass,
              (SDL_GPUCommandBuffer * buffer, const SDL_GPUColorTargetInfo* colours, Uint32 count, const SDL_GPUDepthStencilTargetInfo* depth), (buffer, colours, count, depth))
REFUSE_BEFORE(SDL_GPUCopyPass*, SDL_BeginGPUCopyPass, (SDL_GPUCommandBuffer * buffer), (buffer))
REFUSE_BEFORE(SDL_GPUTexture*, SDL_CreateGPUTexture, (SDL_GPUDevice * device, const SDL_GPUTextureCreateInfo* info), (device, info))
REFUSE_BEFORE(SDL_GPUTransferBuffer*, SDL_CreateGPUTransferBuffer, (SDL_GPUDevice * device, const SDL_GPUTransferBufferCreateInfo* info), (device, info))
REFUSE_PROGRAM(SDL_GPUShader, CreateGPUShader, SDL_GPUShaderCreateInfo)
REFUSE_BEFORE(SDL_GPUSampler*, SDL_CreateGPUSampler, (SDL_GPUDevice * device, const SDL_GPUSamplerCreateInfo* info), (device, info))
REFUSE_PROGRAM(SDL_GPUGraphicsPipeline, CreateGPUGraphicsPipeline, SDL_GPUGraphicsPipelineCreateInfo)
REFUSE_PROGRAM(SDL_GPUComputePipeline, CreateGPUComputePipeline, SDL_GPUComputePipelineCreateInfo)
REFUSE_BEFORE(SDL_GPUComputePass*, SDL_BeginGPUComputePass,
              (SDL_GPUCommandBuffer * buffer, const SDL_GPUStorageTextureReadWriteBinding* textures, Uint32 of_textures, const SDL_GPUStorageBufferReadWriteBinding* buffers, Uint32 of_buffers),
              (buffer, textures, of_textures, buffers, of_buffers))
REFUSE_BEFORE(void*, SDL_MapGPUTransferBuffer, (SDL_GPUDevice * device, SDL_GPUTransferBuffer* buffer, bool cycle), (device, buffer, cycle))
REFUSE_BEFORE(SDL_GPUCommandBuffer*, SDL_AcquireGPUCommandBuffer, (SDL_GPUDevice * device), (device))
REFUSE_BEFORE(bool, SDL_WaitAndAcquireGPUSwapchainTexture, (SDL_GPUCommandBuffer * buffer, SDL_Window* window, SDL_GPUTexture** texture, Uint32* w, Uint32* h),
              (buffer, window, texture, w, h))
REFUSE_AFTER(bool, SDL_SubmitGPUCommandBuffer, (SDL_GPUCommandBuffer * buffer), (buffer))
REFUSE_AFTER(bool, SDL_WaitForGPUIdle, (SDL_GPUDevice * device), (device))
REFUSE_AFTER(bool, SDL_WaitForGPUFences, (SDL_GPUDevice * device, bool all, SDL_GPUFence* const* fences, Uint32 count), (device, all, fences, count))

extern "C" SDL_GPUFence* __real_SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer* buffer);
extern "C" SDL_GPUFence* __wrap_SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer* buffer);
extern "C" SDL_GPUFence* __wrap_SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer* buffer) {
    if (refuse("SDL_SubmitGPUCommandBufferAndAcquireFence")) {
        __real_SDL_SubmitGPUCommandBuffer(buffer);  // or the fence would be lost
        return nullptr;
    }
    return __real_SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
}
