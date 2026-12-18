
// KLS_EditorMFC.cpp : Defines the class behaviors for the application.
//

#include "pch.h"
#include "framework.h"
#include "afxwinappex.h"
#include "afxdialogex.h"
#include "KLS_EditorMFC.h"
#include "MainFrm.h"

#include "KLS_EditorMFCDoc.h"
#include "KLS_EditorMFCView.h"
#include "myApplication.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CKLSEditorMFCApp

BEGIN_MESSAGE_MAP(CKLSEditorMFCApp, CWinAppEx)
	ON_COMMAND(ID_APP_ABOUT, &CKLSEditorMFCApp::OnAppAbout)
	// Standard file based document commands
	ON_COMMAND(ID_FILE_NEW, &CWinAppEx::OnFileNew)
	ON_COMMAND(ID_FILE_OPEN, &CWinAppEx::OnFileOpen)
END_MESSAGE_MAP()


// CKLSEditorMFCApp construction

CKLSEditorMFCApp::CKLSEditorMFCApp() noexcept
{
	m_bHiColorIcons = TRUE;


	m_nAppLook = 0;
	// support Restart Manager
	m_dwRestartManagerSupportFlags = AFX_RESTART_MANAGER_SUPPORT_RESTART_ASPECTS;
#ifdef _MANAGED
	// If the application is built using Common Language Runtime support (/clr):
	//     1) This additional setting is needed for Restart Manager support to work properly.
	//     2) In your project, you must add a reference to System.Windows.Forms in order to build.
	System::Windows::Forms::Application::SetUnhandledExceptionMode(System::Windows::Forms::UnhandledExceptionMode::ThrowException);
#endif

	// TODO: replace application ID string below with unique ID string; recommended
	// format for string is CompanyName.ProductName.SubProduct.VersionInformation
	SetAppID(_T("KLSEditorMFC.AppID.NoVersion"));

	// TODO: add construction code here,
	// Place all significant initialization in InitInstance
}

// The one and only CKLSEditorMFCApp object

CKLSEditorMFCApp theApp;


// CKLSEditorMFCApp initialization

BOOL CKLSEditorMFCApp::InitInstance()
{
	// InitCommonControlsEx() is required on Windows XP if an application
	// manifest specifies use of ComCtl32.dll version 6 or later to enable
	// visual styles.  Otherwise, any window creation will fail.
	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	// Set this to include all the common control classes you want to use
	// in your application.
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	CWinAppEx::InitInstance();


	// Initialize OLE libraries
	if (!AfxOleInit())
	{
		AfxMessageBox(IDP_OLE_INIT_FAILED);
		return FALSE;
	}

	AfxEnableControlContainer();

	EnableTaskbarInteraction(FALSE);

	// AfxInitRichEdit2() is required to use RichEdit control
	// AfxInitRichEdit2();

	// Standard initialization
	// If you are not using these features and wish to reduce the size
	// of your final executable, you should remove from the following
	// the specific initialization routines you do not need
	// Change the registry key under which our settings are stored
	// TODO: You should modify this string to be something appropriate
	// such as the name of your company or organization
	SetRegistryKey(_T("Local AppWizard-Generated Applications"));
	LoadStdProfileSettings(4);  // Load standard INI file options (including MRU)


	InitContextMenuManager();

	InitKeyboardManager();

	InitTooltipManager();
	CMFCToolTipInfo ttParams;
	ttParams.m_bVislManagerTheme = TRUE;
	theApp.GetTooltipManager()->SetTooltipParams(AFX_TOOLTIP_TYPE_ALL,
		RUNTIME_CLASS(CMFCToolTipCtrl), &ttParams);

	// Register the application's document templates.  Document templates
	//  serve as the connection between documents, frame windows and views
	CSingleDocTemplate* pDocTemplate;
	pDocTemplate = new CSingleDocTemplate(
		IDR_MAINFRAME,
		RUNTIME_CLASS(CKLSEditorMFCDoc),
		RUNTIME_CLASS(CMainFrame),       // main SDI frame window
		RUNTIME_CLASS(CKLSEditorMFCView));
	if (!pDocTemplate)
		return FALSE;
	AddDocTemplate(pDocTemplate);


	// Parse command line for standard shell commands, DDE, file open
	CCommandLineInfo cmdInfo;
	ParseCommandLine(cmdInfo);

	// Enable DDE Execute open
	EnableShellOpen();
	RegisterShellFileTypes(TRUE);


	// Dispatch commands specified on the command line.  Will return FALSE if
	// app was launched with /RegServer, /Register, /Unregserver or /Unregister.
	if (!ProcessShellCommand(cmdInfo))
		return FALSE;

	CFrameWnd* mainFrame = DYNAMIC_DOWNCAST(CFrameWnd, m_pMainWnd);
	CView* renderView = mainFrame != nullptr ? mainFrame->GetActiveView() : nullptr;
	if (renderView == nullptr || !InitializeEngine(renderView->GetSafeHwnd()))
	{
		AfxMessageBox(_T("Failed to initialize KLSGameEngine in the MFC render view or load the texture asset directory."), MB_ICONERROR);
		return FALSE;
	}

	// The one and only window has been initialized, so show and update it
	m_pMainWnd->ShowWindow(SW_SHOWMAXIMIZED);
	m_pMainWnd->UpdateWindow();
	// call DragAcceptFiles only if there's a suffix
	//  In an SDI app, this should occur after ProcessShellCommand
	// Enable drag/drop open
	m_pMainWnd->DragAcceptFiles();
	return TRUE;
}

