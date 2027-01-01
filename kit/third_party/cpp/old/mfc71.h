// The classes of MFC 7.1 (Visual C++ 2003) as far as a game needs them that opens its window and its settings with them. Written from Microsoft's
// documentation of MFC. Sizes, the places of members that programs touch themselves and the order of the virtual functions were read in the code
// and the source of WinMerge 2.8.6 (GPL), which is built on the same library. What else lies inside is this library's own.
#pragma once
typedef decltype(sizeof 0) size_t;
typedef unsigned long DWORD;
typedef unsigned int UINT;
typedef int BOOL;
typedef unsigned short WORD;
typedef long LRESULT, LPARAM, HRESULT;
typedef struct HWND__ *HWND;
typedef struct HINSTANCE__ *HINSTANCE;
typedef struct HMENU__ *HMENU;
typedef LRESULT(__stdcall *WNDPROC)(HWND, UINT, UINT, LPARAM);
struct tagRECT { long left, top, right, bottom; };
struct tagPOINT { long x, y; };
class CPoint : public tagPOINT {};
struct tagMSG { HWND hwnd; UINT message; UINT wParam; LPARAM lParam; DWORD time; tagPOINT pt; };
struct tagCREATESTRUCTA { void *lpCreateParams; HINSTANCE hInstance; HMENU hMenu; HWND hwndParent; int cy, cx, y, x; long style; const char *lpszName, *lpszClass; DWORD dwExStyle; };
struct tagWNDCLASSA { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; void *hIcon, *hCursor, *hbrBackground; const char *lpszMenuName, *lpszClassName; };
struct tagDRAWITEMSTRUCT { UINT CtlType, CtlID; };
struct tagMEASUREITEMSTRUCT { UINT CtlType, CtlID; };
struct tagCOMPAREITEMSTRUCT { UINT CtlType, CtlID; };
struct tagDELETEITEMSTRUCT { UINT CtlType, CtlID; };
struct tagNMHDR { HWND hwndFrom; UINT idFrom, code; };
struct tagTOOLINFOA { UINT cbSize, uFlags; HWND hwnd; UINT uId; tagRECT rect; HINSTANCE hinst; const char *lpszText; LPARAM lParam; };
struct tagVARIANT { long long parts[2]; };
struct DLGTEMPLATE { DWORD style, dwExtendedStyle; WORD cdit; short x, y, cx, cy; };
struct _GUID;
struct _SECURITY_ATTRIBUTES;
struct IUnknown; struct IDispatch; struct ITypeLib; struct IConnectionPoint; struct IAccessibleProxy;
struct AFX_OLECMDMAP; struct AFX_DISPMAP; struct AFX_CONNECTIONMAP; struct AFX_INTERFACEMAP; struct AFX_EVENTSINKMAP; struct AFX_CMDHANDLERINFO; struct _AFX_OCC_DIALOG_INFO;
struct CCreateContext;
class CArchive; class CDumpContext; class CTypeLibCache; class CPtrArray; class CDocument; class CScrollBar; class CFont; class COleControlContainer; class COleControlSite;
class CWnd; class CObject; class __single_inheritance CCmdTarget; class CException;

// -- CString: one pointer, to the text. Before the text lies how long it is, who made it and how many share it. ------------------------------
namespace ATL {
struct CStringData;
struct IAtlStringMgr {
    virtual CStringData *__thiscall Allocate(int length, int size) = 0;
    virtual void __thiscall Free(CStringData *) = 0;
    virtual CStringData *__thiscall Reallocate(CStringData *, int length, int size) = 0;
    virtual CStringData *__thiscall GetNilString() = 0;
    virtual IAtlStringMgr *__thiscall Clone() = 0;
};
struct CStringData { IAtlStringMgr *pStringMgr; int nDataLength, nAllocLength; long nRefs; };
static_assert(sizeof(CStringData) == 16);
template <typename Letter> class ChTraitsCRT {};
template <typename Letter, bool InDll = false> class CSimpleStringT {
public:
    operator const Letter *() const;
    Letter *GetBuffer(int least);
    Letter *GetBufferSetLength(int length);
    int GetLength() const;
    IAtlStringMgr *GetManager() const;
    bool IsEmpty() const;
    void ReleaseBuffer(int length = -1);
    static int __cdecl StringLength(const Letter *);
protected:
    static void __cdecl Concatenate(CSimpleStringT &, const Letter *, int, const Letter *, int);
    __forceinline CStringData *data() const { return reinterpret_cast<CStringData *>(text) - 1; }
    void fill(const Letter *from, int length);
    void let_go();
    Letter *text;
};
}
template <typename Letter, class Traits> class StrTraitMFC_DLL {};
namespace ATL {
template <typename Letter, class Traits> class CStringT : public CSimpleStringT<Letter, true> {
public:
    CStringT();
    CStringT(const CStringT &);
    CStringT(const Letter *);
    explicit CStringT(IAtlStringMgr *);
    ~CStringT();
    CStringT &operator=(const CStringT &);
    CStringT &operator=(const Letter *);
    CStringT &operator+=(Letter);
};
}
typedef ATL::CStringT<char, StrTraitMFC_DLL<char, ATL::ChTraitsCRT<char>>> CString;
static_assert(sizeof(CString) == 4);

