
#include "pch.h"
#include "framework.h"
#include "mainfrm.h"
#include "FileView.h"
#include "Resource.h"
#include "KLS_EditorMFC.h"
#include "myApplication.h"
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <algorithm>

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

/////////////////////////////////////////////////////////////////////////////
// CFileView

CFileView::CFileView() noexcept
{
}

CFileView::~CFileView()
{
}

BEGIN_MESSAGE_MAP(CFileView, CDockablePane)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_WM_CONTEXTMENU()
	ON_COMMAND(ID_PROPERTIES, OnProperties)
	ON_COMMAND(ID_OPEN, OnFileOpen)
	ON_COMMAND(ID_OPEN_WITH, OnFileOpenWith)
	ON_COMMAND(ID_DUMMY_COMPILE, OnDummyCompile)
	ON_COMMAND(ID_EDIT_CUT, OnEditCut)
	ON_COMMAND(ID_EDIT_COPY, OnEditCopy)
	ON_COMMAND(ID_EDIT_CLEAR, OnEditClear)
	ON_WM_PAINT()
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CWorkspaceBar message handlers

int CFileView::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CDockablePane::OnCreate(lpCreateStruct) == -1)
		return -1;

	CRect rectDummy;
	rectDummy.SetRectEmpty();

	// Create view:
	const DWORD dwViewStyle = WS_CHILD | WS_VISIBLE | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS;

	if (!m_wndFileView.Create(dwViewStyle, rectDummy, this, 4))
	{
		TRACE0("Failed to create file view\n");
		return -1;      // fail to create
	}

	// Load view images:
	m_FileViewImages.Create(IDB_FILE_VIEW, 16, 0, RGB(255, 0, 255));
	m_wndFileView.SetImageList(&m_FileViewImages, TVSIL_NORMAL);

	m_wndToolBar.Create(this, AFX_DEFAULT_TOOLBAR_STYLE, IDR_EXPLORER);
	m_wndToolBar.LoadToolBar(IDR_EXPLORER, 0, 0, TRUE /* Is locked */);

	OnChangeVisualStyle();

	m_wndToolBar.SetPaneStyle(m_wndToolBar.GetPaneStyle() | CBRS_TOOLTIPS | CBRS_FLYBY);

	m_wndToolBar.SetPaneStyle(m_wndToolBar.GetPaneStyle() & ~(CBRS_GRIPPER | CBRS_SIZE_DYNAMIC | CBRS_BORDER_TOP | CBRS_BORDER_BOTTOM | CBRS_BORDER_LEFT | CBRS_BORDER_RIGHT));

	m_wndToolBar.SetOwner(this);

	// All commands will be routed via this control , not via the parent frame:
	m_wndToolBar.SetRouteCommandsViaFrame(FALSE);

	// Fill in some static tree view data (dummy code, nothing magic here)
	FillFileView();
	AdjustLayout();

	return 0;
}

void CFileView::OnSize(UINT nType, int cx, int cy)
{
	CDockablePane::OnSize(nType, cx, cy);
	AdjustLayout();
}

