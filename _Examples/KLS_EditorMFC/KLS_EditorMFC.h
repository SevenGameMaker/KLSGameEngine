
// KLS_EditorMFC.h : main header file for the KLS_EditorMFC application
//
#pragma once

#ifndef __AFXWIN_H__
	#error "include 'pch.h' before including this file for PCH"
#endif

#include "resource.h"       // main symbols
#include <string>
#include <vector>
#include <chrono>

class myApplication;

// CKLSEditorMFCApp:
// See KLS_EditorMFC.cpp for the implementation of this class
//

class CKLSEditorMFCApp : public CWinAppEx
{
public:
	CKLSEditorMFCApp() noexcept;

	myApplication* m_Engine = nullptr;
	std::chrono::steady_clock::time_point m_LastEngineTick{};
	myApplication* getEngine() { return m_Engine; }
	bool InitializeEngine(HWND hostWindow);
	bool UpdateEngine();
	void CleanupEngine();

// Overrides
public:
	virtual BOOL InitInstance();
	virtual int ExitInstance();

// Implementation
	UINT  m_nAppLook;
	BOOL  m_bHiColorIcons;

	virtual void PreLoadState();
	virtual void LoadCustomState();
	virtual void SaveCustomState();

	afx_msg void OnAppAbout();
	DECLARE_MESSAGE_MAP()
};

extern CKLSEditorMFCApp theApp;