// -- Objects ---------------------------------------------------------------------------------------------------------------------------------
struct CRuntimeClass {
    const char *m_lpszClassName;
    int m_nObjectSize;
    UINT m_wSchema;
    CObject *(__stdcall *m_pfnCreateObject)();
    CRuntimeClass *(__stdcall *m_pfnGetBaseClass)();
    CRuntimeClass *m_pNextClass;
    const void *m_pClassInit;
};
static_assert(sizeof(CRuntimeClass) == 0x1c);
struct AFX_MSGMAP_ENTRY { UINT nMessage, nCode, nID, nLastID, nSig; void (CCmdTarget::*pfn)(); };
struct AFX_MSGMAP { const AFX_MSGMAP *(__stdcall *pfnGetBaseMap)(); const AFX_MSGMAP_ENTRY *lpEntries; };
static_assert(sizeof(AFX_MSGMAP_ENTRY) == 24);

class CObject {
public:
    virtual CRuntimeClass *GetRuntimeClass() const;
    virtual ~CObject() {}
    virtual void Serialize(CArchive &) {}
    virtual void AssertValid() const {}
    virtual void Dump(CDumpContext &) const {}
    BOOL IsKindOf(const CRuntimeClass *) const;
};
class CException : public CObject {
public:
    CException();
    explicit CException(BOOL heap);
    static CRuntimeClass *__stdcall GetThisClass();
    CRuntimeClass *GetRuntimeClass() const override { return GetThisClass(); }
    virtual BOOL GetErrorMessage(char *, UINT, UINT *) { return 0; }
    virtual int ReportError(UINT type = 0, UINT id = 0);
    void Delete();
private:
    BOOL heap_;
};
static_assert(sizeof(CException) == 8, "a program's own member comes next");
class CArchive {
public:
    void FillBuffer(UINT);
    void Flush();
    UINT Read(void *, UINT);
    void Write(const void *, UINT);
};
class CCmdTarget : public CObject {
public:
    CCmdTarget() : references(1), more() {}
    virtual BOOL OnCmdMsg(UINT id, int code, void *extra, AFX_CMDHANDLERINFO *);
    virtual void OnFinalRelease();
    virtual BOOL IsInvokeAllowed(long);
    virtual BOOL GetDispatchIID(_GUID *);
    virtual UINT GetTypeInfoCount();
    virtual CTypeLibCache *GetTypeLibCache();
    virtual HRESULT GetTypeLib(DWORD, ITypeLib **);
protected:
    virtual const AFX_MSGMAP *GetMessageMap() const;
    virtual const AFX_OLECMDMAP *GetCommandMap() const;
    virtual const AFX_DISPMAP *GetDispatchMap() const;
    virtual const AFX_CONNECTIONMAP *GetConnectionMap() const;
    virtual const AFX_INTERFACEMAP *GetInterfaceMap() const;
    virtual const AFX_EVENTSINKMAP *GetEventSinkMap() const;
public:
    virtual BOOL OnCreateAggregates();
    virtual IUnknown *GetInterfaceHook(const void *);
protected:
    virtual BOOL GetExtraConnectionPoints(CPtrArray *);
    virtual IConnectionPoint *GetConnectionHook(const _GUID &);
    const AFX_MSGMAP_ENTRY *entry(UINT message, UINT code, UINT id) const; // the nearest class first
private:
    long references;
    void *more[6];
};
static_assert(sizeof(CCmdTarget) == 0x20, "the handle of a window, and the main window of a thread, come next");

