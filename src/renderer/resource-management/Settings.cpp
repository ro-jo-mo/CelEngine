#include "renderer/resource-management/Settings.h"

#include "ecs/Resource.h"
#include "ui/DebugUi.h"

#include <imgui.h>

void
Cel::Renderer::render_settings_ui(Resource<Ui::DebugUi>& ui,
                                  Resource<RenderSettings>& settings)
{
    if (!ui->visible) {
        return;
    }

    if (ImGui::Begin("Renderer")) {

        const char* views[] = { "Off",       "Albedo",   "Normals",
                                "Roughness", "Metallic", "Depth" };

        static int selected_view_index = 0;

        const char* preview_view = views[selected_view_index];

        if (ImGui::BeginCombo("Debug View", preview_view)) {
            for (int n = 0; n < IM_COUNTOF(views); n++) {
                const bool is_selected = (selected_view_index == n);
                if (ImGui::Selectable(views[n], is_selected))
                    selected_view_index = n;

                // Set the initial focus when opening the combo (scrolling +
                // keyboard navigation focus)
                if (is_selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        settings->view =
            static_cast<RenderSettings::DebugView>(selected_view_index);
    }
    ImGui::End();
}
