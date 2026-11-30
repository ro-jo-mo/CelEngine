#pragma once

#include "../resource-management/MegaBuffer.h"
#include "RenderGraphTypes.h"
#include "renderer/asset/AssetTypes.h"
#include "renderer/resource-management/VulkanResourceManager.h"

#include <unordered_set>

namespace Cel::Renderer::Asset {
class AssetServer;
}
namespace Cel::Renderer::Passes {
struct PassFriend;
}
namespace Cel::Renderer::RenderGraph {
class ExecutionPlan;
}
namespace Cel::Renderer::RenderGraph {

// Gives render passes access to image / buffers and command buffers.
class PassServer
{
  public:
    PassServer(VkDevice device, const std::array<Queue, QUEUE_COUNT>& queues);

    /**
     * @brief Get the cmd buffer for this render pass for recording
     * If null, it means we've effectively culled the pass and recording is
     * unnecessary
     * @param handle
     * @return
     */
    [[nodiscard]] VkCommandBuffer get_cmd_buffer(Handle<RenderPass> handle);

    [[nodiscard]] DescriptorAllocator& get_descriptor_allocator();

    [[nodiscard]] VkDevice get_device() const;

    [[nodiscard]] VkExtent2D get_extent() const;

    [[nodiscard]] AllocatedBuffer& get_resource(
        Handle<AllocatedBuffer> handle) const;

    [[nodiscard]] AllocatedImage& get_resource(
        Handle<AllocatedImage> handle) const;

    /**
     * Index into allTextures for an image created by a pass this frame.
     * The image must have been created with VK_IMAGE_USAGE_SAMPLED_BIT.
     * Only valid for the current frame, the index may change every frame.
     */
    [[nodiscard]] uint32_t get_texture_index(
        Handle<AllocatedImage> handle) const;

    void release_resources(VulkanResourceManager& manager);

    /**
     * Acquire the next swapchain image for this frame, signalling this
     * frame's acquire semaphore.
     * Must run between release_resources, and present pass recording.
     * If the swapchain is out of date, imageAcquired is left false and the
     * swapchain is flagged for recreation. The frame then runs without
     * presenting.
     */
    void acquire_swapchain_image(Swapchain& swapchain);

    /**
     * Set the current frame data, what passes are running this frame, the
     * mapping of pass handles to real handles
     */
    void update_frame(
        VkExtent2D _extent,
        const std::unordered_map<Handle<RenderPass>, RenderPass>& passesInUse,
        const std::unordered_map<Handle<AllocatedBuffer>,
                                 Handle<AllocatedBuffer>>& bufferMapping,
        const std::unordered_map<Handle<AllocatedImage>,
                                 Handle<AllocatedImage>>& imageMapping,
        const std::unordered_set<Handle<AllocatedBuffer>>& perFrameBuffers,
        const std::unordered_set<Handle<AllocatedImage>>& perFrameImages,
        const std::unordered_set<Handle<RenderPass>>& _setup_passes,
        VulkanResourceManager& manager,
        Asset::SharedAssetData& shared);

    void cleanup();

  private:
    // Returns an unused command buffer. Used purely for the pre and post pass
    // cmd buffers recorded during graph execution
    VkCommandBuffer get_prepost_cmd_buffer(uint32_t queue, const char* name);

    struct Semaphore
    {
        VkSemaphore semaphore;
        uint64_t current;
    };

    Semaphore& get_semaphore(uint32_t queue);

    uint32_t get_pool_index(Handle<RenderPass> handle);

    void allocate_cmd_buffers(uint32_t index);

    // Pool per queue per frame in flight per thread
    // Indexed through:
    // + current_frame * (queue_count * thread_count)
    // + current_queue * (thread_count)
    // + current_thread
    // We can create some mapping of render pass to queue family
    std::vector<VkCommandPool> commandPools;
    // For each commandPools[i] there is a corresponding list of unused buffers
    std::vector<std::vector<VkCommandBuffer>> availableBuffers;

    // Maps queue indices to 0..queue_count
    // Makes the reasonable assumption that we'll never use
    // a queue family index >= 16
    std::array<uint32_t, 16> queueToIndex;

    // A timeline semaphore for each queue
    std::array<Semaphore, 16> semaphores{};

    // Synchronisation for our frames in flight
    std::array<VkSemaphore, FRAMES_IN_FLIGHT> acquireSemaphores;
    std::array<VkFence, FRAMES_IN_FLIGHT> fences;

    // A mapping of this current frame + render pass -> recorded cmd buffer
    // & pool index
    std::array<std::unordered_map<Handle<RenderPass>,
                                  std::pair<VkCommandBuffer, uint32_t>>,
               FRAMES_IN_FLIGHT>
        passCmdBuffers;

    std::array<DescriptorAllocator, FRAMES_IN_FLIGHT> descriptorAllocators;

    std::array<std::vector<VkCommandBuffer>, FRAMES_IN_FLIGHT * QUEUE_COUNT>
        prePostCommandBuffers;

    std::unordered_map<Handle<AllocatedBuffer>,
                       std::reference_wrapper<AllocatedBuffer>>
        mappedBuffers;
    std::unordered_map<Handle<AllocatedImage>,
                       std::reference_wrapper<AllocatedImage>>
        mappedImages;

    std::array<std::vector<Handle<AllocatedBuffer>>, FRAMES_IN_FLIGHT>
        buffersToFree;
    std::array<std::vector<Handle<AllocatedImage>>, FRAMES_IN_FLIGHT>
        imagesToFree;

    // Descriptor array for textures this frame
    std::vector<VkDescriptorImageInfo> passImageInfos;
    // Pass image handle to image info
    std::unordered_map<Handle<AllocatedImage>, uint32_t> passTextureIndices;

    std::unordered_set<Handle<RenderPass>> setupPasses;

    uint32_t currentFrame = 0;
    VkExtent2D extent;
    std::unordered_map<Handle<RenderPass>, uint32_t> passesQueues;

    std::array<Queue, QUEUE_COUNT> queues;

    VkBuffer indiceBuffer;

    VkDescriptorSet baseDescriptorSet;

    VkDevice device;

    friend class ExecutionPlan;
    friend class Passes::PassFriend;
};

}