// -- Threads and the application ---------------------------------------------------------------------------------------------------------------
class CWinThread : public CCmdTarget {
public:
    CWinThread();
    virtual ~CWinThread();
    CRuntimeClass *GetRuntimeClass() const override;
    virtual BOOL InitInstance() { return 0; }
    virtual int Run();
    virtual BOOL PreTranslateMessage(tagMSG *);
    virtual BOOL PumpMessage();
    virtual BOOL OnIdle(LRESULT count);
    virtual BOOL IsIdleMessage(tagMSG *);
    virtual int ExitInstance();
    virtual LRESULT ProcessWndProcException(CException *, const tagMSG *);
    virtual BOOL ProcessMessageFilter(int code, tagMSG *);
    virtual CWnd *GetMainWnd();
    virtual void Delete();
    CWnd *m_pMainWnd;       // 0x20
    CWnd *m_pActiveWnd;
    BOOL m_bAutoDelete;
    void *m_hThread;        // 0x2c
    DWORD m_nThreadID;
    tagMSG message;
    UINT(__cdecl *work)(void *);
    void *given;
};
class CCommandLineInfo : public CObject {
public:
    CCommandLineInfo();
    virtual ~CCommandLineInfo();
    virtual void ParseParam(const char *text, BOOL flag, BOOL last);
    BOOL m_bShowSplash, m_bRunEmbedded, m_bRunAutomated;
    int m_nShellCommand;
    CString m_strFileName, m_strPrinterName, m_strDriverName, m_strPortName;
};
static_assert(sizeof(CCommandLineInfo) == 0x24);
class CWinApp : public CWinThread {
public:
    explicit CWinApp(const char *name = nullptr);
    virtual ~CWinApp();
    CRuntimeClass *GetRuntimeClass() const override;
    int Run() override;
    int ExitInstance() override;
    BOOL OnIdle(LRESULT count) override;
    LRESULT ProcessWndProcException(CException *, const tagMSG *) override;
    virtual void InitLibId() {}
    virtual BOOL Register();
    virtual BOOL Unregister();
    virtual CDocument *OpenDocumentFile(const char *);
    virtual void AddToRecentFileList(const char *);
    virtual BOOL InitApplication();
    virtual BOOL SaveAllModified();
    virtual int DoMessageBox(const char *, UINT type, UINT help);
    virtual void DoWaitCursor(int);
    virtual BOOL OnDDECommand(char *);
    virtual void WinHelpA(DWORD, UINT);
    virtual void HtmlHelpA(DWORD, UINT);
    virtual void WinHelpInternal(DWORD, UINT);
    virtual HINSTANCE LoadAppLangResourceDLL();
    virtual BOOL LoadSysPolicies();
    void ParseCommandLine(CCommandLineInfo &);
    UINT GetProfileIntA(const char *section, const char *name, int otherwise);
    CString GetProfileStringA(const char *section, const char *name, const char *otherwise);
    BOOL WriteProfileInt(const char *section, const char *name, int value);
    BOOL WriteProfileStringA(const char *section, const char *name, const char *value);
    const char *name() const { return title; }
protected:
    static const AFX_MSGMAP *__stdcall GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override { return GetThisMessageMap(); }
    void SetRegistryKey(const char *company);
    void OnHelp();
private:
    void *section_key(const char *section, bool write) const;
    char *title, *company;
    char rest[0xa4 - 0x60];
};
static_assert(sizeof(CWinApp) == 0xa4, "a program's own members come next");
class AFX_MODULE_STATE { // what programs read there themselves: the application and the handle of the program
public:
    virtual ~AFX_MODULE_STATE() {}
    CWinApp *m_pCurrentWinApp;
    HINSTANCE m_hCurrentInstanceHandle, m_hCurrentResourceHandle;
    const char *m_lpszCurrentAppName;
    void *more[60];
};

