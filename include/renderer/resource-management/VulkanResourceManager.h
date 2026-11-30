#pragma once

#include "common/Handle.h"
#include "renderer/passes/HandleAllocator.h"

#include <ranges>
#include <unordered_set>

namespace Cel::Renderer {
class BranchingResourceTracker;
namespace RenderGraph {
class Graph;
}

// Tracks the state of vulkan buffers & images
// There is an assumption that the only accesses to these resources are through
// the rendergraph
class VulkanResourceManager
{
  public:
    VulkanResourceManager(VkDevice device, VmaAllocator allocator);

    // At this stage only a handle is returned. No resource is actually
    // allocated
    Handle<AllocatedBuffer> get_handle_from_requirements(
        BufferRequirements requirements,
        const std::string& name);

    Handle<AllocatedImage> get_handle_from_requirements(
        const ImageRequirements& requirements,
        const std::string& name);

    // It's at this stage that the resource is actually created, assuming it
    // hasn't already
    AllocatedBuffer& get_resource_from_handle(Handle<AllocatedBuffer> handle,
                                              bool strictAliasing = false);

    AllocatedImage& get_resource_from_handle(Handle<AllocatedImage> handle,
                                             bool strictAliasing = false);

    [[nodiscard]] const BufferAccess& get_resource_state(
        Handle<AllocatedBuffer> handle) const;

    [[nodiscard]] const ImageAccess& get_resource_state(
        Handle<AllocatedImage> handle) const;

    [[nodiscard]] bool does_resource_exist(
        Handle<AllocatedBuffer> handle) const;

    [[nodiscard]] bool does_resource_exist(Handle<AllocatedImage> handle) const;

    [[nodiscard]] const BufferRequirements& get_requirements(
        Handle<AllocatedBuffer> handle) const;

    [[nodiscard]] const ImageRequirements& get_requirements(
        Handle<AllocatedImage> handle) const;

    /**
     * This resource is no longer in use and can be safely deleted
     */
    void free_resource(Handle<AllocatedBuffer> handle);
    void free_resource(Handle<AllocatedImage> handle);

    [[nodiscard]] BranchingResourceTracker branch_tracker() const;

    void update(const BranchingResourceTracker& tracker);

    void cleanup();

    VkDevice device;

  protected:
    static bool is_compatible(const BufferRequirements& actual,
                              const BufferRequirements& requested);

    static bool is_compatible(const ImageRequirements& actual,
                              const ImageRequirements& requested);

    // Return an index to the best match for these requirements
    // UINT32_MAX means no match
    uint32_t alias_resource(const BufferRequirements& requirements);
    uint32_t alias_resource(const ImageRequirements& requirements);

    // Not happy with this naming. Not obvious that it takes zero ownership.
    [[nodiscard]] AllocatedBuffer allocate(
        Handle<AllocatedBuffer> handle) const;
    [[nodiscard]] AllocatedImage allocate(Handle<AllocatedImage> handle) const;

    void deallocate(const AllocatedBuffer& buffer) const;

    void deallocate(const AllocatedImage& image) const;

    template<typename Res, typename Req>
    class ResourcePool
    {
      public:
        explicit ResourcePool(VulkanResourceManager* manager)
            : manager(manager)
        {
        }

        Handle<Res> create_handle(Req req, const std::string& name);

        Res& get_or_allocate(Handle<Res> handle);

        Res& alias(Handle<Res> handle, uint32_t index);

        void free(Handle<Res> handle);

        void mark_dirty(Handle<Res> handle);

        void mark_clean(Handle<Res> handle);

        void flush();

        void cleanup();

        std::unordered_map<Handle<Res>, Req> requirements;
        // We reuse handles that have been freed
        std::vector<Handle<Res>> reusableHandles;

        // A handle is freed when the user marks it as free
        // Then the allocated resource is added to "freed
        std::vector<std::tuple<Res, Req, typename Req::Access>> freed;

        std::unordered_map<Handle<Res>, Res> allocations;

        std::unordered_map<Handle<Res>, typename Req::Access> states;

        // resource is dirty if in this set
        std::unordered_set<Handle<Res>> dirty;

        VulkanResourceManager* manager;
    };

    ResourcePool<AllocatedBuffer, BufferRequirements> bufferPool{ this };
    ResourcePool<AllocatedImage, ImageRequirements> imagePool{ this };

    VmaAllocator allocator;

    friend class RenderGraph::Graph;
    friend class BranchingResourceTracker;
};

template<typename Res, typename Req>
Handle<Res>
VulkanResourceManager::ResourcePool<Res, Req>::create_handle(
    Req req,
    const std::string& name)
{
    Handle<Res> handle;
    if (reusableHandles.empty()) {
        handle = Passes::HandleAllocator::allocate_handle<Res>(name);
    } else {
        // pop back
        handle = reusableHandles.back();
        reusableHandles.pop_back();
    }

    requirements.emplace(handle, req);

    return handle;
}

template<typename Res, typename Req>
Res&
VulkanResourceManager::ResourcePool<Res, Req>::get_or_allocate(
    Handle<Res> handle)
{
    if (allocations.contains(handle)) {
        return allocations.at(handle);
    }

    auto index = manager->alias_resource(requirements.at(handle));

    if (index != UINT32_MAX) {
        return alias(handle, index);
    }

    // Else allocate new
    allocations.emplace(handle, manager->allocate(handle));

    // Set state to none
    states.emplace(handle, typename Req::Access{});

    return allocations.at(handle);
}

template<typename Res, typename Req>
Res&
VulkanResourceManager::ResourcePool<Res, Req>::alias(Handle<Res> handle,
                                                     uint32_t index)
{
    auto& tuple = freed[index];

    auto& res = (*allocations.emplace(handle, get<0>(tuple)).first).second;

    states.emplace(handle, get<2>(tuple));

    freed.erase(freed.begin() + index);

    return res;
}

template<typename Res, typename Req>
void
VulkanResourceManager::ResourcePool<Res, Req>::free(Handle<Res> handle)
{
    freed.emplace_back(
        allocations.at(handle), requirements.at(handle), states.at(handle));

    reusableHandles.push_back(handle);

    requirements.erase(handle);
    allocations.erase(handle);
    states.erase(handle);
}

template<typename Res, typename Req>
void
VulkanResourceManager::ResourcePool<Res, Req>::mark_dirty(Handle<Res> handle)
{
    dirty.emplace(handle);
}

template<typename Res, typename Req>
void
VulkanResourceManager::ResourcePool<Res, Req>::mark_clean(Handle<Res> handle)
{
    dirty.erase(handle);
}

template<typename Res, typename Req>
void
VulkanResourceManager::ResourcePool<Res, Req>::flush()
{
    for (const auto& res : freed) {
        manager->deallocate(res);
    }

    freed.clear();
}

template<typename Res, typename Req>
void
VulkanResourceManager::ResourcePool<Res, Req>::cleanup()
{
    for (const auto& allocation : allocations | std::views::values) {
        manager->deallocate(allocation);
    }

    for (const auto& [allocation, x, xx] : freed) {
        manager->deallocate(allocation);
    }
}

}