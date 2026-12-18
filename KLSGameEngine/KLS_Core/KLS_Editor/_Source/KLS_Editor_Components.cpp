#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <imgui.h>

namespace KLS
{
    namespace core
    {

        void KLS_Editor::showComponents()
        {
            if (!isVisible(KLS_ID_PANE_COMPONENTS)) return;

            if (ImGui::Begin("Components###KLS_Components",
                &m_Visible[KLS_ID_PANE_COMPONENTS]))
            {
                KLS_ECSWorld* world = getECSWorld();

                // Validate selection.
                if (world == nullptr ||
                    m_SelectedInfo.m_Type == KLS_SelectionType::None ||
                    !m_SelectedInfo.selectedEntity.isValid() ||
                    !world->isAlive(m_SelectedInfo.selectedEntity))
                {
                    ImGui::TextDisabled("Select an entity in the Scene Hierarchy.");
                }
                else
                {
                    const KLS_Entity entity = m_SelectedInfo.selectedEntity;

                    // Display selected entity.
                    std::string entityName;
                    world->getEntityName(entity, entityName);

                    ImGui::Text("%s", entityName.empty()
                        ? "Unnamed Entity"
                        : entityName.c_str());

                    ImGui::Separator();

                    // Retrieve component inventory.
                    const std::vector<KLS_ECSComponentInfo> components =
                        world->getEntityComponents(entity);

                    if (components.empty())
                    {
                        ImGui::TextDisabled("This entity has no components.");
                    }

                    for (size_t componentIndex = 0;
                        componentIndex < components.size();
                        ++componentIndex)
                    {
                        const KLS_ECSComponentInfo& component = components[componentIndex];

                        ImGui::PushID(component.m_Name.c_str());

                        const bool isSelected =
                            m_SelectedInfo.m_Type == KLS_SelectionType::Component &&
                            m_SelectedInfo.m_ComponentName == component.m_Name;

                        // Expand the selected component initially.
                        ImGui::SetNextItemOpen(isSelected, ImGuiCond_Once);

                        if (ImGui::CollapsingHeader(
                            component.m_Name.c_str(),
                            ImGuiTreeNodeFlags_None))
                        {
                            ImGui::Indent();

                            if (!component.m_HasReflection)
                            {
                                ImGui::TextDisabled("No reflection metadata available.");

                                ImGui::Unindent();
                                ImGui::PopID();
                                continue;
                            }

                            if (!component.m_ReflectionName.empty())
                            {
                                ImGui::TextDisabled(
                                    "Reflection: %s (Version %u)",
                                    component.m_ReflectionName.c_str(),
                                    component.m_ReflectionVersion
                                );
                            }

                            if (component.m_Fields.empty())
                            {
                                ImGui::TextDisabled("No editable fields.");
                            }

                            for (size_t fieldIndex = 0;
                                fieldIndex < component.m_Fields.size();
                                ++fieldIndex)
                            {
                                const KLS_ECSFieldInfo& field =
                                    component.m_Fields[fieldIndex];

                                ImGui::PushID(static_cast<int>(fieldIndex));

                                if (field.m_Values.empty())
                                {
                                    ImGui::TextDisabled("%s: No value",
                                        field.m_Name.c_str());

                                    ImGui::PopID();
                                    continue;
                                }

                                // Display each element of the reflected field.
                                for (size_t elementIndex = 0;
                                    elementIndex < field.m_Values.size();
                                    ++elementIndex)
                                {
                                    std::string label = field.m_Name;

                                    if (field.m_Values.size() > 1)
                                    {
                                        label += "[" +
                                            std::to_string(elementIndex) + "]";
                                    }

                                    const std::string& storedValue =
                                        field.m_Values[elementIndex];

                                    ImGui::PushID(static_cast<int>(elementIndex));

                                    switch (field.m_Kind)
                                    {
                                    case KLS_ECSFieldKind::Float32:
                                    {
                                        float value = std::strtof(
                                            storedValue.c_str(), nullptr);

                                        if (ImGui::DragFloat(
                                            label.c_str(),
                                            &value,
                                            0.01f))
                                        {
                                            world->setEntityComponentField(
                                                entity,
                                                component.m_Name,
                                                field.m_Name,
                                                static_cast<std::uint32_t>(elementIndex),
                                                static_cast<double>(value)
                                            );
                                        }

                                        break;
                                    }

                                    case KLS_ECSFieldKind::UInt32:
                                    {
                                        std::uint32_t value =
                                            static_cast<std::uint32_t>(
                                                std::strtoul(
                                                    storedValue.c_str(),
                                                    nullptr,
                                                    10
                                                )
                                                );

                                        if (ImGui::InputScalar(
                                            label.c_str(),
                                            ImGuiDataType_U32,
                                            &value))
                                        {
                                            world->setEntityComponentField(
                                                entity,
                                                component.m_Name,
                                                field.m_Name,
                                                static_cast<std::uint32_t>(elementIndex),
                                                static_cast<double>(value)
                                            );
                                        }

                                        break;
                                    }

                                    case KLS_ECSFieldKind::UInt64:
                                    {
                                        ImGui::Text(
                                            "%s: %s",
                                            label.c_str(),
                                            storedValue.c_str()
                                        );

                                        break;
                                    }

                                    default:
                                    {
                                        ImGui::TextDisabled(
                                            "%s: Unsupported field type",
                                            label.c_str()
                                        );

                                        break;
                                    }
                                    }

                                    ImGui::PopID();
                                }

                                ImGui::PopID();
                            }

                            ImGui::Unindent();
                        }

                        ImGui::PopID();
                    }
                }
            }

            ImGui::End();
        }



    } // namespace core
} // namespace KLS