int CKLSEditorMFCApp::ExitInstance()
{
	CleanupEngine();

	//TODO: handle additional resources you may have added
	AfxOleTerm(FALSE);

	return CWinAppEx::ExitInstance();
}

bool CKLSEditorMFCApp::InitializeEngine(HWND hostWindow)
{
	m_Engine = new myApplication();
	m_Engine->initialize();
	KLS::core::KLS_EngineCreationParameters params;
		params.m_AssetDirectory = std::filesystem::current_path() / "Assets";
	KLS_CHECK(m_Engine->create(params, hostWindow), "Failed to create myApplication.", KLS_FAILURE);
	KLS_CHECK(m_Engine->postCreate(), "Failed to create myApplication.", KLS_FAILURE);
	m_LastEngineTick = std::chrono::steady_clock::now();
	return true;
}

bool CKLSEditorMFCApp::UpdateEngine()
{
	if (m_Engine != nullptr)
	{
		const auto now = std::chrono::steady_clock::now();
		const double elapsedSeconds = m_LastEngineTick.time_since_epoch().count() == 0
			? 0.0
			: std::chrono::duration<double>(now - m_LastEngineTick).count();
		m_LastEngineTick = now;
		return m_Engine->tick(elapsedSeconds);
	}
	return false;
}

void CKLSEditorMFCApp::CleanupEngine()
{
	if (m_Engine != nullptr)
	{
		m_Engine->cleanup();
		delete m_Engine;
		m_Engine = nullptr;
	}
	m_LastEngineTick = {};
}

// CKLSEditorMFCApp message handlers


// CAboutDlg dialog used for App About

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg() noexcept;

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

// Implementation
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() noexcept : CDialogEx(IDD_ABOUTBOX)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

// App command to run the dialog
void CKLSEditorMFCApp::OnAppAbout()
{
	CAboutDlg aboutDlg;
	aboutDlg.DoModal();
}

// CKLSEditorMFCApp customization load/save methods

void CKLSEditorMFCApp::PreLoadState()
{
	BOOL bNameValid;
	CString strName;
	bNameValid = strName.LoadString(IDS_EDIT_MENU);
	ASSERT(bNameValid);
	GetContextMenuManager()->AddMenu(strName, IDR_POPUP_EDIT);
	bNameValid = strName.LoadString(IDS_EXPLORER);
	ASSERT(bNameValid);
	GetContextMenuManager()->AddMenu(strName, IDR_POPUP_EXPLORER);
}

void CKLSEditorMFCApp::LoadCustomState()
{
}

void CKLSEditorMFCApp::SaveCustomState()
{
}

// CKLSEditorMFCApp message handlers



