#include "renderer/resource-management/CleanupRenderer.h"

#include "renderer/components/RenderTypes.h"

void
Cel::Renderer::cleanup_renderer(
    Resource<FinalCleanup>& cleanup,
    Resource<VulkanContext>& context,
    Resource<Asset::AssetServer>& assetServer,
    Resource<Asset::SharedAssetData>& shared,
    Resource<VulkanResourceManager>& resourceManager,
    ParallelResource<RenderGraph::PassServer>& passServer)
{
    vkDeviceWaitIdle(context->device);

    assetServer->cleanup();
    shared->samplers.cleanup();

    passServer.absolute()->cleanup();

    resourceManager->cleanup();

    cleanup->flush();
}
