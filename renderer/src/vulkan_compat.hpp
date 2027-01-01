#pragma once
// ==== vulkan 1.2 ==== (render/vulkan_mode.hpp) The renderer is written for Vulkan 1.3. VulkanRenderer::Impl derives from VulkanCompat,
// whose functions have Vulkan's own names, so a call in the renderer finds these first and reads as it always did. On a Vulkan 1.3 card
// each one is the driver's function and nothing else. On a 1.2 card it is the extension's, or the same work done with what Vulkan 1.2
// always has: render passes and framebuffers for dynamic rendering, Vulkan 1.0 barriers and submits for synchronization2.
#include "skate3/render/vulkan_mode.hpp"
#include "spirv_vulkan12.hpp"
#include <vulkan/vulkan.h>
#include <algorithm>
#include <compare>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace skate3::render {

// synchronization2's stages and accesses as Vulkan 1.0 has them: the low 32 bits mean the same in both, the later ones are parts of an
// older flag.
inline VkPipelineStageFlags stages_1_0(VkPipelineStageFlags2 stages) {
    auto out = static_cast<VkPipelineStageFlags>(stages & 0xFFFFFFFFull);
    if (stages & (VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_RESOLVE_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT | VK_PIPELINE_STAGE_2_CLEAR_BIT))
        out |= VK_PIPELINE_STAGE_TRANSFER_BIT;
    if (stages & (VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT)) out |= VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
    if (stages & VK_PIPELINE_STAGE_2_PRE_RASTERIZATION_SHADERS_BIT) out |= VK_PIPELINE_STAGE_VERTEX_SHADER_BIT;
    return out;
}
inline VkAccessFlags access_1_0(VkAccessFlags2 access) {
    auto out = static_cast<VkAccessFlags>(access & 0xFFFFFFFFull);
    if (access & (VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT)) out |= VK_ACCESS_SHADER_READ_BIT;
    if (access & VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) out |= VK_ACCESS_SHADER_WRITE_BIT;
    return out;
}

struct VulkanCompat {
    VulkanParts vulkan_parts;

