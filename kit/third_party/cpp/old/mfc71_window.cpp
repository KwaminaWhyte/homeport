// MFC 7.1 for games, second part: windows, dialogs and controls. mfc71.h says what it was written from.
#include "mfc71.h"

static CRuntimeClass target_class = {"CCmdTarget", sizeof(CCmdTarget), 0xffff, nullptr, [] { return static_cast<CObject *>(nullptr)->CObject::GetRuntimeClass(); }};
#define KIT_CLASS(name, of) static CRuntimeClass name##_class = {#name, sizeof(name), 0xffff, nullptr, []() -> CRuntimeClass * { return &of##_class; }}
#define CCmdTarget_class target_class
KIT_CLASS(CWinThread, CCmdTarget);
KIT_CLASS(CWinApp, CWinThread);
KIT_CLASS(CWnd, CCmdTarget);
KIT_CLASS(CDialog, CWnd);
KIT_CLASS(CStatic, CWnd);
KIT_CLASS(CButton, CWnd);
KIT_CLASS(CComboBox, CWnd);
#define KIT_RUNTIME(name) CRuntimeClass *name::GetRuntimeClass() const { return &name##_class; }
KIT_RUNTIME(CWinThread)
KIT_RUNTIME(CWinApp)
KIT_RUNTIME(CWnd)
KIT_RUNTIME(CDialog)
KIT_RUNTIME(CStatic)
KIT_RUNTIME(CButton)
KIT_RUNTIME(CComboBox)
CRuntimeClass *CDialog::GetThisClass() { return &CDialog_class; }

// -- Who gets a message ---------------------------------------------------------------------------------------------------------------------------
static const AFX_MSGMAP_ENTRY no_entries[] = {{}};
static const AFX_MSGMAP *__stdcall target_map()
{
    static const AFX_MSGMAP map = {nullptr, no_entries};
    return &map;
}
const AFX_MSGMAP *CCmdTarget::GetMessageMap() const { return target_map(); }
const AFX_OLECMDMAP *CCmdTarget::GetCommandMap() const { return nullptr; }
const AFX_DISPMAP *CCmdTarget::GetDispatchMap() const { return nullptr; }
const AFX_CONNECTIONMAP *CCmdTarget::GetConnectionMap() const { return nullptr; }
const AFX_INTERFACEMAP *CCmdTarget::GetInterfaceMap() const { return nullptr; }
const AFX_EVENTSINKMAP *CCmdTarget::GetEventSinkMap() const { return nullptr; }
void CCmdTarget::OnFinalRelease() { delete this; }
BOOL CCmdTarget::IsInvokeAllowed(long) { return 1; }
BOOL CCmdTarget::GetDispatchIID(_GUID *) { return 0; }
UINT CCmdTarget::GetTypeInfoCount() { return 0; }
CTypeLibCache *CCmdTarget::GetTypeLibCache() { return nullptr; }
HRESULT CCmdTarget::GetTypeLib(DWORD, ITypeLib **) { return static_cast<HRESULT>(0x8002801d); } // TYPE_E_LIBNOTREGISTERED
BOOL CCmdTarget::OnCreateAggregates() { return 1; }
IUnknown *CCmdTarget::GetInterfaceHook(const void *) { return nullptr; }
BOOL CCmdTarget::GetExtraConnectionPoints(CPtrArray *) { return 1; }
IConnectionPoint *CCmdTarget::GetConnectionHook(const _GUID &) { return nullptr; }
const AFX_MSGMAP_ENTRY *CCmdTarget::entry(UINT message, UINT code, UINT id) const
{
    for (const AFX_MSGMAP *map = GetMessageMap(); map; map = map->pfnGetBaseMap ? map->pfnGetBaseMap() : nullptr)
        for (const AFX_MSGMAP_ENTRY *one = map->lpEntries; one->nSig; ++one)
            if (one->nMessage == message && one->nCode == code && id >= one->nID && id <= one->nLastID) return one;
    return nullptr;
}
enum { WM_CREATE = 1, WM_DESTROY = 2, WM_SETFOCUS = 7, WM_KILLFOCUS = 8, WM_CLOSE = 16, WM_SETCURSOR = 0x20, WM_DRAWITEM = 0x2b, WM_MEASUREITEM, WM_DELETEITEM, WM_COMPAREITEM = 0x39,
       WM_NOTIFY = 0x4e, WM_NCCREATE = 0x81, WM_NCDESTROY = 0x82, WM_INITDIALOG = 0x110, WM_COMMAND = 0x111, WM_IDLE = 0x121, CHILD = 0x2000 };

