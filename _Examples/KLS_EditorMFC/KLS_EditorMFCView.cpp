
// KLS_EditorMFCView.cpp : implementation of the CKLSEditorMFCView class
//

#include "pch.h"
#include "framework.h"
// SHARED_HANDLERS can be defined in an ATL project implementing preview, thumbnail
// and search filter handlers and allows sharing of document code with that project.
#ifndef SHARED_HANDLERS
#include "KLS_EditorMFC.h"
#endif

#include "KLS_EditorMFCDoc.h"
#include "KLS_EditorMFCView.h"
#include "myApplication.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CKLSEditorMFCView

IMPLEMENT_DYNCREATE(CKLSEditorMFCView, CView)

BEGIN_MESSAGE_MAP(CKLSEditorMFCView, CView)
	ON_WM_SIZE()
	ON_WM_CONTEXTMENU()
	ON_WM_RBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_KEYDOWN()
    ON_WM_KEYUP()
    ON_WM_KILLFOCUS()
    ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

// CKLSEditorMFCView construction/destruction

CKLSEditorMFCView::CKLSEditorMFCView() noexcept
{
	// TODO: add construction code here

}

CKLSEditorMFCView::~CKLSEditorMFCView()
{
}

BOOL CKLSEditorMFCView::PreCreateWindow(CREATESTRUCT& cs)
{
	// TODO: Modify the Window class or styles here by modifying
	//  the CREATESTRUCT cs

	return CView::PreCreateWindow(cs);
}

// CKLSEditorMFCView drawing

void CKLSEditorMFCView::OnDraw(CDC* /*pDC*/)
{
	CKLSEditorMFCDoc* pDoc = GetDocument();
	ASSERT_VALID(pDoc);
	if (!pDoc)
		return;

	// TODO: add draw code for native data here
}

void CKLSEditorMFCView::OnRButtonUp(UINT flags, CPoint point)
{
    // Right-click is reserved for the camera-input toggle in the editor viewport.
    CView::OnRButtonUp(flags, point);
}

void CKLSEditorMFCView::OnContextMenu(CWnd* /* pWnd */, CPoint /* point */)
{
    // Right-click is the camera-input toggle in this viewport.
}


// CKLSEditorMFCView diagnostics

#ifdef _DEBUG
void CKLSEditorMFCView::AssertValid() const
{
	CView::AssertValid();
}

void CKLSEditorMFCView::Dump(CDumpContext& dc) const
{
	CView::Dump(dc);
}

CKLSEditorMFCDoc* CKLSEditorMFCView::GetDocument() const // non-debug version is inline
{
	ASSERT(m_pDocument->IsKindOf(RUNTIME_CLASS(CKLSEditorMFCDoc)));
	return (CKLSEditorMFCDoc*)m_pDocument;
}
#endif //_DEBUG


// CKLSEditorMFCView message handlers

void CKLSEditorMFCView::OnSize(UINT nType, int cx, int cy)
{
    CView::OnSize(nType, cx, cy);
    if (GetSafeHwnd() == nullptr) return;
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::RESIZED, nullptr, 1,
            KLS::core::KLS_KEY_CODE::UNKNOWN, cx, cy });
}

void CKLSEditorMFCView::OnKeyDown(UINT character, UINT repeatCount, UINT flags)
{
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::KEY_DOWN, nullptr, 1,
            static_cast<KLS::core::KLS_KEY_CODE>(character) });
    CView::OnKeyDown(character, repeatCount, flags);
}

void CKLSEditorMFCView::OnKeyUp(UINT character, UINT repeatCount, UINT flags)
{
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::KEY_UP, nullptr, 1,
            static_cast<KLS::core::KLS_KEY_CODE>(character) });
    CView::OnKeyUp(character, repeatCount, flags);
}

void CKLSEditorMFCView::OnKillFocus(CWnd* newWindow)
{
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::FOCUS_LOST, nullptr, 1,
            KLS::core::KLS_KEY_CODE::UNKNOWN });
    CView::OnKillFocus(newWindow);
}

void CKLSEditorMFCView::OnLButtonDown(UINT flags, CPoint point)
{
    SetFocus();
    CView::OnLButtonDown(flags, point);
}

void CKLSEditorMFCView::OnRButtonDown(UINT flags, CPoint point)
{
    SetFocus();
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN, nullptr, 1,
            KLS::core::KLS_KEY_CODE::UNKNOWN, 0, 0, KLS::core::KLS_MOUSE_BUTTON::RIGHT, point.x, point.y });
    CView::OnRButtonDown(flags, point);
}

void CKLSEditorMFCView::OnMouseMove(UINT flags, CPoint point)
{
    if (auto* engine = theApp.getEngine())
        engine->dispatchWindowEvent({ KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_MOVE, nullptr, 1,
            KLS::core::KLS_KEY_CODE::UNKNOWN, 0, 0, KLS::core::KLS_MOUSE_BUTTON::NONE, point.x, point.y });
    CView::OnMouseMove(flags, point);
}