    // ---- picking: what the card offers instead of 1.3. The extensions go into `extensions`; the result is the feature chain for
    // vkCreateDevice (it lives in this object). SKATE3_VULKAN_WITHOUT="VK_KHR_dynamic_rendering ..." (tests): as a card without them.
    // `broken_rendering`: without dynamic rendering, though the card offers it (dynamic_rendering_crashes).
    void* choose_vulkan_1_2(VkPhysicalDevice physical, VulkanMode mode, std::uint32_t api, std::vector<const char*>& extensions, bool broken_rendering) {
        struct Offer { const char* name; void* features; const VkBool32* on; };
        const Offer offers[] = {{VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME, &rendering_features, &rendering_features.dynamicRendering},
                                {VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME, &sync_features, &sync_features.synchronization2},
                                {VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME, &dynamic_state_features, &dynamic_state_features.extendedDynamicState},
                                {VK_EXT_SHADER_DEMOTE_TO_HELPER_INVOCATION_EXTENSION_NAME, &demote_features, &demote_features.shaderDemoteToHelperInvocation},
                                {VK_EXT_PIPELINE_CREATION_CACHE_CONTROL_EXTENSION_NAME, &cache_control_features, &cache_control_features.pipelineCreationCacheControl}};
        std::uint32_t n = 0;
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &n, nullptr);
        std::vector<VkExtensionProperties> available(n);
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &n, available.data());
        char* without = nullptr;
        std::size_t without_length = 0;
        _dupenv_s(&without, &without_length, "SKATE3_VULKAN_WITHOUT");
        VkPhysicalDeviceFeatures2 have{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        const auto chain = [](void*& head, void* features) { static_cast<VkBaseOutStructure*>(features)->pNext = static_cast<VkBaseOutStructure*>(head); head = features; };
        for (const Offer& o : offers)
            for (const auto& e : available)
                if (std::strcmp(e.extensionName, o.name) == 0 && !(without && std::strstr(without, o.name)) && !(broken_rendering && o.features == &rendering_features))
                    chain(have.pNext, o.features);
        std::free(without);
        vkGetPhysicalDeviceFeatures2(physical, &have);
        std::vector<std::string_view> usable;
        void* enabled = nullptr;
        for (const Offer& o : offers) {
            if (!*o.on) continue;
            usable.push_back(o.name);
            extensions.push_back(o.name);
            chain(enabled, o.features);
        }
        vulkan_parts = pick_vulkan_parts(mode, api, usable);
        const auto how = [](bool extension, const char* otherwise) { return extension ? "extension" : otherwise; };
        std::cout << "VULKAN 1.2: passes " << how(vulkan_parts.rendering, "render passes") << ", ordering " << how(vulkan_parts.sync, "1.0 barriers") << ", draw states "
                  << how(vulkan_parts.dynamic_state, "in the pipelines") << ", discard " << how(vulkan_parts.demote, "ends the pixel") << ", cache look-ups "
                  << how(vulkan_parts.cache_control, "none") << '\n';
        return enabled;
    }
    // Every one of these comes from the driver, never from vulkan-1.dll's own list: an old driver's vulkan-1.dll has no Vulkan 1.3 names.
    void load_vulkan(VkDevice device) {
        pass_device = device;
        const auto get = [&](auto& function, bool have, const char* core, const char* extension) {
            function = vulkan_parts.core || have ? reinterpret_cast<std::remove_reference_t<decltype(function)>>(vkGetDeviceProcAddr(device, vulkan_parts.core ? core : extension)) : nullptr;
        };
        get(begin_rendering, vulkan_parts.rendering, "vkCmdBeginRendering", "vkCmdBeginRenderingKHR");
        get(end_rendering, vulkan_parts.rendering, "vkCmdEndRendering", "vkCmdEndRenderingKHR");
        get(pipeline_barrier2, vulkan_parts.sync, "vkCmdPipelineBarrier2", "vkCmdPipelineBarrier2KHR");
        get(write_timestamp2, vulkan_parts.sync, "vkCmdWriteTimestamp2", "vkCmdWriteTimestamp2KHR");
        get(queue_submit2, vulkan_parts.sync, "vkQueueSubmit2", "vkQueueSubmit2KHR");
        get(set_cull_mode, vulkan_parts.dynamic_state, "vkCmdSetCullMode", "vkCmdSetCullModeEXT");
        get(set_depth_test, vulkan_parts.dynamic_state, "vkCmdSetDepthTestEnable", "vkCmdSetDepthTestEnableEXT");
        get(set_depth_write, vulkan_parts.dynamic_state, "vkCmdSetDepthWriteEnable", "vkCmdSetDepthWriteEnableEXT");
        get(set_depth_compare, vulkan_parts.dynamic_state, "vkCmdSetDepthCompareOp", "vkCmdSetDepthCompareOpEXT");
    }

    // ---- states set while drawing. Without the extension a pipeline keeps its own, so these have nothing to do: map.frag drops a culled
    // material's back faces itself, and the depth pre-passes, whose shaders do not, are left out (dynamic_states).
    bool dynamic_states() const { return set_cull_mode != nullptr; }
    void vkCmdSetCullMode(VkCommandBuffer cb, VkCullModeFlags mode) const { if (set_cull_mode) set_cull_mode(cb, mode); }
    void vkCmdSetDepthTestEnable(VkCommandBuffer cb, VkBool32 on) const { if (set_depth_test) set_depth_test(cb, on); }
    void vkCmdSetDepthWriteEnable(VkCommandBuffer cb, VkBool32 on) const { if (set_depth_write) set_depth_write(cb, on); }
    void vkCmdSetDepthCompareOp(VkCommandBuffer cb, VkCompareOp compare) const { if (set_depth_compare) set_depth_compare(cb, compare); }

    // ---- ordering
    void vkCmdPipelineBarrier2(VkCommandBuffer cb, const VkDependencyInfo* info) const {
        if (pipeline_barrier2) return pipeline_barrier2(cb, info);
        VkPipelineStageFlags from = 0, to = 0;
        std::vector<VkMemoryBarrier> memory;
        std::vector<VkBufferMemoryBarrier> buffers;
        std::vector<VkImageMemoryBarrier> pictures;
        const auto stages = [&](const auto& b) { from |= stages_1_0(b.srcStageMask); to |= stages_1_0(b.dstStageMask); };
        for (std::uint32_t i = 0; i < info->memoryBarrierCount; ++i) {
            const auto& b = info->pMemoryBarriers[i];
            stages(b);
            memory.push_back({VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, access_1_0(b.srcAccessMask), access_1_0(b.dstAccessMask)});
        }
        for (std::uint32_t i = 0; i < info->bufferMemoryBarrierCount; ++i) {
            const auto& b = info->pBufferMemoryBarriers[i];
            stages(b);
            buffers.push_back({VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER, nullptr, access_1_0(b.srcAccessMask), access_1_0(b.dstAccessMask), b.srcQueueFamilyIndex,
                               b.dstQueueFamilyIndex, b.buffer, b.offset, b.size});
        }
        for (std::uint32_t i = 0; i < info->imageMemoryBarrierCount; ++i) {
            const auto& b = info->pImageMemoryBarriers[i];
            stages(b);
            pictures.push_back({VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, nullptr, access_1_0(b.srcAccessMask), access_1_0(b.dstAccessMask), b.oldLayout, b.newLayout,
                              b.srcQueueFamilyIndex, b.dstQueueFamilyIndex, b.image, b.subresourceRange});
        }
        ::vkCmdPipelineBarrier(cb, from ? from : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, to ? to : VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, info->dependencyFlags,
                               static_cast<std::uint32_t>(memory.size()), memory.data(), static_cast<std::uint32_t>(buffers.size()), buffers.data(),
                               static_cast<std::uint32_t>(pictures.size()), pictures.data());
    }
    void vkCmdWriteTimestamp2(VkCommandBuffer cb, VkPipelineStageFlags2 stage, VkQueryPool pool, std::uint32_t query) const {
        if (write_timestamp2) return write_timestamp2(cb, stage, pool, query);
        ::vkCmdWriteTimestamp(cb, stage == VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, query);
    }
    VkResult vkQueueSubmit2(VkQueue queue, std::uint32_t count, const VkSubmitInfo2* submits, VkFence fence) const {
        if (queue_submit2) return queue_submit2(queue, count, submits, fence);
        for (std::uint32_t i = 0; i < count; ++i) {
            const VkSubmitInfo2& s = submits[i];
            std::vector<VkSemaphore> waits, signals;
            std::vector<VkPipelineStageFlags> stages;
            std::vector<VkCommandBuffer> buffers;
            for (std::uint32_t k = 0; k < s.waitSemaphoreInfoCount; ++k) {
                const VkPipelineStageFlags at = stages_1_0(s.pWaitSemaphoreInfos[k].stageMask);
                waits.push_back(s.pWaitSemaphoreInfos[k].semaphore);
                stages.push_back(at ? at : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
            }
            for (std::uint32_t k = 0; k < s.commandBufferInfoCount; ++k) buffers.push_back(s.pCommandBufferInfos[k].commandBuffer);
            for (std::uint32_t k = 0; k < s.signalSemaphoreInfoCount; ++k) signals.push_back(s.pSignalSemaphoreInfos[k].semaphore);
            const VkSubmitInfo old{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, s.waitSemaphoreInfoCount, waits.data(), stages.data(), s.commandBufferInfoCount, buffers.data(),
                                   s.signalSemaphoreInfoCount, signals.data()};
            if (const VkResult r = ::vkQueueSubmit(queue, 1, &old, i + 1 == count ? fence : VK_NULL_HANDLE); r != VK_SUCCESS) return r;
        }
        return VK_SUCCESS;
    }

    // ---- shaders
    VkResult vkCreateShaderModule(VkDevice device, const VkShaderModuleCreateInfo* info, const VkAllocationCallbacks* allocator, VkShaderModule* module) const {
        if (vulkan_parts.core) return ::vkCreateShaderModule(device, info, allocator, module);
        const auto code = spirv_for_vulkan12({info->pCode, info->codeSize / sizeof(std::uint32_t)}, vulkan_parts.demote);
        VkShaderModuleCreateInfo own = *info;
        own.codeSize = code.size() * sizeof(std::uint32_t);
        own.pCode = code.data();
        return ::vkCreateShaderModule(device, &own, allocator, module);
    }

    // ---- passes. Without dynamic rendering: one render pass a set of formats and load / store states, one framebuffer a set of views,
    // both kept. A pass needs its views' formats, sample counts and sizes, which VkRenderingInfo does not have: they are remembered as
    // the images are made. The layouts stay as the barriers left them, so a render pass orders nothing itself.
    void vkCmdBeginRendering(VkCommandBuffer cb, const VkRenderingInfo* info) {
        if (begin_rendering) return begin_rendering(cb, info);
        std::lock_guard lock(pass_lock);
        std::vector<PassPart> parts;
        Framebuffer target{};
        std::vector<VkClearValue> clears;
        VkExtent2D size{~0u, ~0u};
        const auto add = [&](PassPart part, VkImageView view, VkClearValue clear) {
            const View& v = pass_views.at(view);
            part.format = v.format, part.samples = v.samples;
            if (v.size.width) size = {std::min(size.width, v.size.width), std::min(size.height, v.size.height)};
            parts.push_back(part);
            target.views.push_back(view);
            clears.push_back(clear);
        };
        // (VK_ATTACHMENT_STORE_OP_NONE is of an extension: what was loaded is stored again instead)
        const auto stored = [](VkAttachmentStoreOp op) { return op == VK_ATTACHMENT_STORE_OP_NONE ? VK_ATTACHMENT_STORE_OP_STORE : op; };
        for (std::uint32_t i = 0; i < info->colorAttachmentCount; ++i) {
            const VkRenderingAttachmentInfo& a = info->pColorAttachments[i];
            if (!a.imageView) continue;
            add({.role = PassRole::colour, .index = i, .load = a.loadOp, .store = stored(a.storeOp), .layout = a.imageLayout}, a.imageView, a.clearValue);
            if (a.resolveMode != VK_RESOLVE_MODE_NONE)
                add({.role = PassRole::colour_resolve, .index = i, .store = VK_ATTACHMENT_STORE_OP_STORE, .layout = a.resolveImageLayout}, a.resolveImageView, {});
        }
        const VkRenderingAttachmentInfo* const depth = info->pDepthAttachment && info->pDepthAttachment->imageView ? info->pDepthAttachment : nullptr;
        const VkRenderingAttachmentInfo* const stencil = info->pStencilAttachment && info->pStencilAttachment->imageView ? info->pStencilAttachment : nullptr;
        if (const VkRenderingAttachmentInfo* const a = depth ? depth : stencil) {
            VkClearValue clear = a->clearValue;
            if (stencil) clear.depthStencil.stencil = stencil->clearValue.depthStencil.stencil;
            // (the half of a depth + stencil image that is not given keeps what it holds)
            add({.role = PassRole::depth, .load = depth ? depth->loadOp : VK_ATTACHMENT_LOAD_OP_LOAD, .stencil_load = stencil ? stencil->loadOp : VK_ATTACHMENT_LOAD_OP_LOAD,
                 .store = depth ? stored(depth->storeOp) : VK_ATTACHMENT_STORE_OP_STORE, .stencil_store = stencil ? stored(stencil->storeOp) : VK_ATTACHMENT_STORE_OP_STORE,
                 .layout = a->imageLayout}, a->imageView, clear);
            if (a->resolveMode != VK_RESOLVE_MODE_NONE)
                add({.role = PassRole::depth_resolve, .store = VK_ATTACHMENT_STORE_OP_STORE, .layout = a->resolveImageLayout, .resolve = a->resolveMode}, a->resolveImageView, {});
        }
        if (size.width == ~0u) // the window's own images, whose passes cover them
            size = {info->renderArea.offset.x + info->renderArea.extent.width, info->renderArea.offset.y + info->renderArea.extent.height};
        target.pass = render_pass(parts);
        target.width = size.width, target.height = size.height, target.layers = info->layerCount;
        VkFramebuffer& framebuffer = framebuffers[target];
        if (!framebuffer) {
            const VkFramebufferCreateInfo f{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, nullptr, 0, target.pass, static_cast<std::uint32_t>(target.views.size()), target.views.data(),
                                            target.width, target.height, target.layers};
            if (::vkCreateFramebuffer(pass_device, &f, nullptr, &framebuffer) != VK_SUCCESS) throw std::runtime_error("Vulkan: vkCreateFramebuffer failed");
        }
        const VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, nullptr, target.pass, framebuffer, info->renderArea, static_cast<std::uint32_t>(clears.size()), clears.data()};
        ::vkCmdBeginRenderPass(cb, &begin, VK_SUBPASS_CONTENTS_INLINE);
    }
    void vkCmdEndRendering(VkCommandBuffer cb) const { end_rendering ? end_rendering(cb) : ::vkCmdEndRenderPass(cb); }

    VkResult vkCreateGraphicsPipelines(VkDevice device, VkPipelineCache cache, std::uint32_t count, const VkGraphicsPipelineCreateInfo* infos, const VkAllocationCallbacks* allocator,
                                       VkPipeline* pipelines) {
        if (begin_rendering) return ::vkCreateGraphicsPipelines(device, cache, count, infos, allocator, pipelines);
        std::vector<VkGraphicsPipelineCreateInfo> own(infos, infos + count);
        for (auto& info : own) {
            const auto* const formats = static_cast<const VkPipelineRenderingCreateInfo*>(info.pNext);
            if (!formats || formats->sType != VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO) throw std::runtime_error("Vulkan: a pipeline without its targets' formats");
            const VkSampleCountFlagBits samples = info.pMultisampleState->rasterizationSamples;
            std::vector<PassPart> parts; // (a pass is compatible by its formats and sample counts: the rest is as good as any)
            for (std::uint32_t i = 0; i < formats->colorAttachmentCount; ++i)
                if (formats->pColorAttachmentFormats[i] != VK_FORMAT_UNDEFINED)
                    parts.push_back({.role = PassRole::colour, .index = i, .format = formats->pColorAttachmentFormats[i], .samples = samples, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL});
            if (const VkFormat format = formats->depthAttachmentFormat ? formats->depthAttachmentFormat : formats->stencilAttachmentFormat)
                parts.push_back({.role = PassRole::depth, .format = format, .samples = samples, .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL});
            std::lock_guard lock(pass_lock);
            info.renderPass = render_pass(parts);
            info.pNext = formats->pNext;
        }
        return ::vkCreateGraphicsPipelines(device, cache, count, own.data(), allocator, pipelines);
    }

    VkResult vkCreateImage(VkDevice device, const VkImageCreateInfo* info, const VkAllocationCallbacks* allocator, VkImage* image) {
        const VkResult r = ::vkCreateImage(device, info, allocator, image);
        if (r == VK_SUCCESS && !begin_rendering && (info->usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))) {
            std::lock_guard lock(pass_lock);
            pass_images[*image] = {VK_FORMAT_UNDEFINED, info->samples, {info->extent.width, info->extent.height}};
        }
        return r;
    }
    void vkDestroyImage(VkDevice device, VkImage image, const VkAllocationCallbacks* allocator) {
        if (!begin_rendering) { std::lock_guard lock(pass_lock); pass_images.erase(image); }
        ::vkDestroyImage(device, image, allocator);
    }
    VkResult vkCreateImageView(VkDevice device, const VkImageViewCreateInfo* info, const VkAllocationCallbacks* allocator, VkImageView* view) {
        const VkResult r = ::vkCreateImageView(device, info, allocator, view);
        if (r == VK_SUCCESS && !begin_rendering) {
            std::lock_guard lock(pass_lock);
            const auto it = pass_images.find(info->image);
            View v = it != pass_images.end() ? it->second : View{}; // (not found: one of the window's images, or a texture no pass draws to)
            v.format = info->format;
            const std::uint32_t mip = info->subresourceRange.baseMipLevel;
            if (v.size.width) v.size = {std::max(1u, v.size.width >> mip), std::max(1u, v.size.height >> mip)};
            pass_views[*view] = v;
        }
        return r;
    }
    void vkDestroyImageView(VkDevice device, VkImageView view, const VkAllocationCallbacks* allocator) {
        if (!begin_rendering) {
            std::lock_guard lock(pass_lock);
            pass_views.erase(view);
            std::erase_if(framebuffers, [&](const auto& f) {
                if (std::find(f.first.views.begin(), f.first.views.end(), view) == f.first.views.end()) return false;
                ::vkDestroyFramebuffer(device, f.second, nullptr);
                return true;
            });
        }
        ::vkDestroyImageView(device, view, allocator);
    }
    void vkDestroyDevice(VkDevice device, const VkAllocationCallbacks* allocator) {
        for (const auto& [target, framebuffer] : framebuffers) ::vkDestroyFramebuffer(device, framebuffer, nullptr);
        for (const auto& [parts, pass] : render_passes) ::vkDestroyRenderPass(device, pass, nullptr);
        framebuffers.clear(), render_passes.clear();
        ::vkDestroyDevice(device, allocator);
    }

