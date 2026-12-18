
#include "pch.h"
#include "framework.h"

#include "PropertiesWnd.h"
#include "Resource.h"
#include "MainFrm.h"
#include "KLS_EditorMFC.h"
#include "myApplication.h"

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>
#include <string_view>
#include <utility>

namespace
{
	COleVariant UInt32Variant(unsigned long value)
	{
		VARIANT raw{};
		raw.vt = VT_UI4;
		raw.ulVal = static_cast<ULONG>(value);
		return COleVariant(raw);
	}

	CString FromUtf8(std::string_view text)
	{
		if (text.empty()) return CString();
		const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (required <= 0) return _T("(invalid UTF-8)");
		CString result;
		wchar_t* buffer = result.GetBuffer(required);
		const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), buffer, required);
		result.ReleaseBuffer(written);
		return result;
	}

	std::string ToUtf8(const CString& text)
	{
		if (text.IsEmpty()) return {};
		const int required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.GetString(), text.GetLength(), nullptr, 0, nullptr, nullptr);
		if (required <= 0) return {};
		std::string result(static_cast<std::size_t>(required), '\0');
		const int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.GetString(), text.GetLength(), result.data(), required, nullptr, nullptr);
		if (written != required) return {};
		return result;
	}

	std::string AssetStatusName(KLS::core::KLS_ASSET_STATUS status, bool ready)
	{
		using KLS::core::KLS_ASSET_STATUS;
		switch (status)
		{
		case KLS_ASSET_STATUS::KLSAS_LOADING: return ready ? "Reloading (last revision ready)" : "Loading";
		case KLS_ASSET_STATUS::KLSAS_LOADED: return "Ready";
		case KLS_ASSET_STATUS::KLSAS_FAILED: return "Failed";
		case KLS_ASSET_STATUS::KLSAS_UNLOADED: return "Unloaded";
		default: return "Unknown status";
		}
	}

	std::string AssetOptionLabel(const KLS::core::KLS_AssetDiagnostic& asset)
	{
		const std::string name = asset.m_DisplayName.empty() ? "(unnamed)" : asset.m_DisplayName;
		const std::string id = asset.m_AssetId.toString();
		return std::format("{} [{}] | {} | revision {}", name, id.substr(id.size() - 8),
			AssetStatusName(asset.m_Status, asset.m_Revision > 0), asset.m_Revision);
	}
}

struct InspectorAssetRow final
{
	std::string m_Label;
	std::string m_Value;
	KLS::core::KLS_AssetId m_AssetId;
	KLS::core::KLS_ASSET_TYPE m_Type = KLS::core::KLS_ASSET_TYPE::KLSAT_UNKNOWN;
	AssetReferenceKind m_Kind = AssetReferenceKind::Mesh;
	std::uint32_t m_Index = 0;
};

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

/////////////////////////////////////////////////////////////////////////////
// CResourceViewBar

CPropertiesWnd::CPropertiesWnd() noexcept
{
	m_nComboHeight = 0;
}

CPropertiesWnd::~CPropertiesWnd()
{
}

BEGIN_MESSAGE_MAP(CPropertiesWnd, CDockablePane)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_COMMAND(ID_EXPAND_ALL, OnExpandAllProperties)
	ON_UPDATE_COMMAND_UI(ID_EXPAND_ALL, OnUpdateExpandAllProperties)
	ON_COMMAND(ID_SORTPROPERTIES, OnSortProperties)
	ON_UPDATE_COMMAND_UI(ID_SORTPROPERTIES, OnUpdateSortProperties)
	ON_COMMAND(ID_PROPERTIES1, OnProperties1)
	ON_UPDATE_COMMAND_UI(ID_PROPERTIES1, OnUpdateProperties1)
	ON_COMMAND(ID_PROPERTIES2, OnProperties2)
	ON_UPDATE_COMMAND_UI(ID_PROPERTIES2, OnUpdateProperties2)
	ON_WM_SETFOCUS()
	ON_WM_SETTINGCHANGE()
	ON_CBN_SELCHANGE(1, &CPropertiesWnd::OnLevelSelectionChanged)
	ON_CBN_SELCHANGE(IDC_EDITOR_ENTITY_SELECTION, &CPropertiesWnd::OnEntitySelectionChanged)
	ON_BN_CLICKED(IDC_EDITOR_CREATE_ENTITY, &CPropertiesWnd::OnCreateEntityClicked)
	ON_BN_CLICKED(IDC_EDITOR_DELETE_ENTITY, &CPropertiesWnd::OnDeleteEntityClicked)
	ON_UPDATE_COMMAND_UI(IDC_EDITOR_CREATE_ENTITY, &CPropertiesWnd::OnUpdateCreateEntity)
	ON_UPDATE_COMMAND_UI(IDC_EDITOR_DELETE_ENTITY, &CPropertiesWnd::OnUpdateDeleteEntity)
	ON_BN_CLICKED(IDC_EDITOR_FRUSTUM_CULLING, &CPropertiesWnd::OnFrustumCullingClicked)
	ON_BN_CLICKED(IDC_EDITOR_OFFSCREEN_DEMO, &CPropertiesWnd::OnOffscreenDemoClicked)
	ON_BN_CLICKED(IDC_EDITOR_SIMULATION_PAUSED, &CPropertiesWnd::OnSimulationPauseClicked)
	ON_BN_CLICKED(IDC_EDITOR_SIMULATION_STEP, &CPropertiesWnd::OnSimulationStepClicked)
	ON_UPDATE_COMMAND_UI(IDC_EDITOR_SIMULATION_STEP, &CPropertiesWnd::OnUpdateSimulationStep)
	ON_REGISTERED_MESSAGE(AFX_WM_PROPERTY_CHANGED, &CPropertiesWnd::OnPropertyChanged)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CResourceViewBar message handlers