// The function of an entry is called in the form that its number stands for. Those whose meaning is known from programs are here.
typedef void (CCmdTarget::*Any)();
BOOL CCmdTarget::OnCmdMsg(UINT id, int code, void *, AFX_CMDHANDLERINFO *info)
{
    const UINT message = static_cast<UINT>(code) >> 16 ? static_cast<UINT>(code) >> 16 : WM_COMMAND;
    const AFX_MSGMAP_ENTRY *const one = entry(message, static_cast<UINT>(code) & 0xffff, id);
    if (!one) return 0;
    if (info) return 1; // only asked whether there is one
    switch (one->nSig) {
    case 0x35: return (this->*one->pfn)(), 1;                                                        // void f()
    case 0x37: return (this->*reinterpret_cast<void (CCmdTarget::*)(UINT)>(one->pfn))(id), 1;        // void f(id), for a range of them
    case 0x38: return (this->*reinterpret_cast<BOOL (CCmdTarget::*)(UINT)>(one->pfn))(id);
    default: not_there("Homeport's mfc71.dll does not know this kind of command.");
    }
}
BOOL CWnd::OnWndMsg(UINT message, UINT w, LPARAM l, LRESULT *result)
{
    LRESULT none;
    if (!result) result = &none;
    if (message == WM_COMMAND) return *result = 1, OnCommand(w, l);
    if (message == WM_NOTIFY) return l && OnNotify(w, l, result);
    if (message == WM_DRAWITEM || message == WM_MEASUREITEM || message == WM_DELETEITEM || message == WM_COMPAREITEM) // a control draws itself
        if (w && pass_to_child(windows::GetDlgItem(m_hWnd, static_cast<int>(w)), message, w, l, result)) return 1;
    const AFX_MSGMAP_ENTRY *const one = entry(message, 0, 0);
    if (!one) return 0;
    const UINT low = static_cast<WORD>(l), high = static_cast<WORD>(static_cast<DWORD>(l) >> 16);
    const int x = static_cast<short>(low), y = static_cast<short>(high);
    *result = 0;
    switch (one->nSig) {
#define KIT_CALL(type, ...) (static_cast<CCmdTarget *>(this)->*reinterpret_cast<type>(one->pfn))(__VA_ARGS__)
    case 0x05: *result = KIT_CALL(BOOL (CCmdTarget::*)(CWnd *, UINT, UINT), any(reinterpret_cast<HWND>(w)), low, high); return 1;  // OnSetCursor
    case 0x0d: *result = KIT_CALL(int (CCmdTarget::*)(LPARAM), l); return 1;                                                         // OnCreate
    case 0x10: KIT_CALL(Any); return 1;                                                                                              // OnDestroy, OnClose, OnPaint
    case 0x11: KIT_CALL(void (CCmdTarget::*)(UINT), w); return 1;                                                                    // OnTimer
    case 0x12: KIT_CALL(void (CCmdTarget::*)(UINT, UINT), w, static_cast<UINT>(l)); return 1;                                        // OnActivateApp
    case 0x16: KIT_CALL(void (CCmdTarget::*)(UINT, int, int), w, static_cast<int>(low), static_cast<int>(high)); return 1;           // OnSize
    case 0x1b: KIT_CALL(void (CCmdTarget::*)(UINT, LPARAM), w, l); return 1;                                                         // OnSysCommand
    case 0x20: KIT_CALL(void (CCmdTarget::*)(CWnd *), any(reinterpret_cast<HWND>(w))); return 1;                                     // OnSetFocus, OnKillFocus
    case 0x29: KIT_CALL(void (CCmdTarget::*)(LPARAM), l); return 1;                                                                  // OnGetMinMaxInfo
    case 0x32: KIT_CALL(void (CCmdTarget::*)(UINT, int, int), w, x, y); return 1;                                                    // OnNcLButtonDblClk: a place
#undef KIT_CALL
    default: not_there("Homeport's mfc71.dll does not know this kind of message.");
    }
}
// A command goes to the window, to the one it was made in when it is a dialog, and to the application. A control hears of its own first.
BOOL CWnd::OnCommand(UINT w, LPARAM l)
{
    LRESULT result;
    if (l && pass_to_child(reinterpret_cast<HWND>(l), WM_COMMAND, w, l, &result)) return 1;
    const UINT id = w & 0xffff;
    return id && OnCmdMsg(id, l ? static_cast<int>(w >> 16) : 0, nullptr, nullptr);
}
BOOL CWnd::OnNotify(UINT, LPARAM l, LRESULT *result)
{
    const tagNMHDR *const notice = reinterpret_cast<const tagNMHDR *>(l);
    return pass_to_child(notice->hwndFrom, WM_NOTIFY, notice->idFrom, l, result);
}
BOOL CWnd::pass_to_child(HWND child, UINT message, UINT w, LPARAM l, LRESULT *result)
{
    CWnd *const control = known(child);
    return control && control->OnChildNotify(message, w, l, result);
}
BOOL CWnd::OnChildNotify(UINT, UINT, LPARAM, LRESULT *) { return 0; }

