// Compiles each program for the graphics card once, however many painters and renderers a test makes on one card. ACO_DEBUG=force-waitcnt, which some tests
// have to set (see card_views_test.cpp), also turns off the driver's own memory of what it has compiled, and then each painter takes three seconds of nothing
// else. What is the same to the last byte is handed out again and counted, and when the card is closed all of it must have been given back.
//
// What is given back stays there until the card is closed, so Vulkan's own checks no longer notice if it is used afterwards. They are made here
// instead: nothing may be bound, and no pipeline made from a shader, that all have given back. But while another painter still has the very same
// program, nobody notices. The tests that do not share (card_test, card_faults_test, card_levels_test and others) would.
//
// For one source file of a program, which shared_programs.cmake or refusing_card.cmake links:
//
//   share_programs = true;
#pragma once

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <utility>

#include "engine/tests/check.hpp"

namespace {

bool share_programs = false;
int programs_asked = 0, programs_made = 0;  // while they are shared

struct SharedProgram {
    void* program = nullptr;
    int users = 0;
    std::function<void()> give_back;
};
std::map<std::string, SharedProgram> shared_programs;  // by everything that the card was told about it
std::mutex shared_programs_lock;

// Writes down what a program is made from. Only for what has no gaps between its members: they may hold anything.
template <typename Thing>
void note(std::string& key, const Thing* things, std::size_t count) {
    key.append(reinterpret_cast<const char*>(&count), sizeof(count));
    if (count > 0) {
        key.append(reinterpret_cast<const char*>(things), count * sizeof(Thing));
    }
}
template <typename... Things>
void note_all(std::string& key, const Things&... things) {
    (note(key, &things, 1), ...);
}
void note_name(std::string& key, SDL_PropertiesID tags, const char* kind) {
    const std::string name = SDL_GetStringProperty(tags, kind, "");
    note(key, name.data(), name.size());
}

template <typename Program, typename Make, typename GiveBack>
Program* share_program(const std::string& key, const Make& make, const GiveBack& give_back) {
    const std::lock_guard alone(shared_programs_lock);
    ++programs_asked;
    SharedProgram& it = shared_programs[key];
    if (it.program == nullptr) {
        Program* const made = make();
        if (made == nullptr) {
            shared_programs.erase(key);
            return nullptr;
        }
        ++programs_made;
        it = {.program = made, .users = 0, .give_back = [give_back, made] { give_back(made); }};
    }
    ++it.users;
    return static_cast<Program*>(it.program);
}
bool was_shared(const void* program) {  // and now one fewer uses it
    const std::lock_guard alone(shared_programs_lock);
    for (auto& [key, it] : shared_programs) {
        if (it.program == program) {
            CHECK(it.users > 0);  // or it is given back twice
            --it.users;
            return true;
        }
    }
    return false;
}

void check_in_use(const void* program) {
    const std::lock_guard alone(shared_programs_lock);
    for (const auto& [key, it] : shared_programs) {
        CHECK(it.program != program || it.users > 0);  // or it is used after it was given back
    }
}

}  // namespace

extern "C" {
SDL_GPUShader* __real_SDL_CreateGPUShader(SDL_GPUDevice* device, const SDL_GPUShaderCreateInfo* info);
SDL_GPUGraphicsPipeline* __real_SDL_CreateGPUGraphicsPipeline(SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo* info);
SDL_GPUComputePipeline* __real_SDL_CreateGPUComputePipeline(SDL_GPUDevice* device, const SDL_GPUComputePipelineCreateInfo* info);
void __real_SDL_ReleaseGPUShader(SDL_GPUDevice* device, SDL_GPUShader* program);
void __real_SDL_ReleaseGPUGraphicsPipeline(SDL_GPUDevice* device, SDL_GPUGraphicsPipeline* program);
void __real_SDL_ReleaseGPUComputePipeline(SDL_GPUDevice* device, SDL_GPUComputePipeline* program);
void __real_SDL_DestroyGPUDevice(SDL_GPUDevice* device);
void __real_SDL_BindGPUGraphicsPipeline(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* program);
void __real_SDL_BindGPUComputePipeline(SDL_GPUComputePass* pass, SDL_GPUComputePipeline* program);
void __wrap_SDL_ReleaseGPUShader(SDL_GPUDevice* device, SDL_GPUShader* program);
void __wrap_SDL_ReleaseGPUGraphicsPipeline(SDL_GPUDevice* device, SDL_GPUGraphicsPipeline* program);
void __wrap_SDL_ReleaseGPUComputePipeline(SDL_GPUDevice* device, SDL_GPUComputePipeline* program);
void __wrap_SDL_DestroyGPUDevice(SDL_GPUDevice* device);
void __wrap_SDL_BindGPUGraphicsPipeline(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* program);
void __wrap_SDL_BindGPUComputePipeline(SDL_GPUComputePass* pass, SDL_GPUComputePipeline* program);

void __wrap_SDL_BindGPUGraphicsPipeline(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* program) {
    check_in_use(program);
    __real_SDL_BindGPUGraphicsPipeline(pass, program);
}
void __wrap_SDL_BindGPUComputePipeline(SDL_GPUComputePass* pass, SDL_GPUComputePipeline* program) {
    check_in_use(program);
    __real_SDL_BindGPUComputePipeline(pass, program);
}
void __wrap_SDL_ReleaseGPUShader(SDL_GPUDevice* device, SDL_GPUShader* program) {
    if (!was_shared(program)) {
        __real_SDL_ReleaseGPUShader(device, program);
    }
}
void __wrap_SDL_ReleaseGPUGraphicsPipeline(SDL_GPUDevice* device, SDL_GPUGraphicsPipeline* program) {
    if (!was_shared(program)) {
        __real_SDL_ReleaseGPUGraphicsPipeline(device, program);
    }
}
void __wrap_SDL_ReleaseGPUComputePipeline(SDL_GPUDevice* device, SDL_GPUComputePipeline* program) {
    if (!was_shared(program)) {
        __real_SDL_ReleaseGPUComputePipeline(device, program);
    }
}
void __wrap_SDL_DestroyGPUDevice(SDL_GPUDevice* device) {  // these tests open one card at a time
    for (const auto& [key, it] : shared_programs) {
        CHECK(it.users == 0);  // or the engine has lost one
        it.give_back();
    }
    shared_programs.clear();
    if (share_programs) {
        std::println("programs for the card: {} were asked for, {} compiled", programs_asked, programs_made);
    }
    __real_SDL_DestroyGPUDevice(device);
}
}