// -- Windows -----------------------------------------------------------------------------------------------------------------------------------
class CDataExchange { public: BOOL m_bSaveAndValidate; CWnd *m_pDlgWnd; HWND m_hWndLastControl; BOOL m_bEditLastControl; };
class CWnd : public CCmdTarget {
public:
    CWnd();
    explicit CWnd(HWND known); // wndTop and the like
    virtual ~CWnd();
    static const CWnd wndTop, wndBottom;
    CRuntimeClass *GetRuntimeClass() const override;
    void OnFinalRelease() override;
protected:
    static const AFX_MSGMAP *__stdcall GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override;
    const AFX_INTERFACEMAP *GetInterfaceMap() const override;
public:
    virtual void PreSubclassWindow();
    virtual BOOL Create(const char *kind, const char *title, DWORD style, const tagRECT &, CWnd *parent, UINT id, CCreateContext *context = nullptr);
    // Virtual functions of one name lie in the table from the last to the first.
    virtual BOOL CreateEx(DWORD more, const char *kind, const char *title, DWORD style, int x, int y, int width, int height, HWND parent, HMENU menu, void *given);
    virtual BOOL CreateEx(DWORD more, const char *kind, const char *title, DWORD style, const tagRECT &, CWnd *parent, UINT id, void *given);
    virtual BOOL DestroyWindow();
    virtual BOOL PreCreateWindow(tagCREATESTRUCTA &);
    virtual void CalcWindowRect(tagRECT *, UINT adjust);
    virtual int OnToolHitTest(CPoint, tagTOOLINFOA *) const;
    virtual CScrollBar *GetScrollBarCtrl(int) const;
    virtual void WinHelpA(DWORD, UINT);
    virtual void HtmlHelpA(DWORD, UINT);
    virtual void WinHelpInternal(DWORD, UINT);
    virtual BOOL ContinueModal();
    virtual void EndModalLoop(int result);
    virtual HRESULT EnsureStdObj();
    virtual HRESULT get_accParent(IDispatch **);
    virtual HRESULT get_accChildCount(long *);
    virtual HRESULT get_accChild(tagVARIANT, IDispatch **);
    virtual HRESULT get_accName(tagVARIANT, __wchar_t **);
    virtual HRESULT get_accValue(tagVARIANT, __wchar_t **);
    virtual HRESULT get_accDescription(tagVARIANT, __wchar_t **);
    virtual HRESULT get_accRole(tagVARIANT, tagVARIANT *);
    virtual HRESULT get_accState(tagVARIANT, tagVARIANT *);
    virtual HRESULT get_accHelp(tagVARIANT, __wchar_t **);
    virtual HRESULT get_accHelpTopic(__wchar_t **, tagVARIANT, long *);
    virtual HRESULT get_accKeyboardShortcut(tagVARIANT, __wchar_t **);
    virtual HRESULT get_accFocus(tagVARIANT *);
    virtual HRESULT get_accSelection(tagVARIANT *);
    virtual HRESULT get_accDefaultAction(tagVARIANT, __wchar_t **);
    virtual HRESULT accSelect(long, tagVARIANT);
    virtual HRESULT accLocation(long *, long *, long *, long *, tagVARIANT);
    virtual HRESULT accNavigate(long, tagVARIANT, tagVARIANT *);
    virtual HRESULT accHitTest(long, long, tagVARIANT *);
    virtual HRESULT accDoDefaultAction(tagVARIANT);
    virtual HRESULT put_accName(tagVARIANT, __wchar_t *);
    virtual HRESULT put_accValue(tagVARIANT, __wchar_t *);
    virtual HRESULT SetProxy(IAccessibleProxy *);
    virtual HRESULT CreateAccessibleProxy(UINT, LPARAM, LRESULT *);
protected:
    virtual BOOL OnCommand(UINT, LPARAM);
    virtual BOOL OnNotify(UINT, LPARAM, LRESULT *);
    virtual WNDPROC *GetSuperWndProcAddr();
    virtual void DoDataExchange(CDataExchange *) {}
public:
    virtual void BeginModalState() { EnableWindow(0); }
    virtual void EndModalState() { EnableWindow(1); }
    virtual BOOL PreTranslateMessage(tagMSG *);
    virtual BOOL OnAmbientProperty(COleControlSite *, long, tagVARIANT *);
protected:
    virtual LRESULT WindowProc(UINT, UINT, LPARAM);
    virtual BOOL OnWndMsg(UINT, UINT, LPARAM, LRESULT *);
    virtual LRESULT DefWindowProcA(UINT, UINT, LPARAM);
    virtual void PostNcDestroy();
    virtual BOOL OnChildNotify(UINT, UINT, LPARAM, LRESULT *);
public:
    virtual BOOL CheckAutoCenter();
    virtual BOOL IsFrameWnd() const;
protected:
    virtual BOOL CreateControlContainer(COleControlContainer **);
    virtual BOOL CreateControlSite(COleControlContainer *, COleControlSite **, UINT, const _GUID &);
    virtual BOOL SetOccDialogInfo(_AFX_OCC_DIALOG_INFO *);
    LRESULT Default();
    void OnDestroy();
    void OnSetFocus(CWnd *);
public:
    BOOL EnableWindow(BOOL = 1);
    BOOL IsWindowEnabled() const;
    CWnd *GetDlgItem(int) const;
    BOOL SetWindowPos(const CWnd *after, int x, int y, int width, int height, UINT flags);
    void SetWindowTextA(const char *);
    BOOL ShowWindow(int);
    BOOL UpdateData(BOOL save = 1);