void CPropertiesWnd::AdjustLayout()
{
	if (GetSafeHwnd () == nullptr || (AfxGetMainWnd() != nullptr && AfxGetMainWnd()->IsIconic()))
	{
		return;
	}

	CRect rectClient;
	GetClientRect(rectClient);

	const int comboHeight = 28;
	const int comboGap = 8;
	const int rowGap = 5;
	const int checkHeight = 22;
	const int entityActionsHeight = 26;
	const int toolbarHeight = m_wndToolBar.CalcFixedLayout(FALSE, TRUE).cy;
	int y = rectClient.top;
	m_wndObjectCombo.SetWindowPos(nullptr, rectClient.left, y, rectClient.Width(), comboHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += comboHeight + comboGap;
	m_wndEntityCombo.SetWindowPos(nullptr, rectClient.left, y, rectClient.Width(), comboHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += comboHeight + rowGap;
	const int actionWidth = rectClient.Width() / 2;
	m_wndCreateEntityButton.SetWindowPos(nullptr, rectClient.left, y, actionWidth, entityActionsHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	m_wndDeleteEntityButton.SetWindowPos(nullptr, rectClient.left + actionWidth, y, rectClient.Width() - actionWidth, entityActionsHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += entityActionsHeight + rowGap;
	const int halfWidth = rectClient.Width() / 2;
	m_wndCullingCheck.SetWindowPos(nullptr, rectClient.left, y, halfWidth, checkHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	m_wndOffscreenCheck.SetWindowPos(nullptr, rectClient.left + halfWidth, y, rectClient.Width() - halfWidth, checkHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += checkHeight + rowGap;
	const int simulationRowHeight = 28;
	const int pauseWidth = rectClient.Width() / 2;
	m_wndPauseCheck.SetWindowPos(nullptr, rectClient.left, y + (simulationRowHeight - checkHeight) / 2,
		pauseWidth, checkHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	m_wndStepButton.SetWindowPos(nullptr, rectClient.left + pauseWidth, y, rectClient.Width() - pauseWidth,
		simulationRowHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += simulationRowHeight + rowGap;
	m_wndToolBar.SetWindowPos(nullptr, rectClient.left, y, rectClient.Width(), toolbarHeight, SWP_NOACTIVATE | SWP_NOZORDER);
	y += toolbarHeight + rowGap;
	const int propertyHeight = static_cast<int>((std::max)(0L, rectClient.bottom - y));
	m_wndPropList.SetWindowPos(nullptr, rectClient.left, y, rectClient.Width(), propertyHeight, SWP_NOACTIVATE | SWP_NOZORDER);
}

int CPropertiesWnd::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CDockablePane::OnCreate(lpCreateStruct) == -1)
		return -1;

	CRect rectDummy;
	rectDummy.SetRectEmpty();

	// Create combo:
	const DWORD dwViewStyle = WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_BORDER | CBS_SORT;

	if (!m_wndObjectCombo.Create(dwViewStyle, rectDummy, this, 1))
	{
		TRACE0("Failed to create Properties Combo \n");
		return -1;      // fail to create
	}
	if (!m_wndEntityCombo.Create(dwViewStyle & ~CBS_SORT, rectDummy, this, IDC_EDITOR_ENTITY_SELECTION)) return -1;
	if (!m_wndCreateEntityButton.Create(_T("Create Entity"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | BS_PUSHBUTTON,
		rectDummy, this, IDC_EDITOR_CREATE_ENTITY)) return -1;
	if (!m_wndDeleteEntityButton.Create(_T("Delete Entity"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | BS_PUSHBUTTON,
		rectDummy, this, IDC_EDITOR_DELETE_ENTITY)) return -1;

	m_nComboHeight = 24;
	if (!m_wndCullingCheck.Create(_T("Frustum culling"), WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
		rectDummy, this, IDC_EDITOR_FRUSTUM_CULLING)) return -1;
	if (!m_wndOffscreenCheck.Create(_T("Offscreen demo"), WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
		rectDummy, this, IDC_EDITOR_OFFSCREEN_DEMO)) return -1;
	if (!m_wndPauseCheck.Create(_T("Paused"), WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
		rectDummy, this, IDC_EDITOR_SIMULATION_PAUSED)) return -1;
	if (!m_wndStepButton.Create(_T("Step 1/60s"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | BS_PUSHBUTTON,
		rectDummy, this, IDC_EDITOR_SIMULATION_STEP)) return -1;

	if (!m_wndPropList.Create(WS_VISIBLE | WS_CHILD, rectDummy, this, 2))
	{
		TRACE0("Failed to create Properties Grid \n");
		return -1;      // fail to create
	}

	InitPropList();

	m_wndToolBar.Create(this, AFX_DEFAULT_TOOLBAR_STYLE, IDR_PROPERTIES);
	m_wndToolBar.LoadToolBar(IDR_PROPERTIES, 0, 0, TRUE /* Is locked */);
	m_wndToolBar.CleanUpLockedImages();
	m_wndToolBar.LoadBitmap(theApp.m_bHiColorIcons ? IDB_PROPERTIES_HC : IDR_PROPERTIES, 0, 0, TRUE /* Locked */);

	m_wndToolBar.SetPaneStyle(m_wndToolBar.GetPaneStyle() | CBRS_TOOLTIPS | CBRS_FLYBY);
	m_wndToolBar.SetPaneStyle(m_wndToolBar.GetPaneStyle() & ~(CBRS_GRIPPER | CBRS_SIZE_DYNAMIC | CBRS_BORDER_TOP | CBRS_BORDER_BOTTOM | CBRS_BORDER_LEFT | CBRS_BORDER_RIGHT));
	m_wndToolBar.SetOwner(this);

	// All commands will be routed via this control , not via the parent frame:
	m_wndToolBar.SetRouteCommandsViaFrame(FALSE);

	AdjustLayout();
	return 0;
}

void CPropertiesWnd::OnSize(UINT nType, int cx, int cy)
{
	CDockablePane::OnSize(nType, cx, cy);
	AdjustLayout();
}

void CPropertiesWnd::OnExpandAllProperties()
{
	m_wndPropList.ExpandAll();
}

void CPropertiesWnd::OnUpdateExpandAllProperties(CCmdUI* /* pCmdUI */)
{
}

void CPropertiesWnd::OnSortProperties()
{
	m_wndPropList.SetAlphabeticMode(!m_wndPropList.IsAlphabeticMode());
}

void CPropertiesWnd::OnUpdateSortProperties(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndPropList.IsAlphabeticMode());
}

void CPropertiesWnd::OnProperties1()
{
	// TODO: Add your command handler code here
}

void CPropertiesWnd::OnUpdateProperties1(CCmdUI* /*pCmdUI*/)
{
	// TODO: Add your command update UI handler code here
}

void CPropertiesWnd::OnProperties2()
{
	// TODO: Add your command handler code here
}

void CPropertiesWnd::OnUpdateProperties2(CCmdUI* /*pCmdUI*/)
{
	// TODO: Add your command update UI handler code here
}

void CPropertiesWnd::InitPropList()
{
	SetPropListFont();

	m_wndPropList.EnableHeaderCtrl(FALSE);
	m_wndPropList.EnableDescriptionArea();
	m_wndPropList.SetVSDotNetLook();
	m_wndPropList.MarkModifiedProperties();

/*
	CMFCPropertyGridProperty* pGroup1 = new CMFCPropertyGridProperty(_T("Appearance"));

	pGroup1->AddSubItem(new CMFCPropertyGridProperty(_T("3D Look"), (_variant_t) false, _T("Specifies the window's font will be non-bold and controls will have a 3D border")));

	CMFCPropertyGridProperty* pProp = new CMFCPropertyGridProperty(_T("Border"), _T("Dialog Frame"), _T("One of: None, Thin, Resizable, or Dialog Frame"));
	pProp->AddOption(_T("None"));
	pProp->AddOption(_T("Thin"));
	pProp->AddOption(_T("Resizable"));
	pProp->AddOption(_T("Dialog Frame"));
	pProp->AllowEdit(FALSE);

	pGroup1->AddSubItem(pProp);
	pGroup1->AddSubItem(new CMFCPropertyGridProperty(_T("Caption"), (_variant_t) _T("About"), _T("Specifies the text that will be displayed in the window's title bar")));

	m_wndPropList.AddProperty(pGroup1);

	CMFCPropertyGridProperty* pSize = new CMFCPropertyGridProperty(_T("Window Size"), 0, TRUE);

	pProp = new CMFCPropertyGridProperty(_T("Height"), (_variant_t) 250l, _T("Specifies the window's height"));
	pProp->EnableSpinControl(TRUE, 50, 300);
	pSize->AddSubItem(pProp);

	pProp = new CMFCPropertyGridProperty( _T("Width"), (_variant_t) 150l, _T("Specifies the window's width"));
	pProp->EnableSpinControl(TRUE, 50, 200);
	pSize->AddSubItem(pProp);

	m_wndPropList.AddProperty(pSize);

	CMFCPropertyGridProperty* pGroup2 = new CMFCPropertyGridProperty(_T("Font"));

	LOGFONT lf;
	CFont* font = CFont::FromHandle((HFONT) GetStockObject(DEFAULT_GUI_FONT));
	font->GetLogFont(&lf);

	_tcscpy_s(lf.lfFaceName, _T("Arial"));

	pGroup2->AddSubItem(new CMFCPropertyGridFontProperty(_T("Font"), lf, CF_EFFECTS | CF_SCREENFONTS, _T("Specifies the default font for the window")));
	pGroup2->AddSubItem(new CMFCPropertyGridProperty(_T("Use System Font"), (_variant_t) true, _T("Specifies that the window uses MS Shell Dlg font")));

	m_wndPropList.AddProperty(pGroup2);

	CMFCPropertyGridProperty* pGroup3 = new CMFCPropertyGridProperty(_T("Misc"));
	pProp = new CMFCPropertyGridProperty(_T("(Name)"), _T("Application"));
	pProp->Enable(FALSE);
	pGroup3->AddSubItem(pProp);

	CMFCPropertyGridColorProperty* pColorProp = new CMFCPropertyGridColorProperty(_T("Window Color"), RGB(210, 192, 254), nullptr, _T("Specifies the default window color"));
	pColorProp->EnableOtherButton(_T("Other..."));
	pColorProp->EnableAutomaticButton(_T("Default"), ::GetSysColor(COLOR_3DFACE));
	pGroup3->AddSubItem(pColorProp);

	static const TCHAR szFilter[] = _T("Icon Files(*.ico)|*.ico|All Files(*.*)|*.*||");
	pGroup3->AddSubItem(new CMFCPropertyGridFileProperty(_T("Icon"), TRUE, _T(""), _T("ico"), 0, szFilter, _T("Specifies the window icon")));

	pGroup3->AddSubItem(new CMFCPropertyGridFileProperty(_T("Folder"), _T("c:\\")));

	m_wndPropList.AddProperty(pGroup3);

	CMFCPropertyGridProperty* pGroup4 = new CMFCPropertyGridProperty(_T("Hierarchy"));

	CMFCPropertyGridProperty* pGroup41 = new CMFCPropertyGridProperty(_T("First sub-level"));
	pGroup4->AddSubItem(pGroup41);

	CMFCPropertyGridProperty* pGroup411 = new CMFCPropertyGridProperty(_T("Second sub-level"));
	pGroup41->AddSubItem(pGroup411);

	pGroup411->AddSubItem(new CMFCPropertyGridProperty(_T("Item 1"), (_variant_t) _T("Value 1"), _T("This is a description")));
	pGroup411->AddSubItem(new CMFCPropertyGridProperty(_T("Item 2"), (_variant_t) _T("Value 2"), _T("This is a description")));
	pGroup411->AddSubItem(new CMFCPropertyGridProperty(_T("Item 3"), (_variant_t) _T("Value 3"), _T("This is a description")));

	pGroup4->Expand(FALSE);
	m_wndPropList.AddProperty(pGroup4);
*/
}

void CPropertiesWnd::OnSetFocus(CWnd* pOldWnd)
{
	CDockablePane::OnSetFocus(pOldWnd);
}

void CPropertiesWnd::OnSettingChange(UINT uFlags, LPCTSTR lpszSection)
{
	CDockablePane::OnSettingChange(uFlags, lpszSection);
	SetPropListFont();
}

void CPropertiesWnd::RefreshWorkbench(myApplication* engine)
{
	static ULONGLONG s_LastRefresh = 0;
	const ULONGLONG now = ::GetTickCount64();
	if (now - s_LastRefresh < 250) return;
	s_LastRefresh = now;
	if (GetSafeHwnd() == nullptr || m_wndObjectCombo.GetSafeHwnd() == nullptr || m_wndEntityCombo.GetSafeHwnd() == nullptr) return;

	auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
	const bool engineAvailable = engine != nullptr && levels != nullptr;
	if (!m_EngineAvailabilityKnown || m_EngineAvailable != engineAvailable)
	{
		m_wndCullingCheck.EnableWindow(engineAvailable);
		m_wndOffscreenCheck.EnableWindow(engineAvailable);
		m_wndPauseCheck.EnableWindow(engineAvailable);
		m_wndStepButton.EnableWindow(engineAvailable);
		m_EngineAvailabilityKnown = true;
		m_EngineAvailable = engineAvailable;
	}

	if (!engineAvailable)
	{
		if (!m_LastLevels.empty() || m_wndObjectCombo.GetCount() != 0)
		{
			m_wndObjectCombo.ResetContent();
			m_LastLevels.clear();
		}
		if (!m_LastEntities.empty() || m_wndEntityCombo.GetCount() != 0)
		{
			m_wndEntityCombo.ResetContent();
			m_LastEntities.clear();
			m_SelectedEntity = {};
			m_HasInspectedEntity = false;
			m_ComponentFieldProperties.clear();
			m_EditableComponentFields.clear();
			m_EditableAssetProperties.clear();
		}
		if (m_HasWorkbenchSnapshot)
		{
			m_wndPropList.RemoveAll();
			m_LastWorkbenchSnapshot.clear();
			m_HasWorkbenchSnapshot = false;
		}
		return;
	}

	const int requestedLevel = levels->getNextLevelId() >= 0 ? levels->getNextLevelId() : levels->getActiveLevelId();
	std::vector<std::pair<int, std::string>> currentLevels;
	currentLevels.reserve(levels->getLevelCount());
	for (std::size_t i = 0; i < levels->getLevelCount(); ++i)
	{
		auto* listedLevel = levels->getLevelAt(i);
		if (listedLevel != nullptr)
			currentLevels.emplace_back(listedLevel->getId(), std::string(listedLevel->getName()));
	}

	const bool levelListChanged = currentLevels != m_LastLevels;
	const bool levelListOpen = m_wndObjectCombo.GetDroppedState() != FALSE;
	if (levelListChanged && !levelListOpen)
	{
		m_wndObjectCombo.SetRedraw(FALSE);
		m_wndObjectCombo.ResetContent();
		for (const auto& [levelId, levelName] : currentLevels)
		{
			CString label;
			label.Format(_T("%s  [ID %d]"), FromUtf8(levelName).GetString(), levelId);
			const int index = m_wndObjectCombo.AddString(label);
			if (index != CB_ERR && index != CB_ERRSPACE)
				m_wndObjectCombo.SetItemData(index, static_cast<DWORD_PTR>(levelId));
		}
		m_LastLevels = std::move(currentLevels);
		m_wndObjectCombo.SetRedraw(TRUE);
		m_wndObjectCombo.Invalidate(FALSE);
	}

	if (!levelListOpen)
	{
		const int selectedIndex = m_wndObjectCombo.GetCurSel();
		const int currentlySelected = selectedIndex != CB_ERR
			? static_cast<int>(m_wndObjectCombo.GetItemData(selectedIndex)) : -1;
		if (currentlySelected != requestedLevel)
		{
			for (int index = 0; index < m_wndObjectCombo.GetCount(); ++index)
			{
				if (static_cast<int>(m_wndObjectCombo.GetItemData(index)) == requestedLevel)
				{
					m_wndObjectCombo.SetCurSel(index);
					break;
				}
			}
		}
	}

	auto* activeLevel = levels->getActiveLevel();
	auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	std::vector<KLS::core::KLS_Entity> currentEntities = world != nullptr ? world->getEntities() : std::vector<KLS::core::KLS_Entity>{};
	const bool entityListOpen = m_wndEntityCombo.GetDroppedState() != FALSE;
	if (currentEntities != m_LastEntities && !entityListOpen)
	{
		m_wndEntityCombo.SetRedraw(FALSE);
		m_wndEntityCombo.ResetContent();
		for (std::size_t i = 0; i < currentEntities.size(); ++i)
		{
			std::string entityName;
			CString label;
			if (world->getEntityName(currentEntities[i], entityName))
				label = FromUtf8(entityName);
			else
				label.Format(_T("Entity %zu"), i + 1);
			const int index = m_wndEntityCombo.AddString(label);
			if (index != CB_ERR && index != CB_ERRSPACE)
				m_wndEntityCombo.SetItemData(index, static_cast<DWORD_PTR>(i));
		}
		m_LastEntities = currentEntities;
		m_wndEntityCombo.SetRedraw(TRUE);
		m_wndEntityCombo.Invalidate(FALSE);
	}
	if (!entityListOpen)
	{
		const bool selectedStillExists = m_SelectedEntity.isValid() && world != nullptr && world->isAlive(m_SelectedEntity) &&
			std::find(currentEntities.begin(), currentEntities.end(), m_SelectedEntity) != currentEntities.end();
		if (!selectedStillExists)
			m_SelectedEntity = currentEntities.empty() ? KLS::core::KLS_Entity{} : currentEntities.front();
		int selectedEntityIndex = CB_ERR;
		for (int index = 0; index < m_wndEntityCombo.GetCount(); ++index)
		{
			const DWORD_PTR data = m_wndEntityCombo.GetItemData(index);
			if (data < m_LastEntities.size() && m_LastEntities[static_cast<std::size_t>(data)] == m_SelectedEntity)
			{
				selectedEntityIndex = index;
				break;
			}
		}
		if (selectedEntityIndex != CB_ERR && m_wndEntityCombo.GetCurSel() != selectedEntityIndex)
			m_wndEntityCombo.SetCurSel(selectedEntityIndex);
		else if (selectedEntityIndex == CB_ERR && m_wndEntityCombo.GetCurSel() != CB_ERR)
			m_wndEntityCombo.SetCurSel(-1);
	}

	const bool cullingEnabled = engine->isFrustumCullingEnabled();
	const bool simulationPaused = engine->isSimulationPaused();
	const auto setEnabledIfChanged = [](CWnd& control, bool enabled)
	{
		const bool currentlyEnabled = control.IsWindowEnabled() != FALSE;
		if (currentlyEnabled != enabled) control.EnableWindow(enabled ? TRUE : FALSE);
	};
	const bool offscreenEnabled = engine->getRenderPipeline().isRendererEnabled("KLS Offscreen Demo Renderer");
	const auto setCheckIfChanged = [](CButton& button, int state)
	{
		if (button.GetCheck() != state) button.SetCheck(state);
	};
	setCheckIfChanged(m_wndCullingCheck, cullingEnabled ? BST_CHECKED : BST_UNCHECKED);
	setCheckIfChanged(m_wndPauseCheck, simulationPaused ? BST_CHECKED : BST_UNCHECKED);
	setCheckIfChanged(m_wndOffscreenCheck, offscreenEnabled ? BST_CHECKED : BST_UNCHECKED);

	const long entityCount = world != nullptr ? static_cast<long>(world->getEntityCount()) : 0;
	long cameraCount = 0;
	if (world != nullptr)
		world->forEach<KLS::core::KLSC_Transform, KLS::core::KLSC_Camera>([&cameraCount](KLS::core::KLS_Entity,
			KLS::core::KLSC_Transform&, KLS::core::KLSC_Camera&) { ++cameraCount; });
	long assignedViews = 0;
	for (const auto& viewport : engine->getWindowViewports(1))
		if (engine->getActiveCameraForView(viewport.m_ViewId).isValid()) ++assignedViews;

	const int activeLevelId = activeLevel != nullptr ? activeLevel->getId() : -1;
	const std::string activeLevelName = activeLevel != nullptr ? std::string(activeLevel->getName()) : "(none)";
	const long loadedLevels = static_cast<long>(levels->getLevelCount());
	const long enabledRenderers = static_cast<long>(engine->getRenderPipeline().enabledRendererCount());
	std::string snapshot = activeLevelName + "\n" + std::to_string(activeLevelId) + "\n" +
		std::to_string(entityCount) + "\n" + std::to_string(cameraCount) + "\n" +
		std::to_string(assignedViews) + "\n" + std::to_string(loadedLevels) + "\n" +
		std::to_string(simulationPaused) + "\n" + std::to_string(cullingEnabled) + "\n" +
		std::to_string(offscreenEnabled) + "\n" + std::to_string(enabledRenderers);

	KLS::core::KLSC_Rotate rotate;
	KLS::core::KLSC_Orbit orbit;
	const bool hasRotate = world != nullptr && world->getComponent(m_SelectedEntity, rotate);
	const bool hasOrbit = world != nullptr && world->getComponent(m_SelectedEntity, orbit);
	const bool transformEditable = simulationPaused && !(hasRotate && rotate.m_Enabled != 0) && !(hasOrbit && orbit.m_Enabled != 0);
	const std::vector<KLS::core::KLS_ECSComponentInfo> components = world != nullptr && m_SelectedEntity.isValid()
		? world->getEntityComponents(m_SelectedEntity) : std::vector<KLS::core::KLS_ECSComponentInfo>{};
	std::string entityName;
	if (world != nullptr && m_SelectedEntity.isValid()) world->getEntityName(m_SelectedEntity, entityName);
	std::vector<InspectorAssetRow> assetRows;
	if (world != nullptr && m_SelectedEntity.isValid())
	{
		auto appendTerrainAsset = [&](const std::string& label, KLS::core::KLS_AssetId id,
			KLS::core::KLS_ASSET_TYPE type, AssetReferenceKind kind)
		{
			InspectorAssetRow row;
			row.m_Label = label;
			row.m_AssetId = id;
			row.m_Type = type;
			row.m_Kind = kind;
			if (!id.isValid()) row.m_Value = "Unassigned";
			else if (auto* manager = engine->getAssetManager(); manager != nullptr)
			{
				const auto diagnostic = manager->getAssetDiagnostic(id);
				if (!diagnostic.m_Known) row.m_Value = "Unknown AssetId";
				else if (diagnostic.m_Type != type) row.m_Value = "Type mismatch";
				else row.m_Value = (diagnostic.m_DisplayName.empty() ? "(unnamed)" : diagnostic.m_DisplayName) +
					std::format(" | {} | revision {}", AssetStatusName(diagnostic.m_Status, diagnostic.m_Revision > 0), diagnostic.m_Revision);
			}
			else row.m_Value = "Asset manager unavailable";
			assetRows.push_back(std::move(row));
		};
		KLS::core::KLSC_Terrain terrainComponent;
		if (world->getComponent(m_SelectedEntity, terrainComponent))
		{
			appendTerrainAsset("Heightmap texture", terrainComponent.m_HeightmapAsset,
				KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, AssetReferenceKind::TerrainHeightmap);
			appendTerrainAsset("Terrain material", terrainComponent.m_MaterialAsset,
				KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, AssetReferenceKind::TerrainMaterial);
		}
		KLS::core::KLSC_Mesh meshComponent;
		if (world->getComponent(m_SelectedEntity, meshComponent))
		{
			auto* assetManager = engine->getAssetManager();
			auto appendAsset = [&](const std::string& label, KLS::core::KLS_AssetId id,
				KLS::core::KLS_ASSET_TYPE expectedType, AssetReferenceKind kind, std::uint32_t index)
			{
				InspectorAssetRow row;
				row.m_Label = label;
				row.m_AssetId = id;
				row.m_Type = expectedType;
				row.m_Kind = kind;
				row.m_Index = index;
				if (!id.isValid())
					row.m_Value = "Unassigned";
				else
				{
					std::string value;
					if (assetManager == nullptr)
						value = "Asset manager unavailable";
					else
					{
						const auto diagnostic = assetManager->getAssetDiagnostic(id);
						if (!diagnostic.m_Known)
							value = "Unknown AssetId";
						else if (diagnostic.m_Type != expectedType)
							value = "Type mismatch";
						else
						{
							value = diagnostic.m_DisplayName.empty() ? "(unnamed)" : diagnostic.m_DisplayName;
							value += std::format(" | {} | revision {}", AssetStatusName(diagnostic.m_Status, diagnostic.m_Revision > 0), diagnostic.m_Revision);
							if (!diagnostic.m_Present) value += diagnostic.m_Revision > 0 ? " | source missing; last revision retained" : " | source missing";
							if (!diagnostic.m_Persistent) value += " | runtime asset";
						}
					}
					row.m_Value = std::move(value);
				}
				assetRows.push_back(std::move(row));
			};

			appendAsset("Mesh", meshComponent.m_MeshAsset, KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, AssetReferenceKind::Mesh, 0);
			appendAsset("Material", meshComponent.m_MaterialAsset, KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, AssetReferenceKind::Material, 0);
			for (std::size_t index = 0; index < meshComponent.m_SubMeshMaterials.size(); ++index)
				if (meshComponent.m_SubMeshMaterials[index].isValid())
					appendAsset(std::format("Submesh material override [{}]", index), meshComponent.m_SubMeshMaterials[index],
						KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, AssetReferenceKind::SubmeshMaterial, static_cast<std::uint32_t>(index));
		}
	}
	std::string entityStructure = std::to_string(m_SelectedEntity.getWorldId()) + "\n" + entityName;
	for (const auto& component : components)
		entityStructure += std::format("\n{}:{}", component.m_Name, component.m_HasReflection);
	for (const auto& row : assetRows)
		entityStructure += "\nasset:" + row.m_Label + "=" + row.m_Value;
	entityStructure += std::format("\ntransformEditable:{}", transformEditable);
	const bool entityChanged = m_SelectedEntity != m_LastInspectedEntity || !m_HasInspectedEntity;
	auto* selectedProperty = m_wndPropList.GetCurSel();
	const bool propertyIsEditing = selectedProperty != nullptr && selectedProperty->IsInPlaceEditing();
	const bool rebuildProperties = !propertyIsEditing && (!m_HasWorkbenchSnapshot || snapshot != m_LastWorkbenchSnapshot ||
		entityStructure != m_LastEntityStructureSnapshot || entityChanged);
	if (rebuildProperties)
	{
		m_LastWorkbenchSnapshot = snapshot;
		m_LastEntityStructureSnapshot = entityStructure;
		m_LastInspectedEntity = m_SelectedEntity;
		m_HasWorkbenchSnapshot = true;
		m_HasInspectedEntity = true;
		m_ComponentFieldProperties.clear();
		m_EditableComponentFields.clear();
		m_EditableAssetProperties.clear();
		m_wndPropList.RemoveAll();
		auto addReadOnly = [this](CMFCPropertyGridProperty* parent, LPCTSTR label, const COleVariant& value)
		{
			auto* property = new CMFCPropertyGridProperty(CString(label), value);
			if (value.vt == VT_BOOL)
				property->Enable(FALSE);
			else
				property->AllowEdit(FALSE);
			parent->AddSubItem(property);
			return property;
		};
		auto* runtime = new CMFCPropertyGridProperty(_T("Runtime"));
		const CString displayLevelName = FromUtf8(activeLevelName);
		addReadOnly(runtime, _T("Active level"), COleVariant(displayLevelName.GetString()));
		addReadOnly(runtime, _T("Level ID"), COleVariant(static_cast<long>(activeLevelId)));
		addReadOnly(runtime, _T("Entities"), COleVariant(entityCount));
		addReadOnly(runtime, _T("Camera entities"), COleVariant(cameraCount));
		addReadOnly(runtime, _T("Views with cameras"), COleVariant(assignedViews));
		addReadOnly(runtime, _T("Loaded levels"), COleVariant(loadedLevels));
		addReadOnly(runtime, _T("Simulation"), COleVariant(simulationPaused ? _T("Paused") : _T("Running")));
		runtime->Expand(TRUE);
		m_wndPropList.AddProperty(runtime);

		auto* rendering = new CMFCPropertyGridProperty(_T("Rendering"));
		addReadOnly(rendering, _T("Frustum culling"), COleVariant(static_cast<short>(cullingEnabled ? VARIANT_TRUE : VARIANT_FALSE), VT_BOOL));
		addReadOnly(rendering, _T("Offscreen demo renderer"), COleVariant(static_cast<short>(offscreenEnabled ? VARIANT_TRUE : VARIANT_FALSE), VT_BOOL));
		addReadOnly(rendering, _T("Enabled render modules"), COleVariant(enabledRenderers));
		rendering->Expand(TRUE);
		m_wndPropList.AddProperty(rendering);

		auto* selected = new CMFCPropertyGridProperty(_T("Selected entity"));
		const CString selectedEntityName = FromUtf8(entityName);
		addReadOnly(selected, _T("Name"), COleVariant(selectedEntityName.GetString()));
		if (!assetRows.empty())
		{
			auto* assets = new CMFCPropertyGridProperty(_T("Asset references"));
			auto* assetManager = engine->getAssetManager();
			const auto meshCatalog = assetManager != nullptr
				? assetManager->getAssetCatalog(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU)
				: std::vector<KLS::core::KLS_AssetDiagnostic>{};
			const auto materialCatalog = assetManager != nullptr
				? assetManager->getAssetCatalog(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL)
				: std::vector<KLS::core::KLS_AssetDiagnostic>{};
			const auto textureCatalog = assetManager != nullptr
				? assetManager->getAssetCatalog(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU)
				: std::vector<KLS::core::KLS_AssetDiagnostic>{};
			for (const auto& row : assetRows)
			{
				const std::string label = row.m_AssetId.isValid()
					? row.m_Label + " [" + row.m_AssetId.toString() + "]" : row.m_Label;
				const CString displayLabel = FromUtf8(label);
				const CString displayValue = FromUtf8(row.m_Value);
				auto* property = new CMFCPropertyGridProperty(displayLabel, COleVariant(displayValue.GetString()));
				AssetPropertyBinding binding;
				binding.m_Kind = row.m_Kind;
				binding.m_Index = row.m_Index;
				const auto& catalog = row.m_Type == KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU ? meshCatalog :
					row.m_Type == KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU ? textureCatalog : materialCatalog;
				const std::string clearOption = row.m_Kind == AssetReferenceKind::SubmeshMaterial
					? "Inherit base material" : "Unassigned";
				property->AddOption(FromUtf8(clearOption).GetString());
				binding.m_Options.emplace_back(clearOption, KLS::core::KLS_AssetId{});
				for (const auto& option : catalog)
				{
					if (!option.m_Present || option.m_Type != row.m_Type) continue;
					const std::string optionLabel = AssetOptionLabel(option);
					property->AddOption(FromUtf8(optionLabel).GetString());
					binding.m_Options.emplace_back(optionLabel, option.m_AssetId);
				}
				property->AllowEdit(FALSE);
				property->SetDescription(_T("Choose an asset while simulation is paused."));
				property->Enable(simulationPaused && !binding.m_Options.empty());
				if (!binding.m_Options.empty()) m_EditableAssetProperties.emplace(property, std::move(binding));
				assets->AddSubItem(property);
			}
			assets->Expand(TRUE);
			selected->AddSubItem(assets);
		}
		auto* componentList = new CMFCPropertyGridProperty(_T("Components"));
		if (components.empty())
			addReadOnly(componentList, _T("Status"), COleVariant(m_SelectedEntity.isValid() ? _T("No KLS components") : _T("No entity selected")));
		for (const auto& component : components)
		{
			const CString componentName = FromUtf8(component.m_Name);
			auto* componentGroup = new CMFCPropertyGridProperty(componentName);
			if (!component.m_HasReflection || component.m_Fields.empty())
				addReadOnly(componentGroup, _T("Status"), COleVariant(_T("No supported reflected fields")));
			const bool componentEditable = simulationPaused &&
				(component.m_Name != "KLSC_Transform" || transformEditable);
			for (const auto& field : component.m_Fields)
			{
				const CString displayFieldName = FromUtf8(field.m_Name);
				auto makeFieldProperty = [&](LPCTSTR label, std::uint32_t elementIndex)
				{
					COleVariant value;
					if (field.m_Kind == KLS::core::KLS_ECSFieldKind::Float32)
						value = COleVariant(static_cast<float>(std::strtof(field.m_Values[elementIndex].c_str(), nullptr)));
					else if (field.m_Kind == KLS::core::KLS_ECSFieldKind::UInt32)
						value = UInt32Variant(std::strtoul(field.m_Values[elementIndex].c_str(), nullptr, 10));
					else
						value = COleVariant(FromUtf8(field.m_Values[elementIndex]).GetString());
					auto* property = new CMFCPropertyGridProperty(CString(label), value);
					const bool editable = componentEditable && field.m_Kind != KLS::core::KLS_ECSFieldKind::UInt64;
					property->AllowEdit(editable ? TRUE : FALSE);
					if (editable)
						m_EditableComponentFields.emplace(property, EditableFieldBinding{ component.m_Name, field.m_Name, elementIndex, field.m_Kind });
					return property;
				};
				if (field.m_Values.size() <= 1)
				{
					auto* property = makeFieldProperty(displayFieldName.GetString(), 0);
					componentGroup->AddSubItem(property);
					m_ComponentFieldProperties.emplace(component.m_Name + "." + field.m_Name + ".0", property);
				}
				else
				{
					auto* arrayGroup = new CMFCPropertyGridProperty(displayFieldName);
					for (std::uint32_t element = 0; element < field.m_Values.size(); ++element)
					{
						const CString elementName = FromUtf8(std::format("[{}]", element));
						auto* property = makeFieldProperty(elementName.GetString(), element);
						arrayGroup->AddSubItem(property);
						m_ComponentFieldProperties.emplace(component.m_Name + "." + field.m_Name + "." + std::to_string(element), property);
					}
					arrayGroup->Expand(FALSE);
					componentGroup->AddSubItem(arrayGroup);
				}
			}
			componentGroup->Expand(TRUE);
			componentList->AddSubItem(componentGroup);
		}
		componentList->Expand(FALSE);
		selected->AddSubItem(componentList);
		if (!m_SelectedEntity.isValid()) addReadOnly(selected, _T("Status"), COleVariant(_T("No entity selected")));
		selected->Expand(TRUE);
		m_wndPropList.AddProperty(selected);
	}

	for (const auto& component : components)
	{
		for (const auto& field : component.m_Fields)
		{
			for (std::uint32_t element = 0; element < field.m_Values.size(); ++element)
			{
				const auto found = m_ComponentFieldProperties.find(component.m_Name + "." + field.m_Name + "." + std::to_string(element));
				if (found == m_ComponentFieldProperties.end()) continue;
				if (m_wndPropList.GetCurSel() == found->second && m_EditableComponentFields.contains(found->second)) continue;
				COleVariant displayValue;
				if (field.m_Kind == KLS::core::KLS_ECSFieldKind::Float32)
				{
					const float number = std::strtof(field.m_Values[element].c_str(), nullptr);
					const COleVariant current = found->second->GetValue();
					if (current.vt != VT_R4 || std::fabs(current.fltVal - number) > 0.000001f)
						found->second->SetValue(COleVariant(number));
				}
				else if (field.m_Kind == KLS::core::KLS_ECSFieldKind::UInt32)
				{
					const unsigned long number = std::strtoul(field.m_Values[element].c_str(), nullptr, 10);
					const COleVariant current = found->second->GetValue();
					if (current.vt != VT_UI4 || current.ulVal != number)
						found->second->SetValue(UInt32Variant(number));
				}
				else
				{
					displayValue = COleVariant(FromUtf8(field.m_Values[element]).GetString());
					const COleVariant current = found->second->GetValue();
					if (current.vt != VT_BSTR || CString(current.bstrVal) != CString(displayValue.bstrVal))
						found->second->SetValue(displayValue);
				}
			}
		}
	}
}

void CPropertiesWnd::OnLevelSelectionChanged()
{
	const int selection = m_wndObjectCombo.GetCurSel();
	if (selection == CB_ERR) return;
	auto* engine = theApp.getEngine();
	if (engine == nullptr || engine->getLevelManager() == nullptr) return;
	const int levelId = static_cast<int>(m_wndObjectCombo.GetItemData(selection));
	engine->getLevelManager()->setNextLevelId(levelId);
	m_SelectedEntity = {};
	m_HasInspectedEntity = false;
	KLS_INFO("Editor queued level {} for activation", levelId);
}

void CPropertiesWnd::OnEntitySelectionChanged()
{
	const int selection = m_wndEntityCombo.GetCurSel();
	if (selection == CB_ERR) return;
	const DWORD_PTR index = m_wndEntityCombo.GetItemData(selection);
	if (index >= m_LastEntities.size()) return;
	m_SelectedEntity = m_LastEntities[static_cast<std::size_t>(index)];
	m_HasInspectedEntity = false;
}

void CPropertiesWnd::OnCreateEntityClicked()
{
	KLS_INFO("Editor Create Entity button command received");
	auto* engine = theApp.getEngine();
	auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
	auto* activeLevel = levels != nullptr ? levels->getActiveLevel() : nullptr;
	auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	if (engine == nullptr || world == nullptr)
	{
		KLS_WARN("Editor cannot create an entity without an active level");
		return;
	}

	std::string name;
	const auto entities = world->getEntities();
	for (;;)
	{
		name = "Entity_" + std::to_string(m_NextEntitySerial++);
		const bool nameInUse = std::any_of(entities.begin(), entities.end(), [&](KLS::core::KLS_Entity entity)
		{
			std::string existingName;
			return world->getEntityName(entity, existingName) && existingName == name;
		});
		if (!nameInUse) break;
	}

	const KLS::core::KLS_Entity entity = world->createEntity(name);
	KLS::core::KLSC_Transform transform;
	if (!entity.isValid() || !world->setComponent(entity, transform))
	{
		if (entity.isValid()) world->destroyEntity(entity);
		KLS_ERROR("Editor failed to create a transform entity");
		return;
	}
	m_SelectedEntity = entity;
	m_HasInspectedEntity = false;
	m_HasWorkbenchSnapshot = false;
	KLS_INFO("Editor created entity '{}'", name);
}

void CPropertiesWnd::OnDeleteEntityClicked()
{
	KLS_INFO("Editor Delete Entity button command received");
	auto* engine = theApp.getEngine();
	auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
	auto* activeLevel = levels != nullptr ? levels->getActiveLevel() : nullptr;
	auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	if (engine == nullptr || world == nullptr || !world->isAlive(m_SelectedEntity))
	{
		KLS_WARN("Editor can delete only a live entity in the active level");
		return;
	}
	if (world->hasComponent<KLS::core::KLSC_Camera>(m_SelectedEntity) ||
		world->hasComponent<KLS::core::KLSC_EntityScript>(m_SelectedEntity))
	{
		AfxMessageBox(_T("Camera and script entities are protected from deletion until their runtime ownership can be cleaned up safely."), MB_ICONINFORMATION | MB_OK);
		return;
	}
	std::string entityName;
	world->getEntityName(m_SelectedEntity, entityName);
	const CString prompt = FromUtf8(std::format("Delete entity '{}' from the active level?", entityName));
	if (AfxMessageBox(prompt, MB_ICONWARNING | MB_YESNO) != IDYES) return;

	if (!world->destroyEntity(m_SelectedEntity))
	{
		KLS_ERROR("Editor failed to delete entity '{}'", entityName);
		return;
	}
	m_SelectedEntity = {};
	m_HasInspectedEntity = false;
	m_HasWorkbenchSnapshot = false;
	KLS_INFO("Editor deleted entity '{}'", entityName);
}

void CPropertiesWnd::OnUpdateCreateEntity(CCmdUI* pCmdUI)
{
	auto* engine = theApp.getEngine();
	pCmdUI->Enable(engine != nullptr && engine->getLevelManager() != nullptr);
}

void CPropertiesWnd::OnUpdateDeleteEntity(CCmdUI* pCmdUI)
{
	auto* engine = theApp.getEngine();
	auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
	auto* activeLevel = levels != nullptr ? levels->getActiveLevel() : nullptr;
	auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	const bool canDelete = world != nullptr && world->isAlive(m_SelectedEntity) &&
		!world->hasComponent<KLS::core::KLSC_Camera>(m_SelectedEntity) &&
		!world->hasComponent<KLS::core::KLSC_EntityScript>(m_SelectedEntity);
	pCmdUI->Enable(canDelete);
}

LRESULT CPropertiesWnd::OnPropertyChanged(WPARAM, LPARAM lParam)
{
	auto* property = reinterpret_cast<CMFCPropertyGridProperty*>(lParam);
	const auto assetIt = m_EditableAssetProperties.find(property);
	if (assetIt != m_EditableAssetProperties.end())
	{
		auto* engine = theApp.getEngine();
		auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
		auto* activeLevel = levels != nullptr ? levels->getActiveLevel() : nullptr;
		auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
		if (engine == nullptr || world == nullptr || !engine->isSimulationPaused() || !world->isAlive(m_SelectedEntity))
		{
			KLS_WARN("Editor rejected an asset reference change because simulation is running or the entity is stale");
			m_HasWorkbenchSnapshot = false;
			return 0;
		}
		const COleVariant value = property->GetValue();
		if (value.vt != VT_BSTR)
		{
			KLS_WARN("Editor rejected an asset selection with an unsupported property value");
			m_HasWorkbenchSnapshot = false;
			return 0;
		}
		const std::string selectedOption = ToUtf8(CString(value.bstrVal));
		const auto& options = assetIt->second.m_Options;
		const auto option = std::find_if(options.begin(), options.end(), [&selectedOption](const auto& entry)
			{ return entry.first == selectedOption; });
		if (option == options.end())
		{
			KLS_WARN("Editor rejected an asset reference that is no longer available");
			m_HasWorkbenchSnapshot = false;
			return 0;
		}
		if (assetIt->second.m_Kind == AssetReferenceKind::TerrainHeightmap ||
			assetIt->second.m_Kind == AssetReferenceKind::TerrainMaterial)
		{
			KLS::core::KLSC_Terrain terrain;
			if (!world->getComponent(m_SelectedEntity, terrain))
			{
				KLS_WARN("Editor rejected a terrain asset edit for an entity without KLSC_Terrain");
				m_HasWorkbenchSnapshot = false;
				return 0;
			}
			if (assetIt->second.m_Kind == AssetReferenceKind::TerrainHeightmap) terrain.m_HeightmapAsset = option->second;
			else terrain.m_MaterialAsset = option->second;
			if (!world->setComponent(m_SelectedEntity, terrain)) KLS_WARN("ECS rejected terrain asset reference edit");
		}
		else
		{
			KLS::core::KLSC_Mesh mesh;
			if (!world->getComponent(m_SelectedEntity, mesh))
			{
				KLS_WARN("Editor rejected a mesh asset edit for an entity without KLSC_Mesh");
				m_HasWorkbenchSnapshot = false;
				return 0;
			}
			switch (assetIt->second.m_Kind)
			{
			case AssetReferenceKind::Mesh: mesh.m_MeshAsset = option->second; break;
			case AssetReferenceKind::Material: mesh.m_MaterialAsset = option->second; break;
			case AssetReferenceKind::SubmeshMaterial:
				if (assetIt->second.m_Index >= mesh.m_SubMeshMaterials.size())
				{
					KLS_WARN("Editor rejected an out-of-range submesh material slot");
					m_HasWorkbenchSnapshot = false;
					return 0;
				}
				mesh.m_SubMeshMaterials[assetIt->second.m_Index] = option->second;
				break;
			default: break;
			}
			if (!world->setComponent(m_SelectedEntity, mesh)) KLS_WARN("ECS rejected the selected mesh/material AssetId");
		}
		KLS_INFO("Editor assigned asset {} to the selected entity", option->second.toString());
		m_HasWorkbenchSnapshot = false;
		return 0;
	}
	const auto fieldIt = m_EditableComponentFields.find(property);
	if (fieldIt == m_EditableComponentFields.end()) return 0;

	auto* engine = theApp.getEngine();
	auto* levels = engine != nullptr ? engine->getLevelManager() : nullptr;
	auto* activeLevel = levels != nullptr ? levels->getActiveLevel() : nullptr;
	auto* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	KLS::core::KLSC_Rotate rotate;
	KLS::core::KLSC_Orbit orbit;
	const bool hasRotate = world != nullptr && world->getComponent(m_SelectedEntity, rotate);
	const bool hasOrbit = world != nullptr && world->getComponent(m_SelectedEntity, orbit);
	const auto& binding = fieldIt->second;
	const bool transformOwned = binding.m_ComponentName == "KLSC_Transform" &&
		((hasRotate && rotate.m_Enabled != 0) || (hasOrbit && orbit.m_Enabled != 0));
	if (engine == nullptr || world == nullptr || !engine->isSimulationPaused() || !world->isAlive(m_SelectedEntity) || transformOwned)
	{
		KLS_WARN("Editor rejected a component edit because the entity is stale, simulation is running, or an enabled system owns its transform");
		m_HasWorkbenchSnapshot = false;
		return 0;
	}

	COleVariant value = property->GetValue();
	VARIANT converted{};
	VariantInit(&converted);
	if (FAILED(VariantChangeType(&converted, &value, 0, VT_R8)) || !std::isfinite(converted.dblVal) ||
		(binding.m_Kind == KLS::core::KLS_ECSFieldKind::UInt64) ||
		(binding.m_Kind == KLS::core::KLS_ECSFieldKind::Float32 &&
			std::fabs(converted.dblVal) > static_cast<double>((std::numeric_limits<float>::max)())))
	{
		VariantClear(&converted);
		KLS_WARN("Editor rejected a non-finite or out-of-range reflected component value");
		m_HasWorkbenchSnapshot = false;
		return 0;
	}
	const double editedValue = converted.dblVal;
	VariantClear(&converted);
	if (!world->setEntityComponentField(m_SelectedEntity, binding.m_ComponentName, binding.m_FieldName,
		binding.m_ElementIndex, editedValue))
		KLS_WARN("ECS rejected a reflected component field edit");
	else
		KLS_INFO("Editor updated reflected component field {}.{}", binding.m_ComponentName, binding.m_FieldName);
	m_HasWorkbenchSnapshot = false;
	return 0;
}

void CPropertiesWnd::OnFrustumCullingClicked()
{
	auto* engine = theApp.getEngine();
	if (engine == nullptr) return;
	const bool enabled = m_wndCullingCheck.GetCheck() == BST_CHECKED;
	if (!engine->requestFrustumCullingEnabled(enabled))
		m_wndCullingCheck.SetCheck(engine->isFrustumCullingEnabled() ? BST_CHECKED : BST_UNCHECKED);
}

void CPropertiesWnd::OnOffscreenDemoClicked()
{
	auto* engine = theApp.getEngine();
	if (engine == nullptr) return;
	const bool enabled = m_wndOffscreenCheck.GetCheck() == BST_CHECKED;
	if (!engine->getRenderPipeline().requestRendererEnabled("KLS Offscreen Demo Renderer", enabled))
		m_wndOffscreenCheck.SetCheck(engine->getRenderPipeline().isRendererEnabled("KLS Offscreen Demo Renderer") ? BST_CHECKED : BST_UNCHECKED);
}

void CPropertiesWnd::OnSimulationPauseClicked()
{
	auto* engine = theApp.getEngine();
	if (engine == nullptr) return;
	const bool paused = m_wndPauseCheck.GetCheck() == BST_CHECKED;
	if (!engine->requestSimulationPaused(paused))
		m_wndPauseCheck.SetCheck(engine->isSimulationPaused() ? BST_CHECKED : BST_UNCHECKED);
}

void CPropertiesWnd::OnSimulationStepClicked()
{
	auto* engine = theApp.getEngine();
	KLS_INFO("Editor Step button clicked");
	if (engine == nullptr) { KLS_WARN("Step ignored because the engine is unavailable"); return; }
	engine->requestSimulationPaused(true);
	m_wndPauseCheck.SetCheck(BST_CHECKED);
	if (!engine->requestSimulationStep())
		KLS_WARN("Editor simulation step could not be queued");
}

void CPropertiesWnd::OnUpdateSimulationStep(CCmdUI* pCmdUI)
{
	auto* engine = theApp.getEngine();
	pCmdUI->Enable(engine != nullptr && engine->getLevelManager() != nullptr);
}

void CPropertiesWnd::SetPropListFont()
{
	::DeleteObject(m_fntPropList.Detach());

	LOGFONT lf;
	afxGlobalData.fontRegular.GetLogFont(&lf);

	NONCLIENTMETRICS info;
	info.cbSize = sizeof(info);

	afxGlobalData.GetNonClientMetrics(info);

	lf.lfHeight = info.lfMenuFont.lfHeight;
	lf.lfWeight = info.lfMenuFont.lfWeight;
	lf.lfItalic = info.lfMenuFont.lfItalic;

	m_fntPropList.CreateFontIndirect(&lf);

	m_wndPropList.SetFont(&m_fntPropList);
	m_wndObjectCombo.SetFont(&m_fntPropList);
	m_wndCullingCheck.SetFont(&m_fntPropList);
	m_wndOffscreenCheck.SetFont(&m_fntPropList);
	m_wndPauseCheck.SetFont(&m_fntPropList);
	m_wndStepButton.SetFont(&m_fntPropList);
}