void CFileView::FillFileView()
{
	static ULONGLONG s_LastRefresh = 0;
	const ULONGLONG now = ::GetTickCount64();
	if (now - s_LastRefresh < 250) { return; }
	s_LastRefresh = now;

	if (!theApp.getEngine())
	{
		m_HasLastAssetNames = false;
		m_LastAssetNames = {};
		m_HasLastScene = false;
		m_LastEntityNames.clear();
		m_wndFileView.DeleteAllItems();
		m_wndFileView.InsertItem(_T("No engine loaded"), 1, 1);
		return;
	}

	auto* engine = theApp.getEngine();
	auto* assetManager = engine->getAssetManager();
	auto* derivedAssets = engine->getDerivedAssets();
	if (assetManager == nullptr || derivedAssets == nullptr || engine->getLevelManager() == nullptr) { return; }

	// CPU and derived GPU assets have separate managers. Poll their names at a low UI cadence,
	// and rebuild the tree only when assets or the active scene hierarchy change.
	std::array<std::vector<std::string>, 4> currentNames =
	{
		assetManager->getAssetNames(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU),
		derivedAssets->getAssetNames(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU),
		assetManager->getAssetNames(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU),
		derivedAssets->getAssetNames(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_GPU)
	};
	auto* activeLevel = engine->getLevelManager()->getActiveLevel();
	const int activeLevelId = activeLevel != nullptr ? activeLevel->getId() : -1;
	KLS::core::KLS_ECSWorld* world = activeLevel != nullptr ? activeLevel->getECSWorld() : nullptr;
	std::vector<std::string> entityNames;
	if (world != nullptr)
	{
		world->forEach<KLS::core::KLSC_Transform, KLS::core::KLSC_Name>([&entityNames](KLS::core::KLS_Entity,
			const KLS::core::KLSC_Transform&, const KLS::core::KLSC_Name& name)
			{
				entityNames.emplace_back(name.m_Name);
			});
	}
	std::sort(entityNames.begin(), entityNames.end());
	const bool assetsChanged = !m_HasLastAssetNames || currentNames != m_LastAssetNames;
	const bool sceneChanged = !m_HasLastScene || activeLevelId != m_LastLevelId || entityNames != m_LastEntityNames;
	if (!assetsChanged && !sceneChanged) { return; }
	m_LastAssetNames = currentNames;
	m_HasLastAssetNames = true;
	m_LastLevelId = activeLevelId;
	m_LastEntityNames = entityNames;
	m_HasLastScene = true;
	m_wndFileView.DeleteAllItems();

	auto AddAssetItems = [this](HTREEITEM parent, const auto& assetNames)
		{
			if (assetNames.empty()) { m_wndFileView.InsertItem(_T("None loaded"), 1, 1, parent); return; }
			for (const std::string& assetName : assetNames)
			{
				const int wideLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, assetName.data(), static_cast<int>(assetName.size()), nullptr, 0);
				if (wideLength <= 0) { TRACE0("Unable to convert asset name from UTF-8\n"); continue; }
				CString itemText;
				wchar_t* buffer = itemText.GetBuffer(wideLength);
				const int convertedLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, assetName.data(), static_cast<int>(assetName.size()), buffer, wideLength);
				if (convertedLength != wideLength) { itemText.ReleaseBuffer(0); TRACE0("Unable to convert asset name from UTF-8\n"); continue; }
				itemText.ReleaseBuffer(wideLength);
				m_wndFileView.InsertItem(itemText, 1, 1, parent);
			}
		};

	const auto addRoot = [this, &AddAssetItems](const wchar_t* label, const std::vector<std::string>& names)
		{
			CString title;
			title.Format(_T("%s (%u)"), label, static_cast<unsigned int>(names.size()));
			HTREEITEM root = m_wndFileView.InsertItem(title, 0, 0);
			m_wndFileView.SetItemState(root, TVIS_BOLD, TVIS_BOLD);
			AddAssetItems(root, names);
			m_wndFileView.Expand(root, TVE_EXPAND);
		};

	addRoot(_T("Textures"), currentNames[0]);
	addRoot(_T("GPU Textures"), currentNames[1]);
	addRoot(_T("Meshes"), currentNames[2]);
	addRoot(_T("GPU Meshes"), currentNames[3]);

	HTREEITEM root = m_wndFileView.InsertItem(L"Entities", 0, 0);
	m_wndFileView.SetItemState(root, TVIS_BOLD, TVIS_BOLD);
	m_wndFileView.Expand(root, TVE_EXPAND);

	CString levelLabel;
	levelLabel.Format(_T("Active level: %d"), activeLevelId);
	m_wndFileView.InsertItem(levelLabel, 1, 1, root);
	if (entityNames.empty())
	{
		m_wndFileView.InsertItem(_T("No named transform entities"), 1, 1, root);
	}
	else
	{
		for (const std::string& name : entityNames)
		{
			const int wideLength = MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, nullptr, 0);
			CString entityText;
			if (wideLength > 1)
			{
				wchar_t* buffer = entityText.GetBuffer(wideLength - 1);
				MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, buffer, wideLength);
				entityText.ReleaseBuffer();
			}
			else { entityText = _T("(unnamed)"); }
			m_wndFileView.InsertItem(entityText, 1, 1, root);
		}
	}
	m_wndFileView.Expand(root, TVE_EXPAND);
}
void CFileView::OnContextMenu(CWnd* pWnd, CPoint point)
{
	CTreeCtrl* pWndTree = (CTreeCtrl*) &m_wndFileView;
	ASSERT_VALID(pWndTree);

	if (pWnd != pWndTree)
	{
		CDockablePane::OnContextMenu(pWnd, point);
		return;
	}

	if (point != CPoint(-1, -1))
	{
		// Select clicked item:
		CPoint ptTree = point;
		pWndTree->ScreenToClient(&ptTree);

		UINT flags = 0;
		HTREEITEM hTreeItem = pWndTree->HitTest(ptTree, &flags);
		if (hTreeItem != nullptr)
		{
			pWndTree->SelectItem(hTreeItem);
		}
	}

	pWndTree->SetFocus();
	theApp.GetContextMenuManager()->ShowPopupMenu(IDR_POPUP_EXPLORER, point.x, point.y, this, TRUE);
}

