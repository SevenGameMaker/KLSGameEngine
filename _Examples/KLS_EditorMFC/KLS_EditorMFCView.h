
// KLS_EditorMFCView.h : interface of the CKLSEditorMFCView class
//

#pragma once


class CKLSEditorMFCView : public CView
{
protected: // create from serialization only
	CKLSEditorMFCView() noexcept;
	DECLARE_DYNCREATE(CKLSEditorMFCView)

// Attributes
public:
	CKLSEditorMFCDoc* GetDocument() const;

// Operations
public:

// Overrides
public:
	virtual void OnDraw(CDC* pDC);  // overridden to draw this view
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
protected:

// Implementation
public:
	virtual ~CKLSEditorMFCView();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:

// Generated message map functions
protected:
	afx_msg void OnFilePrintPreview();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnContextMenu(CWnd* pWnd, CPoint point);
    afx_msg void OnKeyDown(UINT character, UINT repeatCount, UINT flags);
    afx_msg void OnKeyUp(UINT character, UINT repeatCount, UINT flags);
    afx_msg void OnKillFocus(CWnd* newWindow);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
	DECLARE_MESSAGE_MAP()
};

#ifndef _DEBUG  // debug version in KLS_EditorMFCView.cpp
inline CKLSEditorMFCDoc* CKLSEditorMFCView::GetDocument() const
   { return reinterpret_cast<CKLSEditorMFCDoc*>(m_pDocument); }
#endif

