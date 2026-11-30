#include "renderer/passes/DrawMeshes.h"

#include "renderer/asset/AssetServer.h"
#include "renderer/components/SceneData.h"
#include "renderer/passes/Passes.h"
#include "renderer/render-graph/PassBuilder.h"
#include "renderer/render-graph/PassServer.h"
#include "renderer/render-graph/RenderGraph.h"
#include "renderer/resource-management/PipelineBuilder.h"
#include "renderer/resource-management/Queues.h"
#include "renderer/resource-management/Settings.h"
#include "renderer/vulkan/VulkanHelpers.h"

namespace {

const auto indirectDataPass =
    Cel::Renderer::Passes::HandleAllocator::allocate_pass(
        "mesh_draw_indirect_pass");

const auto indirectStagingBuffer =
    Cel::Renderer::Passes::HandleAllocator::allocate_buffer(
        "mesh_draw_indirect_staging_buffer");

const auto indirectBuffer =
    Cel::Renderer::Passes::HandleAllocator::allocate_buffer(
        "mesh_draw_indirect_buffer");

}

void
Cel::Renderer::Passes::register_indirect_draw_data_pass(
    Resource<RenderGraph::Graph>& graph)
{
    auto pass =
        RenderGraph::PassBuilder(indirectDataPass).set_queue(Queues::transfer);

    pass.create_buffer(indirectBuffer,
                       true,
                       MAX_ENTITIES * sizeof(VkDrawIndexedIndirectCommand),
                       VK_BUFFER_USAGE_2_TRANSFER_DST_BIT |
                           VK_BUFFER_USAGE_2_INDIRECT_BUFFER_BIT,
                       VMA_MEMORY_USAGE_GPU_ONLY)
        .upload_buffer(MAX_ENTITIES * sizeof(VkDrawIndexedIndirectCommand),
                       indirectStagingBuffer,
                       indirectBuffer);
    graph->add_setup_pass(pass.build());
}

void
Cel::Renderer::Passes::create_indirect_draw_data(
    Query<Get<Entity, Handle<Asset::Primitive>, Handle<Asset::Material>>>&
        renderables,
    ParallelResource<RenderGraph::PassServer>& passServer,
    Resource<Asset::AssetServer>& assetServer,
    Resource<SceneData>& scene)
{
    VkCommandBuffer cmd;
    {
        cmd = passServer.write()->get_cmd_buffer(indirectDataPass);
    }

    auto access = passServer.partial_read();

    if (renderables.size() == 0) {
        return;
    }

    std::vector<VkDrawIndexedIndirectCommand> indirectCalls;

    indirectCalls.reserve(renderables.size());

    for (const auto& [entity, primHandle, matHandle] : renderables) {

        auto index = scene->get_entity_index(entity);

        auto mesh = assetServer->get_primitive(primHandle);

        VkDrawIndexedIndirectCommand call{
            .indexCount = mesh.indexCount,
            .instanceCount = 1,
            .firstIndex = mesh.firstIndex,
            .vertexOffset = mesh.vertexOffset,
            // Mark first instance as the index into entity data
            .firstInstance = index
        };

        indirectCalls.push_back(call);
    }

    // copy into buffer
    // We want all this data to be gpu local
    // We could simply create a large staging buffer and reuse it for each
    // upload, which might perform better
    // Alternatively an upload queue might be
    // beneficial as well

    Utils::upload_to_buffer(cmd,
                            indirectCalls.data(),
                            indirectCalls.size() *
                                sizeof(VkDrawIndexedIndirectCommand),
                            access->get_resource(indirectBuffer),
                            0,
                            access->get_resource(indirectStagingBuffer));
}

void
Cel::Renderer::Passes::register_draw_mesh_pass(
    Resource<Asset::AssetServer>& server,
    Resource<RenderGraph::Graph>& graph,
    Resource<RenderExtent>& extent)
{
    auto pass =
        RenderGraph::PassBuilder(drawMeshPass).set_queue(Queues::graphics);

    pass.create_image(Passes::drawImage,
                      false,
                      VK_FORMAT_R16G16B16A16_SFLOAT,
                      extent->extent3d(),
                      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                          VK_IMAGE_USAGE_SAMPLED_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT)
        .create_image(Passes::depthImage,
                      false,
                      VK_FORMAT_D32_SFLOAT,
                      extent->extent3d(),
                      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                          VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                      VK_IMAGE_ASPECT_DEPTH_BIT)
        .write_image(Passes::drawImage,
                     VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                         VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
        .write_image(Passes::depthImage,
                     VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                         VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                     VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL)
        .read_buffer(indirectBuffer,
                     VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
                     VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT);

    server->declare_scene_access(pass);

    graph->add_pass(pass.build());
}

void
Cel::Renderer::Passes::draw_mesh(
    Query<Get<Entity, Handle<Asset::Primitive>, Handle<Asset::Material>>>&
        renderables,
    ParallelResource<RenderGraph::PassServer>& passServer,
    Resource<RenderSettings>& settings)
{

    VkCommandBuffer cmd;
    {
        cmd = passServer.write()->get_cmd_buffer(drawMeshPass);
    }

    if (renderables.size() == 0) {
        return;
    }

    auto access = passServer.partial_read();

    auto guard = Utils::begin_rendering(
        cmd,
        access->get_resource(Passes::drawImage).imageView,
        access->get_resource(Passes::depthImage).imageView,
        access->get_extent());

    static auto pipeline =
        PipelineBuilder(access->get_device())
            .add_shader_module("geometry", VK_SHADER_STAGE_VERTEX_BIT)
            .add_shader_module("lighting\\lit", VK_SHADER_STAGE_FRAGMENT_BIT)
            .build();

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);

    const auto debugPush = static_cast<uint32_t>(settings->view);

    vkCmdPushConstants(cmd,
                       pipeline.pipelineLayout,
                       VK_SHADER_STAGE_ALL,
                       0,
                       sizeof(debugPush),
                       &debugPush);

    const auto& indirect = access->get_resource(indirectBuffer);

    // Lastly execute indirect draw
    vkCmdDrawIndexedIndirect(cmd,
                             indirect.buffer,
                             0,
                             renderables.size(),
                             sizeof(VkDrawIndexedIndirectCommand));
}
