#include "core/App.h"
#include "core/CorePlugin.h"
#include "renderer/asset/AssetServer.h"
#include "renderer/components/Camera.h"
#include "renderer/components/RenderPlugin.h"

#define GLM_ENABLE_EXPERIMENTAL
#include "input/Input.h"
#include "renderer/components/RenderComponents.h"
#include "renderer/components/Window.h"
#include "renderer/passes/PassPlugin.h"
#include "renderer/render-graph/RenderGraphPlugin.h"
#include "ui/DebugUi.h"

#include <fastgltf/types.hpp>
#include <glm/gtx/string_cast.hpp>
#include <imgui.h>

using namespace Cel;

struct RotateMe
{};

struct PlayerCamera
{
    float totalX = 0;
    float totalY = 0;
};

void
spawn_camera(Resource<World>& world)
{
    world->spawn(Renderer::Camera::Camera3d(90, 0.1, 1000), PlayerCamera{});
}

void
spawn_asset(Resource<World>& world,
            Resource<Renderer::Asset::AssetServer>& server)
{
    auto helmet = server->load_gltf("../../examples/assets/helmet.glb", {});
    auto horse = server->load_gltf("../../examples/assets/horse.glb", {});

    // Spawn a parent class that we rotate for fun (test transform propagation)
    world->spawn(RotateMe{}).with_children([&](ChildBuilder builder) {
        auto child = builder.spawn(Position{ 0, 0, -1 }, RotateMe{});
        server->add_scene_to_entity(child.get(), helmet);
    });
    server->add_scene_to_entity(
        world->spawn(Position{ 0, 0, 5 })
            .with_children([](ChildBuilder builder) {
                builder.spawn(RotateMe{})
                    .with_children([](ChildBuilder builder) {
                        builder.spawn(
                            Position{ 2, 0, 0 },
                            Renderer::PointLight{ .colour = { 0, 0, 1 },
                                                  .intensity = 2.0 });
                        builder.spawn(
                            Position{ -2, 0, 0 },
                            Renderer::PointLight{ .colour = { 1, 0, 0 },
                                                  .intensity = 2.0 });
                    });
            })
            .get(),
        helmet);

    server->add_scene_to_entity(
        world->spawn(Position{ 0, 0, 15 }, RotateMe{}).get(), horse);

    world->spawn(Renderer::DirectionalLight{
        .direction = glm::normalize(glm::vec3{ 0, -1, -0.2 }),
        .colour = { 1, 0.9, 0.85 },
        .intensity = 1.0 });
}

void
spin_it(Query<Get<RotateMe, Rotation>>& query, Resource<Time>& time)
{
    const auto rot = glm::angleAxis(time->delta_time(), glm::vec3(0, 1, 0));
    for (auto [_, rotation] : query) {
        rotation.rotation *= rot;
    }
}

void
camera_controller(
    Query<Get<Renderer::Camera, PlayerCamera, Rotation, Position>>& query,
    Resource<Input::Input>& input,
    Resource<Renderer::Window>& window,
    Resource<Time>& time)
{
    constexpr float SENSITIVITY = 0.07;
    constexpr float SPEED = 3.0;

    auto mouse = input->mouse_delta() * SENSITIVITY;
    auto scroll = input->mouse_scroll();

    auto rotation = glm::angleAxis(mouse.x, glm::vec3(0, 1, 0));
    rotation *= glm::angleAxis(mouse.y, glm::vec3(1, 0, 0));

    auto translation = glm::vec3(0.0);

    if (input->key_held(SDL_SCANCODE_A)) {
        translation.x -= 1;
    }
    if (input->key_held(SDL_SCANCODE_D)) {
        translation.x += 1;
    }
    if (input->key_held(SDL_SCANCODE_W)) {
        translation.z += 1;
    }
    if (input->key_held(SDL_SCANCODE_S)) {
        translation.z -= 1;
    }
    if (input->key_held(SDL_SCANCODE_SPACE)) {
        translation.y += 1;
    }
    if (input->key_held(SDL_SCANCODE_LCTRL)) {
        translation.y -= 1;
    }

    translation *= SPEED;

    for (auto [cam, ms, rot, pos] : query) {
        ms.totalX += mouse.x * SENSITIVITY;
        ms.totalY += mouse.y * SENSITIVITY;

        rot.rotation = glm::angleAxis(ms.totalX, glm::vec3(0.0, 1.0, 0)) *
                       glm::angleAxis(ms.totalY, glm::vec3(1.0, 0, 0));

        cam.fov -= scroll.y;

        pos.position += rot.rotation * translation * time->delta_time();
    }

    if (input->mouse_button_down(SDL_BUTTON_RIGHT)) {
        using enum Renderer::Window::CursorState::GrabMode;
        auto& grabMode = window->cursorState.grabMode;
        grabMode = grabMode == Locked ? Off : Locked;
    }
}

class MyPlugin
{
  public:
    void build(PluginManager& manager)
    {
        manager.add_system(Startup::Start, spawn_camera);
        manager.add_system(Startup::Start, spawn_asset);
        manager.add_system(MainUpdate::Update, spin_it);
        manager.add_system(MainUpdate::Last, camera_controller);
    }
};

int
main()
{
    App ecs;
    ecs.add_plugin<CorePlugin>()
        .add_plugin<Renderer::RenderPlugin>()
        .add_plugin<Renderer::RenderGraph::RenderGraphPlugin>()
        .add_plugin<Renderer::Passes::PassPlugin>()
        .add_plugin<Ui::DebugUiPlugin>()
        .add_plugin<MyPlugin>();
    ecs.start<Startup>()
        .loop<FixedSchedule<PhysicsUpdate, 50>,
              DynamicSchedule<MainUpdate>,
              DynamicSchedule<Render>>()
        .end<TearDown>();

    return 0;
}