// -- Windows and their objects ------------------------------------------------------------------------------------------------------------------------
static CWnd *windows_here, *coming; // all of the program's, and the one whose window is being made
static void *hook;
const CWnd CWnd::wndTop(static_cast<HWND>(nullptr)), CWnd::wndBottom(reinterpret_cast<HWND>(1));
CWnd::CWnd() : m_hWnd(), next(), before(), current(), modal(), result(), made_here(), rest() {}
CWnd::CWnd(HWND known) : CWnd() { m_hWnd = known; }
CWnd::~CWnd()
{
    if (m_hWnd && known(m_hWnd) == this) CWnd::DestroyWindow();
    if (coming == this) coming = nullptr;
}
CWnd *CWnd::known(HWND window)
{
    for (CWnd *one = window ? windows_here : nullptr; one; one = one->next) if (one->m_hWnd == window) return one;
    return nullptr;
}
CWnd *CWnd::any(HWND window)
{
    if (!window) return nullptr;
    if (CWnd *const one = known(window)) return one;
    CWnd *const made = new CWnd;
    return made->m_hWnd = window, made->made_here = 1, made->next = windows_here, windows_here = made;
}
void CWnd::take(HWND window)
{
    if (CWnd *const other = known(window); other && other->made_here) other->leave(), delete other;
    m_hWnd = window, next = windows_here, windows_here = this;
    PreSubclassWindow();
    const WNDPROC old = reinterpret_cast<WNDPROC>(SetWindowLongA(window, -4, reinterpret_cast<long>(procedure)));
    if (old != procedure) before = old;
}
void CWnd::leave()
{
    for (CWnd **one = &windows_here; *one; one = &(*one)->next) if (*one == this) { *one = next; break; }
    m_hWnd = nullptr, next = nullptr;
}
static LRESULT __stdcall at_creation(int code, UINT w, LPARAM l)
{
    if (code == 3 && coming) { // the first window after the wish is the one that was wished for; what it makes itself is not
        CWnd *const one = coming;
        coming = nullptr, one->take(reinterpret_cast<HWND>(w));
    }
    return CallNextHookEx(hook, code, w, l);
}
void CWnd::catch_next()
{
    if (!hook) hook = SetWindowsHookExA(5, at_creation, nullptr, GetCurrentThreadId());
    coming = this;
}
static void caught()
{
    if (hook) UnhookWindowsHookEx(hook);
    hook = nullptr, coming = nullptr;
}
LRESULT CWnd::procedure(HWND window, UINT message, UINT w, LPARAM l)
{
    CWnd *const one = known(window);
    if (!one) return ::DefWindowProcA(window, message, w, l);
    const tagMSG now = {window, message, w, l, 0, {}}, *const outer = one->current;
    one->current = &now;
    LRESULT result;
    try {
        result = one->WindowProc(message, w, l);
    } catch (CException *what) {
        result = app() ? app()->ProcessWndProcException(what, &now) : 0;
        what->Delete();
    }
    if (message != WM_NCDESTROY) return one->current = outer, result;
    return one->leave(), one->PostNcDestroy(), result; // it may be gone now
}
LRESULT CWnd::WindowProc(UINT message, UINT w, LPARAM l)
{
    LRESULT result = 0;
    return OnWndMsg(message, w, l, &result) ? result : DefWindowProcA(message, w, l);
}
LRESULT CWnd::DefWindowProcA(UINT message, UINT w, LPARAM l)
{
    const WNDPROC old = before ? before : *GetSuperWndProcAddr();
    return old ? CallWindowProcA(old, m_hWnd, message, w, l) : ::DefWindowProcA(m_hWnd, message, w, l);
}
WNDPROC *CWnd::GetSuperWndProcAddr() { return &before; }
LRESULT CWnd::Default() { return current ? DefWindowProcA(current->message, current->wParam, current->lParam) : 0; }
void CWnd::OnDestroy() { Default(); }
void CWnd::OnSetFocus(CWnd *) { Default(); }
void CWnd::OnFinalRelease() { m_hWnd ? void(DestroyWindow()) : PostNcDestroy(); }
void CWnd::PreSubclassWindow() {}
void CWnd::PostNcDestroy()
{
    if (app() && app()->m_pMainWnd == this) app()->m_pMainWnd = nullptr, PostQuitMessage(0); // without its main window a program ends
}
const AFX_MSGMAP *CWnd::GetThisMessageMap()
{
    static const AFX_MSGMAP map = {target_map, no_entries};
    return &map;
}
const AFX_MSGMAP *CWnd::GetMessageMap() const { return GetThisMessageMap(); }
const AFX_INTERFACEMAP *CWnd::GetInterfaceMap() const { return nullptr; }