namespace {

SDL_GPUShader* shared_CreateGPUShader(SDL_GPUDevice* device, const SDL_GPUShaderCreateInfo* info) {
    const auto make = [&] { return __real_SDL_CreateGPUShader(device, info); };
    if (!share_programs) {
        return make();
    }
    std::string key = "shader";
    note(key, info->code, info->code_size);
    note(key, info->entrypoint, std::string(info->entrypoint).size());
    note_all(key, info->format, info->stage, info->num_samplers, info->num_storage_textures, info->num_storage_buffers, info->num_uniform_buffers);
    note_name(key, info->props, SDL_PROP_GPU_SHADER_CREATE_NAME_STRING);
    return share_program<SDL_GPUShader>(key, make, [device](SDL_GPUShader* made) { __real_SDL_ReleaseGPUShader(device, made); });
}
// The two shaders are told apart by where they lie: a shared one stays there until the card is closed.
SDL_GPUGraphicsPipeline* shared_CreateGPUGraphicsPipeline(SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo* info) {
    const auto make = [&] { return __real_SDL_CreateGPUGraphicsPipeline(device, info); };
    if (!share_programs) {
        return make();
    }
    check_in_use(info->vertex_shader);
    check_in_use(info->fragment_shader);
    std::string key = "pipeline";
    const SDL_GPUVertexInputState& corners = info->vertex_input_state;
    const SDL_GPUGraphicsPipelineTargetInfo& target = info->target_info;
    note_all(key, info->vertex_shader, info->fragment_shader, info->primitive_type, info->rasterizer_state, info->multisample_state, info->depth_stencil_state, target.depth_stencil_format, target.has_depth_stencil_target);
    note(key, corners.vertex_buffer_descriptions, corners.num_vertex_buffers);
    note(key, corners.vertex_attributes, corners.num_vertex_attributes);
    note(key, target.color_target_descriptions, target.num_color_targets);
    note_name(key, info->props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_NAME_STRING);
    return share_program<SDL_GPUGraphicsPipeline>(key, make, [device](SDL_GPUGraphicsPipeline* made) { __real_SDL_ReleaseGPUGraphicsPipeline(device, made); });
}
SDL_GPUComputePipeline* shared_CreateGPUComputePipeline(SDL_GPUDevice* device, const SDL_GPUComputePipelineCreateInfo* info) {
    const auto make = [&] { return __real_SDL_CreateGPUComputePipeline(device, info); };
    if (!share_programs) {
        return make();
    }
    std::string key = "computer";
    note(key, info->code, info->code_size);
    note(key, info->entrypoint, std::string(info->entrypoint).size());
    note_all(key, info->format, info->num_samplers, info->num_readonly_storage_textures, info->num_readonly_storage_buffers, info->num_readwrite_storage_textures, info->num_readwrite_storage_buffers,
             info->num_uniform_buffers, info->threadcount_x, info->threadcount_y, info->threadcount_z);
    note_name(key, info->props, SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NAME_STRING);
    return share_program<SDL_GPUComputePipeline>(key, make, [device](SDL_GPUComputePipeline* made) { __real_SDL_ReleaseGPUComputePipeline(device, made); });
}

}  // namespace
