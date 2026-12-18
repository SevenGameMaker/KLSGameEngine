
#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>

class myApplication;

constexpr UINT IDC_EDITOR_FRUSTUM_CULLING = 1001;
constexpr UINT IDC_EDITOR_OFFSCREEN_DEMO = 1002;
constexpr UINT IDC_EDITOR_SIMULATION_PAUSED = 1003;
constexpr UINT IDC_EDITOR_SIMULATION_STEP = 1004;
constexpr UINT IDC_EDITOR_ENTITY_SELECTION = 1005;
constexpr UINT IDC_EDITOR_CREATE_ENTITY = 1006;
constexpr UINT IDC_EDITOR_DELETE_ENTITY = 1007;
enum class AssetReferenceKind : std::uint8_t { Mesh, Material, SubmeshMaterial, TerrainHeightmap, TerrainMaterial };

class CPropertiesToolBar : public CMFCToolBar
{
public:
	virtual void OnUpdateCmdUI(CFrameWnd* /*pTarget*/, BOOL bDisableIfNoHndler)
	{
		CMFCToolBar::OnUpdateCmdUI((CFrameWnd*) GetOwner(), bDisableIfNoHndler);
	}

	virtual BOOL AllowShowOnList() const { return FALSE; }
};

class CPropertiesWnd : public CDockablePane
{
// Construction
public:
	CPropertiesWnd() noexcept;

	void AdjustLayout();
	void RefreshWorkbench(myApplication* engine);

// Attributes
public:
	void SetVSDotNetLook(BOOL bSet)
	{
		m_wndPropList.SetVSDotNetLook(bSet);
		m_wndPropList.SetGroupNameFullWidth(bSet);
	}

protected:
	CFont m_fntPropList;
	CComboBox m_wndObjectCombo;
	CComboBox m_wndEntityCombo;
	CPropertiesToolBar m_wndToolBar;
	CMFCPropertyGridCtrl m_wndPropList;
	CButton m_wndCullingCheck;
	CButton m_wndOffscreenCheck;
	CButton m_wndPauseCheck;
	CButton m_wndStepButton;
	CButton m_wndCreateEntityButton;
	CButton m_wndDeleteEntityButton;
	std::uint64_t m_NextEntitySerial = 1;
	std::vector<std::pair<int, std::string>> m_LastLevels;
	std::vector<KLS::core::KLS_Entity> m_LastEntities;
	KLS::core::KLS_Entity m_SelectedEntity;
	KLS::core::KLS_Entity m_LastInspectedEntity;
	std::string m_LastEntityStructureSnapshot;
	bool m_HasInspectedEntity = false;
	struct EditableFieldBinding final
	{
		std::string m_ComponentName;
		std::string m_FieldName;
		std::uint32_t m_ElementIndex = 0;
		KLS::core::KLS_ECSFieldKind m_Kind = KLS::core::KLS_ECSFieldKind::Float32;
	};
	struct AssetPropertyBinding final
	{
		AssetReferenceKind m_Kind = AssetReferenceKind::Mesh;
		std::uint32_t m_Index = 0;
		std::vector<std::pair<std::string, KLS::core::KLS_AssetId>> m_Options;
	};
	std::unordered_map<std::string, CMFCPropertyGridProperty*> m_ComponentFieldProperties;
	std::unordered_map<CMFCPropertyGridProperty*, EditableFieldBinding> m_EditableComponentFields;
	std::unordered_map<CMFCPropertyGridProperty*, AssetPropertyBinding> m_EditableAssetProperties;
	std::string m_LastWorkbenchSnapshot;
	bool m_HasWorkbenchSnapshot = false;
	bool m_EngineAvailabilityKnown = false;
	bool m_EngineAvailable = false;

// Implementation
public:
	virtual ~CPropertiesWnd();

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnExpandAllProperties();
	afx_msg void OnUpdateExpandAllProperties(CCmdUI* pCmdUI);
	afx_msg void OnSortProperties();
	afx_msg void OnUpdateSortProperties(CCmdUI* pCmdUI);
	afx_msg void OnProperties1();
	afx_msg void OnUpdateProperties1(CCmdUI* pCmdUI);
	afx_msg void OnProperties2();
	afx_msg void OnUpdateProperties2(CCmdUI* pCmdUI);
	afx_msg void OnSetFocus(CWnd* pOldWnd);
	afx_msg void OnSettingChange(UINT uFlags, LPCTSTR lpszSection);
	afx_msg void OnLevelSelectionChanged();
	afx_msg void OnEntitySelectionChanged();
	afx_msg void OnCreateEntityClicked();
	afx_msg void OnDeleteEntityClicked();
	afx_msg void OnUpdateCreateEntity(CCmdUI* pCmdUI);
	afx_msg void OnUpdateDeleteEntity(CCmdUI* pCmdUI);
	afx_msg void OnFrustumCullingClicked();
	afx_msg void OnOffscreenDemoClicked();
	afx_msg void OnSimulationPauseClicked();
	afx_msg void OnSimulationStepClicked();
	afx_msg void OnUpdateSimulationStep(CCmdUI* pCmdUI);
	afx_msg LRESULT OnPropertyChanged(WPARAM wParam, LPARAM lParam);
	void RefreshEntityInspector(KLS::core::KLS_ECSWorld* world, std::string& snapshot);

	DECLARE_MESSAGE_MAP()

	void InitPropList();
	void SetPropListFont();

	int m_nComboHeight;
};