    // This library's own.
    static CWnd *known(HWND);     // the program's object for a window, or nullptr
    static CWnd *any(HWND);       // or one made for it, which stays
    static LRESULT __stdcall procedure(HWND, UINT, UINT, LPARAM);
    void take(HWND);              // its messages come here from now on
    BOOL take_control(HWND);
    void leave();
    int modal_loop();
    void catch_next();            // the next window that is created is this one's
    HWND m_hWnd;                  // 0x20
protected:
    BOOL pass_to_child(HWND child, UINT, UINT, LPARAM, LRESULT *);
    CWnd *next;
    WNDPROC before;
    const tagMSG *current;
    BOOL modal;
    int result;
    BOOL made_here;
    void *rest[6];
};
static_assert(sizeof(CWnd) == 0x54);
class CDialog : public CWnd {
public:
    CDialog(UINT id, CWnd *parent = nullptr);
    virtual ~CDialog();
    static CRuntimeClass *__stdcall GetThisClass();
    CRuntimeClass *GetRuntimeClass() const override;
    BOOL OnCmdMsg(UINT id, int code, void *extra, AFX_CMDHANDLERINFO *) override;
    BOOL PreTranslateMessage(tagMSG *) override;
    BOOL CheckAutoCenter() override;
    using CWnd::Create;
    virtual BOOL Create(const char *name, CWnd *parent = nullptr);
    virtual BOOL Create(UINT id, CWnd *parent = nullptr) { return Create(reinterpret_cast<const char *>(id & 0xffff), parent); }
    virtual BOOL CreateIndirect(const DLGTEMPLATE *, CWnd *parent = nullptr, void *given = nullptr);
    virtual BOOL CreateIndirect(void *, CWnd *parent = nullptr);
    virtual int DoModal();
    virtual BOOL OnInitDialog();
    virtual void OnSetFont(CFont *);
protected:
    virtual void OnOK();
    virtual void OnCancel();
    virtual void PreInitDialog();
    BOOL SetOccDialogInfo(_AFX_OCC_DIALOG_INFO *) override;
    static const AFX_MSGMAP *__stdcall GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override { return GetThisMessageMap(); }
private:
    static int __stdcall dialog_procedure(HWND, UINT, UINT, LPARAM);
    BOOL build(const DLGTEMPLATE *, CWnd *parent);
    void end(int result);
    const char *template_name;
    CWnd *parent_, *owner; // what the program gave, and whose it is now
    BOOL centred;
    void *rest_[4];
};
static_assert(sizeof(CDialog) == 0x74);
class CStatic : public CWnd {
public:
    virtual ~CStatic();
    CRuntimeClass *GetRuntimeClass() const override;
    using CWnd::Create;
    virtual BOOL Create(const char *text, DWORD style, const tagRECT &, CWnd *parent, UINT id = 0xffff);
    virtual void DrawItem(tagDRAWITEMSTRUCT *);
protected:
    BOOL OnChildNotify(UINT, UINT, LPARAM, LRESULT *) override;
};
class CButton : public CWnd {
public:
    virtual ~CButton();
    CRuntimeClass *GetRuntimeClass() const override;
    using CWnd::Create;
    virtual BOOL Create(const char *text, DWORD style, const tagRECT &, CWnd *parent, UINT id);
    virtual void DrawItem(tagDRAWITEMSTRUCT *);
protected:
    BOOL OnChildNotify(UINT, UINT, LPARAM, LRESULT *) override;
};
class CComboBox : public CWnd {
public:
    virtual ~CComboBox();
    CRuntimeClass *GetRuntimeClass() const override;
    using CWnd::Create;
    virtual BOOL Create(DWORD style, const tagRECT &, CWnd *parent, UINT id);
    virtual void DrawItem(tagDRAWITEMSTRUCT *);
    virtual void MeasureItem(tagMEASUREITEMSTRUCT *);
    virtual int CompareItem(tagCOMPAREITEMSTRUCT *);
    virtual void DeleteItem(tagDELETEITEMSTRUCT *);
protected:
    BOOL OnChildNotify(UINT, UINT, LPARAM, LRESULT *) override;
};
class CToolTipCtrl : public CWnd {
public:
    CToolTipCtrl();
    virtual ~CToolTipCtrl();
    using CWnd::Create;
    virtual BOOL Create(CWnd *parent, DWORD style = 0);
    BOOL AddTool(CWnd *, const char *text, const tagRECT *, UINT id);
private:
    void *rest[7];
};
static_assert(sizeof(CToolTipCtrl) == 0x70);

