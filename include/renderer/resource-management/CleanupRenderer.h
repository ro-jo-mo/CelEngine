#pragma once
#include "../asset/AssetServer.h"
#include "../components/RenderTypes.h"
#include "DeletionQueue.h"
#include "ecs/System.h"

namespace Cel::Renderer {

void
cleanup_renderer(Resource<FinalCleanup>& cleanup,
                 Resource<VulkanContext>& context,
                 Resource<Asset::AssetServer>& assetServer,
                 Resource<Asset::SharedAssetData>& shared,
                 Resource<VulkanResourceManager>& resourceManager,
                 ParallelResource<RenderGraph::PassServer>& passServer);

}