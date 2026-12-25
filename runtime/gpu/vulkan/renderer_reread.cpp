// A resolve's copy fetched as another texel size (reread.h): written by a
// compute pass into an image of its own, from the resolve after the first
// such fetch on, as a volume is (FillResolveVolume).
#include "renderer_state.h"
#include "reread.h"
#include "texture_cache.h"
#include "../../log.h"

#include <algorithm>
#include <cstring>

#ifdef MW2_HAVE_VULKAN

#include "shaders/reread_shaders.inc"

namespace vk::renderer::detail
{
    namespace
    {
        VkDescriptorSetLayout g_setLayout = VK_NULL_HANDLE;
        VkPipelineLayout g_layout = VK_NULL_HANDLE;
        VkPipeline g_pipeline = VK_NULL_HANDLE, g_float10 = VK_NULL_HANDLE, g_gamma = VK_NULL_HANDLE;
        VkSampler g_sampler = VK_NULL_HANDLE;   // texelFetch asks nothing of it

        bool MakePipeline(const uint32_t* words, size_t bytes, VkPipeline& made)
        {
            VkShaderModuleCreateInfo code{ VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
            code.codeSize = bytes;
            code.pCode = words;
            VkShaderModule module = VK_NULL_HANDLE;
            if (vkCreateShaderModule(g.device, &code, nullptr, &module) != VK_SUCCESS) return false;
            VkComputePipelineCreateInfo pipeline{ VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
            pipeline.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            pipeline.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
            pipeline.stage.module = module;
            pipeline.stage.pName = "main";
            pipeline.layout = g_layout;
            const VkResult result = vkCreateComputePipelines(g.device, VK_NULL_HANDLE, 1, &pipeline, nullptr, &made);
            vkDestroyShaderModule(g.device, module, nullptr);
            return result == VK_SUCCESS;
        }

        bool MakePipelines()
        {
            static bool failed = false;
            if (g_pipeline || failed) return !failed;
            failed = true;
            VkDescriptorSetLayoutBinding bindings[3]{};
            const VkDescriptorType types[3] = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                                VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER };
            for (uint32_t i = 0; i < 3; i++)
                bindings[i] = { i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr };
            VkDescriptorSetLayoutCreateInfo set{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
            set.bindingCount = 3;
            set.pBindings = bindings;
            if (vkCreateDescriptorSetLayout(g.device, &set, nullptr, &g_setLayout) != VK_SUCCESS) return false;
            VkPipelineLayoutCreateInfo layout{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
            layout.setLayoutCount = 1;
            layout.pSetLayouts = &g_setLayout;
            if (vkCreatePipelineLayout(g.device, &layout, nullptr, &g_layout) != VK_SUCCESS) return false;
            VkSamplerCreateInfo sampler{ VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
            if (vkCreateSampler(g.device, &sampler, nullptr, &g_sampler) != VK_SUCCESS) return false;
            failed = !MakePipeline(kReread, sizeof kReread, g_pipeline) ||
                     !MakePipeline(kFloat10, sizeof kFloat10, g_float10) ||
                     !MakePipeline(kGamma, sizeof kGamma, g_gamma);
            return !failed;
        }

        bool Allocate(const VkMemoryRequirements& needs, VkMemoryPropertyFlags want, VkDeviceMemory& memory)
        {
            VkMemoryAllocateInfo allocate{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
            allocate.allocationSize = needs.size;
            allocate.memoryTypeIndex = FindMemory(needs.memoryTypeBits, want);
            return allocate.memoryTypeIndex != UINT32_MAX &&
                   vkAllocateMemory(g.device, &allocate, nullptr, &memory) == VK_SUCCESS;
        }

        bool Make(VkImageView from, Reread& into, VkFormat format, const std::vector<uint32_t>& table,
                  uint32_t width, uint32_t height)
        {
            VkImageCreateInfo info{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
            info.imageType = VK_IMAGE_TYPE_2D;
            info.format = format;
            info.extent = { width, height, 1 };
            info.mipLevels = info.arrayLayers = 1;
            info.samples = VK_SAMPLE_COUNT_1_BIT;
            info.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            if (vkCreateImage(g.device, &info, nullptr, &into.image) != VK_SUCCESS) return false;
            VkMemoryRequirements needs{};
            vkGetImageMemoryRequirements(g.device, into.image, &needs);
            if (!Allocate(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, into.memory) ||
                vkBindImageMemory(g.device, into.image, into.memory, 0) != VK_SUCCESS) return false;
            VkImageViewCreateInfo view{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
            view.image = into.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = info.format;
            view.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
            if (vkCreateImageView(g.device, &view, nullptr, &into.view) != VK_SUCCESS) return false;

            VkBufferCreateInfo buffer{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
            buffer.size = table.size() * sizeof table[0];
            buffer.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            if (vkCreateBuffer(g.device, &buffer, nullptr, &into.table) != VK_SUCCESS) return false;
            vkGetBufferMemoryRequirements(g.device, into.table, &needs);
            void* mapped = nullptr;
            if (!Allocate(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          into.tableMemory) ||
                vkBindBufferMemory(g.device, into.table, into.tableMemory, 0) != VK_SUCCESS ||
                vkMapMemory(g.device, into.tableMemory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS) return false;
            std::memcpy(mapped, table.data(), size_t(buffer.size));
            vkUnmapMemory(g.device, into.tableMemory);

            const VkDescriptorPoolSize sizes[3] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1 },
                                                    { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1 },
                                                    { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 } };
            VkDescriptorPoolCreateInfo pool{ VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
            pool.maxSets = 1;
            pool.poolSizeCount = 3;
            pool.pPoolSizes = sizes;
            if (vkCreateDescriptorPool(g.device, &pool, nullptr, &into.pool) != VK_SUCCESS) return false;
            VkDescriptorSetAllocateInfo allocate{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
            allocate.descriptorPool = into.pool;
            allocate.descriptorSetCount = 1;
            allocate.pSetLayouts = &g_setLayout;
            if (vkAllocateDescriptorSets(g.device, &allocate, &into.set) != VK_SUCCESS) return false;
            const VkDescriptorImageInfo images[2] = {
                { g_sampler, from, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
                { VK_NULL_HANDLE, into.view, VK_IMAGE_LAYOUT_GENERAL } };
            const VkDescriptorBufferInfo entries{ into.table, 0, VK_WHOLE_SIZE };
            VkWriteDescriptorSet writes[3]{};
            for (uint32_t i = 0; i < 3; i++)
            {
                writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                writes[i].dstSet = into.set;
                writes[i].dstBinding = i;
                writes[i].descriptorCount = 1;
                writes[i].descriptorType = sizes[i].type;
                if (i < 2) writes[i].pImageInfo = &images[i];
                else writes[i].pBufferInfo = &entries;
            }
            vkUpdateDescriptorSets(g.device, 3, writes, 0, nullptr);
            into.width = width;
            into.height = height;
            LOGI("renderer: %ux%u image for a resolve's copy read as another format", width, height);
            return true;
        }
    }

    void DestroyReread(Reread& reread)
    {
        if (reread.pool) vkDestroyDescriptorPool(g.device, reread.pool, nullptr);
        if (reread.table) vkDestroyBuffer(g.device, reread.table, nullptr);
        if (reread.tableMemory) vkFreeMemory(g.device, reread.tableMemory, nullptr);
        if (reread.view) vkDestroyImageView(g.device, reread.view, nullptr);
        if (reread.image) vkDestroyImage(g.device, reread.image, nullptr);
        if (reread.memory) vkFreeMemory(g.device, reread.memory, nullptr);
        reread = {};
    }

    void StopReread()
    {
        for (VkPipeline* pipeline : { &g_pipeline, &g_float10, &g_gamma })
        {
            if (*pipeline) vkDestroyPipeline(g.device, *pipeline, nullptr);
            *pipeline = VK_NULL_HANDLE;
        }
        if (g_sampler) vkDestroySampler(g.device, g_sampler, nullptr);
        if (g_layout) vkDestroyPipelineLayout(g.device, g_layout, nullptr);
        if (g_setLayout) vkDestroyDescriptorSetLayout(g.device, g_setLayout, nullptr);
        g_sampler = VK_NULL_HANDLE;
        g_layout = VK_NULL_HANDLE;
        g_setLayout = VK_NULL_HANDLE;
    }

    namespace
    {
        // Whether what is there is the size; what is not is destroyed.
        bool Fits(Reread& into, uint32_t width, uint32_t height)
        {
            if (into.image && into.width == width && into.height == height) return true;
            if (into.image)
            {
                RetireBeforeDestroy();
                vk::textures::ForgetViews();
                DestroyReread(into);
            }
            return false;
        }

        void Run(VkImage from, Reread& into, VkPipeline pipeline)
        {
            // After the resolve's copy, and the draws that sampled the last contents.
            RecordBarrier(from, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
                          VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
            RecordBarrier(into.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0,
                          VK_ACCESS_SHADER_WRITE_BIT, ReadStages(), VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
            Record([pipeline, layout = g_layout, set = into.set, width = into.width,
                    height = into.height](VkCommandBuffer command) {
                vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, nullptr);
                vkCmdDispatch(command, (width + 7) / 8, (height + 7) / 8, 1);
            });
            RecordBarrier(into.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_SHADER_WRITE_BIT,
                          VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, ReadStages());
            into.current = true;
        }
    }

    // With `from` just written and readable by shaders, and left so.
    // `width` by `height` is what was resolved, in texels of `format`.
    void FillReread(Resolved& from, uint32_t destination, uint32_t format, uint32_t width, uint32_t height)
    {
        from.guestFormat = format;
        const bool bytes = format == kGuest8888;   // what it is read as besides
        Reread& into = from.reread[bytes];
        into.current = false;
        // shortcut: at the title's own size only; under MW2_SCALE a texel's four neighbours are not one.
        if ((!bytes && format != kGuest8) || from.scale != 1 || from.format != VK_FORMAT_R8G8B8A8_UNORM)
            return;
        const auto fetched = g.fetchedReread.find(destination | uint32_t(bytes));
        const uint32_t across = bytes ? width * 4 : width / 4;
        // Of another size it is another texture's at this address.
        if (fetched == g.fetchedReread.end() || fetched->second.width != across ||
            fetched->second.height != height || !MakePipelines())
            return;
        if (Fits(into, across, height) ||
            Make(from.view, into, VK_FORMAT_R8G8B8A8_UNORM, vk::reread::Table(bytes, across, height), across, height))
            Run(from.image, into, g_pipeline);
        else DestroyReread(into);
    }

    // The same for a copy of a 2_10_10_10_FLOAT surface resolved as
    // 2_10_10_10: Rise of the Tomb Raider's shader takes the bits apart itself.
    void FillFloat10(Resolved& from)
    {
        Reread& into = from.reread[2];
        into.current = false;
        const uint32_t width = from.part.width ? from.part.width : from.width * from.scale,
                       height = from.part.height ? from.part.height : from.height * from.scale;
        if (!MakePipelines()) return;
        // The table is read by the other program alone; the set names one all the same.
        if (Fits(into, width, height) || Make(from.view, into, VK_FORMAT_R16G16B16A16_SFLOAT, { 0 }, width, height))
            Run(from.image, into, g_float10);
        else DestroyReread(into);
    }

    // Before a colour draw into `target`: where the other of 8_8_8_8 and its
    // gamma form was drawn into since, the same tiles, its picture is this
    // one's too. Rise of the Tomb Raider tone maps into the one and adds the
    // bloom in the other.
    // shortcut: single-sampled surfaces of one size only; the title has no other.
    void TakeFromTwin(const TargetKey& key, Target& target)
    {
        const uint32_t plain = uint32_t(ColourFormatFor(0)), gamma = uint32_t(ColourFormatFor(1));
        if (key.format != plain && key.format != gamma) return;
        TargetKey other = key;
        other.format = key.format == plain ? gamma : plain;
        Target* const from = FindTarget(other);
        if (!from || from->lastDraw <= target.lastDraw || target.samples != VK_SAMPLE_COUNT_1_BIT) return;
        const uint32_t width = from->width * from->scale, height = from->height * from->scale;
        Reread& into = from->twin;
        if (!MakePipelines()) return;
        EndPass();
        if (!Fits(into, width, height) &&
            !Make(from->view, into, VK_FORMAT_R16G16B16A16_SFLOAT, { uint32_t(key.format == gamma) }, width, height))
        {
            DestroyReread(into);
            return;
        }
        RecordBarrier(from->image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_ACCESS_SHADER_READ_BIT, kColourStages, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        Run(from->image, into, g_gamma);
        RecordBarrier(from->image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, 0, kColourAccess,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, kColourStages);
        RecordBarrier(into.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                      ReadStages() | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        RecordBarrier(target.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_ACCESS_TRANSFER_WRITE_BIT, kColourStages, VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkImageBlit region{};   // a blit for its change of format
        region.srcSubresource = region.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.srcOffsets[1] = region.dstOffsets[1] = { int32_t(std::min(width, target.width * target.scale)),
                                                        int32_t(std::min(height, target.height * target.scale)), 1 };
        Record([region, source = into.image, image = target.image](VkCommandBuffer command) {
            vkCmdBlitImage(command, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_NEAREST);
        });
        RecordBarrier(target.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, kColourAccess,
                      VK_PIPELINE_STAGE_TRANSFER_BIT, kColourStages);
        target.lastDraw = from->lastDraw;
        target.drawnWidth = from->drawnWidth;    // a scene's part comes over as one
        target.drawnHeight = from->drawnHeight;
    }
}

#endif  // MW2_HAVE_VULKAN