private:
    PFN_vkCmdBeginRendering begin_rendering = nullptr;
    PFN_vkCmdEndRendering end_rendering = nullptr;
    PFN_vkCmdPipelineBarrier2 pipeline_barrier2 = nullptr;
    PFN_vkCmdWriteTimestamp2 write_timestamp2 = nullptr;
    PFN_vkQueueSubmit2 queue_submit2 = nullptr;
    PFN_vkCmdSetCullMode set_cull_mode = nullptr;
    PFN_vkCmdSetDepthTestEnable set_depth_test = nullptr;
    PFN_vkCmdSetDepthWriteEnable set_depth_write = nullptr;
    PFN_vkCmdSetDepthCompareOp set_depth_compare = nullptr;
    VkPhysicalDeviceDynamicRenderingFeatures rendering_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
    VkPhysicalDeviceSynchronization2Features sync_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES};
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT dynamic_state_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT};
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES};
    VkPhysicalDevicePipelineCreationCacheControlFeatures cache_control_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES};

    struct View { VkFormat format = VK_FORMAT_UNDEFINED; VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT; VkExtent2D size{}; };
    enum class PassRole : std::uint8_t { colour, colour_resolve, depth, depth_resolve };
    struct PassPart { // one attachment of a render pass; `index`: which colour target
        PassRole role{};
        std::uint32_t index = 0;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        VkAttachmentLoadOp load = VK_ATTACHMENT_LOAD_OP_DONT_CARE, stencil_load = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        VkAttachmentStoreOp store = VK_ATTACHMENT_STORE_OP_DONT_CARE, stencil_store = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkResolveModeFlagBits resolve = VK_RESOLVE_MODE_NONE;
        auto operator<=>(const PassPart&) const = default;
    };
    struct Framebuffer {
        VkRenderPass pass = VK_NULL_HANDLE;
        std::vector<VkImageView> views;
        std::uint32_t width = 0, height = 0, layers = 0;
        auto operator<=>(const Framebuffer&) const = default;
    };
    std::mutex pass_lock; // images, views and pipelines are also made on worker threads
    VkDevice pass_device = VK_NULL_HANDLE;
    std::unordered_map<VkImage, View> pass_images;
    std::unordered_map<VkImageView, View> pass_views;
    std::map<std::vector<PassPart>, VkRenderPass> render_passes;
    std::map<Framebuffer, VkFramebuffer> framebuffers;

    VkRenderPass render_pass(const std::vector<PassPart>& parts) { // (pass_lock held)
        VkRenderPass& pass = render_passes[parts];
        if (pass) return pass;
        const VkAttachmentReference2 none{VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2, nullptr, VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_UNDEFINED, 0};
        std::vector<VkAttachmentDescription2> attachments;
        std::vector<VkAttachmentReference2> colour, colour_resolve;
        VkAttachmentReference2 depth = none, depth_resolve = none;
        VkSubpassDescriptionDepthStencilResolve resolve{VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE, nullptr, VK_RESOLVE_MODE_NONE, VK_RESOLVE_MODE_NONE, &depth_resolve};
        for (const PassPart& p : parts) {
            const VkAttachmentReference2 self{VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2, nullptr, static_cast<std::uint32_t>(attachments.size()), p.layout, 0};
            attachments.push_back({VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2, nullptr, 0, p.format, p.samples, p.load, p.store, p.stencil_load, p.stencil_store, p.layout, p.layout});
            if (p.role == PassRole::depth) depth = self;
            else if (p.role == PassRole::depth_resolve) depth_resolve = self, resolve.depthResolveMode = p.resolve;
            else {
                if (colour.size() <= p.index) colour.resize(p.index + 1, none), colour_resolve.resize(p.index + 1, none);
                (p.role == PassRole::colour ? colour : colour_resolve)[p.index] = self;
            }
        }
        VkSubpassDescription2 subpass{VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2};
        if (resolve.depthResolveMode != VK_RESOLVE_MODE_NONE) subpass.pNext = &resolve;
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = static_cast<std::uint32_t>(colour.size());
        subpass.pColorAttachments = colour.data();
        subpass.pResolveAttachments = colour_resolve.data();
        subpass.pDepthStencilAttachment = &depth;
        VkRenderPassCreateInfo2 info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2};
        info.attachmentCount = static_cast<std::uint32_t>(attachments.size());
        info.pAttachments = attachments.data();
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        if (::vkCreateRenderPass2(pass_device, &info, nullptr, &pass) != VK_SUCCESS) throw std::runtime_error("Vulkan: vkCreateRenderPass2 failed");
        return pass;
    }
};

} // namespace skate3::render