CWinThread *__stdcall AfxBeginThread(UINT(__cdecl *)(void *), void *, int priority, UINT stack, DWORD flags, _SECURITY_ATTRIBUTES *);
AFX_MODULE_STATE *__stdcall AfxGetModuleState();
HINSTANCE __stdcall AfxFindResourceHandle(const char *, const char *);
int __stdcall AfxMessageBox(const char *, UINT type, UINT help);
int __stdcall AfxWinMain(HINSTANCE, HINSTANCE, char *, int);
BOOL __stdcall AfxRegisterClass(tagWNDCLASSA *);
void __stdcall AfxAbort();
void __stdcall AfxThrowArchiveException(int, const char *);
void __stdcall DDX_Control(CDataExchange *, int, CWnd &);
void __stdcall DDX_Text(CDataExchange *, int, CString &);

inline CWinApp *app() { return AfxGetModuleState()->m_pCurrentWinApp; }
char *copied(const char *);
[[noreturn]] void not_there(const char *what);

extern "C" long __cdecl _InterlockedIncrement(volatile long *);
extern "C" long __cdecl _InterlockedDecrement(volatile long *);
#define KIT_API extern "C" __declspec(dllimport)
KIT_API void *__cdecl malloc(size_t);
KIT_API void __cdecl free(void *);
KIT_API void *__cdecl memcpy(void *, const void *, size_t);
KIT_API void *__cdecl memset(void *, int, size_t);
KIT_API size_t __cdecl strlen(const char *);
KIT_API void __cdecl exit(int);
#define KIT_WIN KIT_API
KIT_WIN HINSTANCE __stdcall GetModuleHandleA(const char *);
KIT_WIN DWORD __stdcall GetModuleFileNameA(HINSTANCE, char *, DWORD);
KIT_WIN char *__stdcall GetCommandLineA();
KIT_WIN void *__stdcall CreateThread(void *, size_t, DWORD(__stdcall *)(void *), void *, DWORD, DWORD *);
KIT_WIN BOOL __stdcall SetThreadPriority(void *, int);
KIT_WIN DWORD __stdcall ResumeThread(void *);
KIT_WIN BOOL __stdcall CloseHandle(void *);
KIT_WIN void *__stdcall GetCurrentThread();
KIT_WIN DWORD __stdcall GetCurrentThreadId();
KIT_WIN void __stdcall FatalAppExitA(UINT, const char *);
KIT_WIN void *__stdcall FindResourceA(HINSTANCE, const char *, const char *);
KIT_WIN void *__stdcall LoadResource(HINSTANCE, void *);
KIT_WIN void *__stdcall LockResource(void *);
KIT_WIN UINT __stdcall GetPrivateProfileIntA(const char *, const char *, int, const char *);
KIT_WIN DWORD __stdcall GetPrivateProfileStringA(const char *, const char *, const char *, char *, DWORD, const char *);
KIT_WIN BOOL __stdcall WritePrivateProfileStringA(const char *, const char *, const char *, const char *);
KIT_WIN long __stdcall RegCreateKeyExA(void *, const char *, DWORD, char *, DWORD, DWORD, void *, void **, DWORD *);
KIT_WIN long __stdcall RegOpenKeyExA(void *, const char *, DWORD, DWORD, void **);
KIT_WIN long __stdcall RegQueryValueExA(void *, const char *, DWORD *, DWORD *, void *, DWORD *);
KIT_WIN long __stdcall RegSetValueExA(void *, const char *, DWORD, DWORD, const void *, DWORD);
KIT_WIN long __stdcall RegDeleteValueA(void *, const char *);
KIT_WIN long __stdcall RegCloseKey(void *);
KIT_WIN int __stdcall LoadStringA(HINSTANCE, UINT, char *, int);
KIT_WIN int __stdcall MessageBoxA(HWND, const char *, const char *, UINT);
KIT_WIN BOOL __stdcall GetMessageA(tagMSG *, HWND, UINT, UINT);
KIT_WIN BOOL __stdcall PeekMessageA(tagMSG *, HWND, UINT, UINT, UINT);
KIT_WIN BOOL __stdcall TranslateMessage(const tagMSG *);
KIT_WIN LRESULT __stdcall DispatchMessageA(const tagMSG *);
KIT_WIN void __stdcall PostQuitMessage(int);
KIT_WIN BOOL __stdcall PostMessageA(HWND, UINT, UINT, LPARAM);
KIT_WIN HWND __stdcall GetParent(HWND);
KIT_WIN HWND __stdcall CreateWindowExA(DWORD, const char *, const char *, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void *);
KIT_WIN HWND __stdcall CreateDialogIndirectParamA(HINSTANCE, const DLGTEMPLATE *, HWND, int(__stdcall *)(HWND, UINT, UINT, LPARAM), LPARAM);
KIT_WIN void *__stdcall SetWindowsHookExA(int, LRESULT(__stdcall *)(int, UINT, LPARAM), HINSTANCE, DWORD);
KIT_WIN BOOL __stdcall UnhookWindowsHookEx(void *);
KIT_WIN LRESULT __stdcall CallNextHookEx(void *, int, UINT, LPARAM);
KIT_WIN long __stdcall SetWindowLongA(HWND, int, long);
KIT_WIN long __stdcall GetWindowLongA(HWND, int);
extern "C" __declspec(dllimport) LRESULT __stdcall DefWindowProcA(HWND, UINT, UINT, LPARAM);
KIT_WIN LRESULT __stdcall CallWindowProcA(WNDPROC, HWND, UINT, UINT, LPARAM);
KIT_WIN BOOL __stdcall GetClassInfoA(HINSTANCE, const char *, tagWNDCLASSA *);
KIT_WIN WORD __stdcall RegisterClassA(const tagWNDCLASSA *);
KIT_WIN void *__stdcall LoadCursorA(HINSTANCE, const char *);
KIT_WIN void *__stdcall SetCursor(void *);
KIT_WIN BOOL __stdcall IsDialogMessageA(HWND, tagMSG *);
KIT_WIN BOOL __stdcall AdjustWindowRectEx(tagRECT *, DWORD, BOOL, DWORD);
KIT_WIN BOOL __stdcall GetWindowRect(HWND, tagRECT *);
KIT_WIN int __stdcall GetSystemMetrics(int);
KIT_WIN int __stdcall GetWindowTextLengthA(HWND);
KIT_WIN int __stdcall GetWindowTextA(HWND, char *, int);
KIT_WIN HWND __stdcall GetActiveWindow();
KIT_WIN HWND __stdcall SetActiveWindow(HWND);
// Those that a class has under the same name.
namespace windows {
KIT_API BOOL __stdcall DestroyWindow(HWND);
KIT_API BOOL __stdcall EnableWindow(HWND, BOOL);
KIT_API BOOL __stdcall IsWindowEnabled(HWND);
KIT_API BOOL __stdcall ShowWindow(HWND, int);
KIT_API BOOL __stdcall SetWindowPos(HWND, HWND, int, int, int, int, UINT);
KIT_API BOOL __stdcall SetWindowTextA(HWND, const char *);
KIT_API HWND __stdcall GetDlgItem(HWND, int);
KIT_API LRESULT __stdcall SendMessageA(HWND, UINT, UINT, LPARAM);
}
