#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <imgui.h>

namespace KLS
{
    namespace core
    {
        void KLS_Editor::showSceneHierarchy()
        {
            if (!isVisible(KLS_ID_PANE_SCENEHIERARCHY)) return;

            if (ImGui::Begin("Scene Hierarchy###KLS_SceneHierarchy",
                &m_Visible[KLS_ID_PANE_SCENEHIERARCHY]))
            {
                struct EntityInfo
                {
                    KLS_Entity m_Entity;
                    std::string m_Name;
                    std::vector<KLS_ECSComponentInfo> m_Components;
                };

                std::vector<EntityInfo> entities;

                KLS_ECSWorld* world = getECSWorld();

                // Collect entities.
                if (world != nullptr)
                {
                    world->forEach<KLSC_Transform>(
                        [&entities, world](KLS_Entity entity, const KLSC_Transform& transform)
                        {
                            EntityInfo info;
                            info.m_Entity = entity;

                            world->getEntityName(entity, info.m_Name);

                            if (info.m_Name.empty())
                            {
                                info.m_Name = "Unnamed Entity";
                            }

                            info.m_Components = world->getEntityComponents(entity);

                            entities.emplace_back(std::move(info));
                        }
                    );
                }

                // Sort entities by name.
                std::sort(
                    entities.begin(),
                    entities.end(),
                    [](const EntityInfo& a, const EntityInfo& b)
                    {
                        return a.m_Name < b.m_Name;
                    }
                );

                // Draw hierarchy.
                ImGui::BeginChild("SceneHierarchyContent");

                for (const EntityInfo& info : entities)
                {
                    // Use the entity ID for a stable ImGui identifier.
                    //ImGui::PushID(info.m_Entity.getWorldId());
                    const std::string entityId = std::to_string(info.m_Entity.getBackendId());
                    ImGui::PushID(entityId.c_str());

                    ImGuiTreeNodeFlags entityFlags =
                        ImGuiTreeNodeFlags_OpenOnArrow |
                        ImGuiTreeNodeFlags_SpanAvailWidth;

                    // Highlight selected entity.
                    if (m_SelectedInfo.m_Type == KLS_SelectionType::Entity &&
                        m_SelectedInfo.selectedEntity == info.m_Entity)
                    {
                        entityFlags |= ImGuiTreeNodeFlags_Selected;
                    }

                    bool entityOpen = ImGui::TreeNodeEx(
                        "Entity",
                        entityFlags,
                        "%s",
                        info.m_Name.c_str()
                    );

                    // Entity selection.
                    if (ImGui::IsItemClicked())
                    {
                        if (m_SelectedInfo.m_Type != KLS_SelectionType::Entity ||
                            m_SelectedInfo.selectedEntity != info.m_Entity)
                        {
                            m_SelectedInfo.selectedEntity = info.m_Entity;
                            m_SelectedInfo.m_ComponentName = KLS_DEFAULT_STRING;
                            m_SelectedInfo.m_Type = KLS_SelectionType::Entity;
                            m_SelectedInfo.m_Dirty = true;
                        }
                    }

                    // Draw components.
                    if (entityOpen)
                    {
                        for (size_t i = 0; i < info.m_Components.size(); ++i)
                        {
                            const KLS_ECSComponentInfo& component = info.m_Components[i];

                            ImGui::PushID(static_cast<int>(i));

                            ImGuiTreeNodeFlags componentFlags =
                                ImGuiTreeNodeFlags_Leaf |
                                ImGuiTreeNodeFlags_NoTreePushOnOpen |
                                ImGuiTreeNodeFlags_SpanAvailWidth;

                            // Highlight selected component.
                            if (m_SelectedInfo.m_Type == KLS_SelectionType::Component &&
                                m_SelectedInfo.selectedEntity == info.m_Entity &&
                                m_SelectedInfo.m_ComponentName == component.m_Name)
                            {
                                componentFlags |= ImGuiTreeNodeFlags_Selected;
                            }

                            ImGui::TreeNodeEx(
                                "Component",
                                componentFlags,
                                "%s",
                                component.m_Name.c_str()
                            );

                            // Component selection.
                            if (ImGui::IsItemClicked())
                            {
                                if (m_SelectedInfo.m_Type != KLS_SelectionType::Component ||
                                    m_SelectedInfo.selectedEntity != info.m_Entity ||
                                    m_SelectedInfo.m_ComponentName != component.m_Name)
                                {
                                    m_SelectedInfo.selectedEntity = info.m_Entity;
                                    m_SelectedInfo.m_ComponentName = component.m_Name;
                                    m_SelectedInfo.m_Type = KLS_SelectionType::Component;
                                    m_SelectedInfo.m_Dirty = true;
                                }
                            }

                            ImGui::PopID();
                        }

                        ImGui::TreePop();
                    }

                    ImGui::PopID();
                }

                ImGui::EndChild();
            }

            ImGui::End();
        }

    } // namespace core
} // namespace KLS