BOOL AfxRegisterClass(tagWNDCLASSA *kind)
{
    tagWNDCLASSA there;
    return GetClassInfoA(kind->hInstance, kind->lpszClassName, &there) || RegisterClassA(kind);
}
BOOL CWnd::PreCreateWindow(tagCREATESTRUCTA &wish)
{
    if (wish.lpszClass) return 1;
    tagWNDCLASSA kind = {8, ::DefWindowProcA, 0, 0, AfxGetModuleState()->m_hCurrentInstanceHandle, nullptr, LoadCursorA(nullptr, reinterpret_cast<const char *>(32512)), nullptr, nullptr, "MfcWindow71"};
    return wish.lpszClass = kind.lpszClassName, AfxRegisterClass(&kind);
}
BOOL CWnd::CreateEx(DWORD more, const char *kind, const char *title, DWORD style, int x, int y, int width, int height, HWND parent, HMENU menu, void *given)
{
    tagCREATESTRUCTA wish = {given, AfxGetModuleState()->m_hCurrentInstanceHandle, menu, parent, height, width, y, x, static_cast<long>(style), title, kind, more};
    if (!PreCreateWindow(wish)) return PostNcDestroy(), 0;
    catch_next();
    const HWND made = CreateWindowExA(wish.dwExStyle, wish.lpszClass, wish.lpszName, static_cast<DWORD>(wish.style), wish.x, wish.y, wish.cx, wish.cy, wish.hwndParent, wish.hMenu, wish.hInstance, wish.lpCreateParams);
    const bool never_seen = coming == this;
    caught();
    if (!made && never_seen) PostNcDestroy();
    return made != nullptr;
}
BOOL CWnd::CreateEx(DWORD more, const char *kind, const char *title, DWORD style, const tagRECT &place, CWnd *parent, UINT id, void *given)
{
    return CreateEx(more, kind, title, style, place.left, place.top, place.right - place.left, place.bottom - place.top, parent ? parent->m_hWnd : nullptr, reinterpret_cast<HMENU>(id), given);
}
BOOL CWnd::Create(const char *kind, const char *title, DWORD style, const tagRECT &place, CWnd *parent, UINT id, CCreateContext *context)
{
    return CreateEx(0, kind, title, style | 0x40000000, place, parent, id, context);
}
BOOL CWnd::DestroyWindow()
{
    if (!m_hWnd) return 0;
    const HWND window = m_hWnd;
    const BOOL gone = windows::DestroyWindow(window);
    if (known(window) == this) leave(); // it was not one of the kit's that tells its end
    return gone;
}
void CWnd::CalcWindowRect(tagRECT *place, UINT)
{
    AdjustWindowRectEx(place, static_cast<DWORD>(GetWindowLongA(m_hWnd, -16)), 0, static_cast<DWORD>(GetWindowLongA(m_hWnd, -20)));
}
int CWnd::OnToolHitTest(CPoint, tagTOOLINFOA *) const { return -1; }
CScrollBar *CWnd::GetScrollBarCtrl(int) const { return nullptr; }
void CWnd::WinHelpA(DWORD, UINT) {}
void CWnd::HtmlHelpA(DWORD, UINT) {}
void CWnd::WinHelpInternal(DWORD, UINT) {}
BOOL CWnd::ContinueModal() { return modal; }
void CWnd::EndModalLoop(int with)
{
    result = with;
    if (modal) modal = 0, PostMessageA(m_hWnd, 0, 0, 0);
}
int CWnd::modal_loop()
{
    for (modal = 1; ContinueModal();) {
        tagMSG next;
        if (!PeekMessageA(&next, nullptr, 0, 0, 0)) {
            const HWND parent = GetParent(m_hWnd);
            if (parent) windows::SendMessageA(parent, WM_IDLE, 0, reinterpret_cast<LPARAM>(m_hWnd)); // the window behind may go on meanwhile
        }
        if (!(app() ? app()->PumpMessage() : 0)) return PostQuitMessage(0), modal = 0, -1;
    }
    return result;
}
BOOL CWnd::PreTranslateMessage(tagMSG *) { return 0; }
BOOL CWnd::OnAmbientProperty(COleControlSite *, long, tagVARIANT *) { return 0; }
BOOL CWnd::CheckAutoCenter() { return 1; }
BOOL CWnd::IsFrameWnd() const { return 0; }
BOOL CWnd::CreateControlContainer(COleControlContainer **) { return 0; }
BOOL CWnd::CreateControlSite(COleControlContainer *, COleControlSite **, UINT, const _GUID &) { return 0; }
BOOL CWnd::SetOccDialogInfo(_AFX_OCC_DIALOG_INFO *) { return 0; }