void CFileView::AdjustLayout()
{
	if (GetSafeHwnd() == nullptr)
	{
		return;
	}

	CRect rectClient;
	GetClientRect(rectClient);

	int cyTlb = m_wndToolBar.CalcFixedLayout(FALSE, TRUE).cy;

	m_wndToolBar.SetWindowPos(nullptr, rectClient.left, rectClient.top, rectClient.Width(), cyTlb, SWP_NOACTIVATE | SWP_NOZORDER);
	m_wndFileView.SetWindowPos(nullptr, rectClient.left + 1, rectClient.top + cyTlb + 1, rectClient.Width() - 2, rectClient.Height() - cyTlb - 2, SWP_NOACTIVATE | SWP_NOZORDER);
}

void CFileView::OnProperties()
{
	AfxMessageBox(_T("Properties...."));

}

void CFileView::OnFileOpen()
{
	// TODO: Add your command handler code here
}

void CFileView::OnFileOpenWith()
{
	// TODO: Add your command handler code here
}

void CFileView::OnDummyCompile()
{
	// TODO: Add your command handler code here
}

void CFileView::OnEditCut()
{
	// TODO: Add your command handler code here
}

void CFileView::OnEditCopy()
{
	// TODO: Add your command handler code here
}

void CFileView::OnEditClear()
{
	// TODO: Add your command handler code here
}

void CFileView::OnPaint()
{
	CPaintDC dc(this); // device context for painting

	CRect rectTree;
	m_wndFileView.GetWindowRect(rectTree);
	ScreenToClient(rectTree);

	rectTree.InflateRect(1, 1);
	dc.Draw3dRect(rectTree, ::GetSysColor(COLOR_3DSHADOW), ::GetSysColor(COLOR_3DSHADOW));
}

void CFileView::OnSetFocus(CWnd* pOldWnd)
{
	CDockablePane::OnSetFocus(pOldWnd);

	m_wndFileView.SetFocus();
}

void CFileView::OnChangeVisualStyle()
{
	m_wndToolBar.CleanUpLockedImages();
	m_wndToolBar.LoadBitmap(theApp.m_bHiColorIcons ? IDB_EXPLORER_24 : IDR_EXPLORER, 0, 0, TRUE /* Locked */);

	m_FileViewImages.DeleteImageList();

	UINT uiBmpId = theApp.m_bHiColorIcons ? IDB_FILE_VIEW_24 : IDB_FILE_VIEW;

	CBitmap bmp;
	if (!bmp.LoadBitmap(uiBmpId))
	{
		TRACE(_T("Can't load bitmap: %x\n"), uiBmpId);
		ASSERT(FALSE);
		return;
	}

	BITMAP bmpObj;
	bmp.GetBitmap(&bmpObj);

	UINT nFlags = ILC_MASK;

	nFlags |= (theApp.m_bHiColorIcons) ? ILC_COLOR24 : ILC_COLOR4;

	m_FileViewImages.Create(16, bmpObj.bmHeight, nFlags, 0, 0);
	m_FileViewImages.Add(&bmp, RGB(255, 0, 255));

	m_wndFileView.SetImageList(&m_FileViewImages, TVSIL_NORMAL);
}