// Help for readers of the screen is the kit's own matter: a program that asks its window is told that there is nothing to add.
#define KIT_SILENT(...) __VA_ARGS__ { return static_cast<HRESULT>(0x80020003); } // DISP_E_MEMBERNOTFOUND
KIT_SILENT(HRESULT CWnd::EnsureStdObj())
KIT_SILENT(HRESULT CWnd::get_accParent(IDispatch **))
KIT_SILENT(HRESULT CWnd::get_accChildCount(long *))
KIT_SILENT(HRESULT CWnd::get_accChild(tagVARIANT, IDispatch **))
KIT_SILENT(HRESULT CWnd::get_accName(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::get_accValue(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::get_accDescription(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::get_accRole(tagVARIANT, tagVARIANT *))
KIT_SILENT(HRESULT CWnd::get_accState(tagVARIANT, tagVARIANT *))
KIT_SILENT(HRESULT CWnd::get_accHelp(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::get_accHelpTopic(__wchar_t **, tagVARIANT, long *))
KIT_SILENT(HRESULT CWnd::get_accKeyboardShortcut(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::get_accFocus(tagVARIANT *))
KIT_SILENT(HRESULT CWnd::get_accSelection(tagVARIANT *))
KIT_SILENT(HRESULT CWnd::get_accDefaultAction(tagVARIANT, __wchar_t **))
KIT_SILENT(HRESULT CWnd::accSelect(long, tagVARIANT))
KIT_SILENT(HRESULT CWnd::accLocation(long *, long *, long *, long *, tagVARIANT))
KIT_SILENT(HRESULT CWnd::accNavigate(long, tagVARIANT, tagVARIANT *))
KIT_SILENT(HRESULT CWnd::accHitTest(long, long, tagVARIANT *))
KIT_SILENT(HRESULT CWnd::accDoDefaultAction(tagVARIANT))
KIT_SILENT(HRESULT CWnd::put_accName(tagVARIANT, __wchar_t *))
KIT_SILENT(HRESULT CWnd::put_accValue(tagVARIANT, __wchar_t *))
KIT_SILENT(HRESULT CWnd::SetProxy(IAccessibleProxy *))
KIT_SILENT(HRESULT CWnd::CreateAccessibleProxy(UINT, LPARAM, LRESULT *))

BOOL CWnd::EnableWindow(BOOL on) { return windows::EnableWindow(m_hWnd, on); }
BOOL CWnd::IsWindowEnabled() const { return windows::IsWindowEnabled(m_hWnd); }
CWnd *CWnd::GetDlgItem(int id) const { return any(windows::GetDlgItem(m_hWnd, id)); }
BOOL CWnd::SetWindowPos(const CWnd *after, int x, int y, int width, int height, UINT flags) { return windows::SetWindowPos(m_hWnd, after ? after->m_hWnd : nullptr, x, y, width, height, flags); }
void CWnd::SetWindowTextA(const char *text) { windows::SetWindowTextA(m_hWnd, text); }
BOOL CWnd::ShowWindow(int how) { return windows::ShowWindow(m_hWnd, how); }
BOOL CWnd::UpdateData(BOOL save)
{
    CDataExchange exchange = {save, this, nullptr, 0};
    return DoDataExchange(&exchange), 1;
}
void DDX_Control(CDataExchange *exchange, int id, CWnd &control)
{
    if (!control.m_hWnd) control.take(windows::GetDlgItem(exchange->m_pDlgWnd->m_hWnd, id));
}
void DDX_Text(CDataExchange *exchange, int id, CString &text)
{
    const HWND control = exchange->m_hWndLastControl = windows::GetDlgItem(exchange->m_pDlgWnd->m_hWnd, id);
    exchange->m_bEditLastControl = 1;
    if (!exchange->m_bSaveAndValidate) return void(windows::SetWindowTextA(control, text));
    const int length = GetWindowTextLengthA(control);
    GetWindowTextA(control, text.GetBufferSetLength(length), length + 1), text.ReleaseBuffer();
}

// -- Dialogs ----------------------------------------------------------------------------------------------------------------------------------------------
CDialog::CDialog(UINT id, CWnd *parent) : template_name(reinterpret_cast<const char *>(id & 0xffff)), parent_(parent), owner(), centred(), rest_() {}
CDialog::~CDialog() {}
const AFX_MSGMAP *CDialog::GetThisMessageMap()
{
    static const AFX_MSGMAP_ENTRY entries[] = {{WM_COMMAND, 0, 1, 1, 0x35, static_cast<Any>(&CDialog::OnOK)}, {WM_COMMAND, 0, 2, 2, 0x35, static_cast<Any>(&CDialog::OnCancel)}, {}};
    static const AFX_MSGMAP map = {CWnd::GetThisMessageMap, entries};
    return &map;
}
int CDialog::dialog_procedure(HWND window, UINT message, UINT, LPARAM)
{
    if (message != WM_INITDIALOG) return 0;
    CDialog *const dialog = static_cast<CDialog *>(known(window));
    if (!dialog) return 1;
    dialog->PreInitDialog();
    const BOOL focus = dialog->OnInitDialog();
    tagRECT place, outer = {0, 0, GetSystemMetrics(0), GetSystemMetrics(1)};
    if (dialog->m_hWnd && dialog->centred && dialog->CheckAutoCenter() && GetWindowRect(window, &place)) {
        if (dialog->owner && dialog->owner->m_hWnd) GetWindowRect(dialog->owner->m_hWnd, &outer);
        windows::SetWindowPos(window, nullptr, (outer.left + outer.right - place.right + place.left) / 2, (outer.top + outer.bottom - place.bottom + place.top) / 2, 0, 0, 0x15);
    }
    return focus;
}
BOOL CDialog::build(const DLGTEMPLATE *what, CWnd *parent)
{
    if (!what) return 0;
    const bool newer = (what->style & 0xffff0000) == 0xffff0000; // DLGTEMPLATEEX: 1, 0xffff, help id, extended style, style, number, x, y
    const short *const at = newer ? reinterpret_cast<const short *>(what) + 9 : &what->x;
    const DWORD style = newer ? *reinterpret_cast<const DWORD *>(reinterpret_cast<const char *>(what) + 12) : what->style;
    centred = !(style & 0x40000000) && !at[0] && !at[1]; // the place 0, 0 stands for "in the middle"
    owner = parent ? parent : app() ? app()->GetMainWnd() : nullptr;
    catch_next();
    const HWND made = CreateDialogIndirectParamA(AfxGetModuleState()->m_hCurrentInstanceHandle, what, owner ? owner->m_hWnd : nullptr, dialog_procedure, 0);
    caught();
    return made != nullptr;
}
static const DLGTEMPLATE *from_resources(const char *name)
{
    const HINSTANCE program = AfxFindResourceHandle(name, reinterpret_cast<const char *>(5));
    void *const found = FindResourceA(program, name, reinterpret_cast<const char *>(5));
    return found ? static_cast<const DLGTEMPLATE *>(LockResource(LoadResource(program, found))) : nullptr;
}
BOOL CDialog::Create(const char *name, CWnd *parent)
{
    template_name = name;
    return build(from_resources(name), parent);
}
BOOL CDialog::CreateIndirect(const DLGTEMPLATE *what, CWnd *parent, void *) { return build(what, parent); }
BOOL CDialog::CreateIndirect(void *what, CWnd *parent) { return build(static_cast<const DLGTEMPLATE *>(LockResource(what)), parent); }
int CDialog::DoModal()
{
    CWnd *const behind = parent_ ? parent_ : app() ? app()->GetMainWnd() : nullptr;
    const HWND window = behind ? behind->m_hWnd : nullptr;
    const bool was_on = window && windows::IsWindowEnabled(window);
    if (was_on) windows::EnableWindow(window, 0);
    int answer = -1;
    modal = 1, result = -1;
    if (build(from_resources(template_name), behind)) {
        if (modal) windows::ShowWindow(m_hWnd, 5), answer = modal_loop();
        else answer = result; // it was ended while it began
        windows::SetWindowPos(m_hWnd, nullptr, 0, 0, 0, 0, 0x97); // hidden
    }
    modal = 0;
    if (was_on) windows::EnableWindow(window, 1), SetActiveWindow(window);
    return DestroyWindow(), answer;
}
BOOL CDialog::OnInitDialog() { return UpdateData(0), 1; }
void CDialog::OnSetFont(CFont *) {}
void CDialog::PreInitDialog() {}
void CDialog::OnOK() { if (UpdateData(1)) end(1); }
void CDialog::OnCancel() { end(2); }
void CDialog::end(int with) { modal ? EndModalLoop(with) : void(windows::ShowWindow(m_hWnd, 0)); }
BOOL CDialog::SetOccDialogInfo(_AFX_OCC_DIALOG_INFO *) { return 1; }
BOOL CDialog::CheckAutoCenter() { return 1; }
BOOL CDialog::OnCmdMsg(UINT id, int code, void *extra, AFX_CMDHANDLERINFO *info)
{
    if (CWnd::OnCmdMsg(id, code, extra, info)) return 1;
    if (code || id >= 0xf000) return 0; // news of a control, and the system's own, are not for others
    return (owner && owner != this && owner->OnCmdMsg(id, code, extra, info)) || (app() && app()->OnCmdMsg(id, code, extra, info));
}
BOOL CDialog::PreTranslateMessage(tagMSG *one)
{
    return (one->message >= 0x100 && one->message <= 0x109) || (one->message >= 0x200 && one->message <= 0x20a) ? IsDialogMessageA(m_hWnd, one) : 0;
}

// -- Controls ---------------------------------------------------------------------------------------------------------------------------------------------
CStatic::~CStatic() {}
CButton::~CButton() {}
CComboBox::~CComboBox() {}
BOOL CStatic::Create(const char *text, DWORD style, const tagRECT &place, CWnd *parent, UINT id) { return CWnd::Create("STATIC", text, style, place, parent, id); }
BOOL CButton::Create(const char *text, DWORD style, const tagRECT &place, CWnd *parent, UINT id) { return CWnd::Create("BUTTON", text, style, place, parent, id); }
BOOL CComboBox::Create(DWORD style, const tagRECT &place, CWnd *parent, UINT id) { return CWnd::Create("COMBOBOX", nullptr, style, place, parent, id); }
void CStatic::DrawItem(tagDRAWITEMSTRUCT *) {}
void CButton::DrawItem(tagDRAWITEMSTRUCT *) {}
void CComboBox::DrawItem(tagDRAWITEMSTRUCT *) {}
void CComboBox::MeasureItem(tagMEASUREITEMSTRUCT *) {}
int CComboBox::CompareItem(tagCOMPAREITEMSTRUCT *) { return 0; }
void CComboBox::DeleteItem(tagDELETEITEMSTRUCT *) {}
BOOL CStatic::OnChildNotify(UINT message, UINT w, LPARAM l, LRESULT *result)
{
    return message == WM_DRAWITEM ? DrawItem(reinterpret_cast<tagDRAWITEMSTRUCT *>(l)), 1 : CWnd::OnChildNotify(message, w, l, result);
}
BOOL CButton::OnChildNotify(UINT message, UINT w, LPARAM l, LRESULT *result)
{
    return message == WM_DRAWITEM ? DrawItem(reinterpret_cast<tagDRAWITEMSTRUCT *>(l)), 1 : CWnd::OnChildNotify(message, w, l, result);
}
BOOL CComboBox::OnChildNotify(UINT message, UINT w, LPARAM l, LRESULT *result)
{
    switch (message) {
    case WM_DRAWITEM: return DrawItem(reinterpret_cast<tagDRAWITEMSTRUCT *>(l)), 1;
    case WM_MEASUREITEM: return MeasureItem(reinterpret_cast<tagMEASUREITEMSTRUCT *>(l)), 1;
    case WM_COMPAREITEM: return *result = CompareItem(reinterpret_cast<tagCOMPAREITEMSTRUCT *>(l)), 1;
    case WM_DELETEITEM: return DeleteItem(reinterpret_cast<tagDELETEITEMSTRUCT *>(l)), 1;
    default: return CWnd::OnChildNotify(message, w, l, result);
    }
}
CToolTipCtrl::CToolTipCtrl() : rest() {}
CToolTipCtrl::~CToolTipCtrl() {}
BOOL CToolTipCtrl::Create(CWnd *parent, DWORD style)
{
    const int anywhere = static_cast<int>(0x80000000);
    return CreateEx(0, "tooltips_class32", nullptr, 0x80000000 | style, anywhere, anywhere, anywhere, anywhere, parent->m_hWnd, nullptr, nullptr);
}
BOOL CToolTipCtrl::AddTool(CWnd *tool, const char *text, const tagRECT *place, UINT id)
{
    tagTOOLINFOA one = {sizeof one, 0x10, tool->m_hWnd, id, {}, AfxGetModuleState()->m_hCurrentInstanceHandle, text, 0}; // TTF_SUBCLASS
    if (place) one.rect = *place;
    else one.uFlags |= 1, one.hwnd = GetParent(tool->m_hWnd), one.uId = reinterpret_cast<UINT>(tool->m_hWnd); // all of the control: TTF_IDISHWND
    return windows::SendMessageA(m_hWnd, 0x404, 0, reinterpret_cast<LPARAM>(&one)) != 0;
}
