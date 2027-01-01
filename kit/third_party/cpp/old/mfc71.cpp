// MFC 7.1 for games, first part: text, objects, exceptions, threads and the application. mfc71.h says what it was written from.
#include "mfc71.h"

void *__cdecl operator new(size_t size)
{
    void *const block = malloc(size ? size : 1);
    if (!block) FatalAppExitA(0, "There is not enough memory.");
    return block;
}
void *__cdecl operator new[](size_t size) { return operator new(size); }
void __cdecl operator delete[](void *block) noexcept { free(block); }
void __cdecl operator delete[](void *block, size_t) noexcept { free(block); }
char *copied(const char *text)
{
    const size_t size = strlen(text) + 1;
    return static_cast<char *>(memcpy(operator new(size), text, size));
}
void AfxAbort() { exit(3); }
void not_there(const char *what)
{
    FatalAppExitA(0, what);
    for (;;) exit(3);
}

// -- Text --------------------------------------------------------------------------------------------------------------------------------------
namespace {
struct Manager : ATL::IAtlStringMgr { // the text of no letters is one for all, and never let go
    ATL::CStringData *__thiscall Allocate(int length, int size) override
    {
        ATL::CStringData *const made = static_cast<ATL::CStringData *>(malloc(sizeof(ATL::CStringData) + static_cast<size_t>(length + 1) * static_cast<size_t>(size)));
        if (made) *made = {this, 0, length, 1};
        return made;
    }
    void __thiscall Free(ATL::CStringData *data) override { if (data != &empty.data) free(data); }
    ATL::CStringData *__thiscall Reallocate(ATL::CStringData *data, int length, int size) override
    {
        ATL::CStringData *const made = Allocate(length, size);
        if (!made) return nullptr;
        const int kept = data->nDataLength < length ? data->nDataLength : length;
        memcpy(made + 1, data + 1, static_cast<size_t>(kept + 1) * static_cast<size_t>(size));
        made->nDataLength = kept;
        return free(data), made;
    }
    ATL::CStringData *__thiscall GetNilString() override { return &empty.data; }
    ATL::IAtlStringMgr *__thiscall Clone() override { return this; }
    struct { ATL::CStringData data; long long no_letters; } empty;
};
}
static Manager &manager()
{
    static Manager one; // made when it is first asked for: a program's own texts may be made before this library's objects
    if (!one.empty.data.pStringMgr) one.empty.data = {&one, 0, 0, 0x40000000}; // programs count here too, in their own code
    return one;
}
namespace ATL {
#define KIT_TEXT(type) template <typename Letter, bool InDll> type CSimpleStringT<Letter, InDll>
KIT_TEXT()::operator const Letter *() const { return text; }
KIT_TEXT(int)::GetLength() const { return data()->nDataLength; }
KIT_TEXT(bool)::IsEmpty() const { return !data()->nDataLength; }
KIT_TEXT(IAtlStringMgr *)::GetManager() const { return data()->pStringMgr->Clone(); }
KIT_TEXT(int)::StringLength(const Letter *of) { return of ? static_cast<int>(strlen(of)) : 0; }
KIT_TEXT(void)::let_go()
{
    CStringData *const old = data();
    if (old != old->pStringMgr->GetNilString() && _InterlockedDecrement(&old->nRefs) <= 0) old->pStringMgr->Free(old);
}
KIT_TEXT(Letter *)::GetBuffer(int least) // of its own, with room for so many letters, and what it says already
{
    CStringData *const old = data();
    if (least < old->nDataLength) least = old->nDataLength;
    if (old->nRefs > 1 || least > old->nAllocLength) {
        CStringData *const made = old->pStringMgr->Allocate(least, sizeof(Letter));
        if (!made) not_there("There is not enough memory for a text.");
        memcpy(made + 1, text, static_cast<size_t>(old->nDataLength + 1) * sizeof(Letter)), made->nDataLength = old->nDataLength;
        let_go(), text = reinterpret_cast<Letter *>(made + 1);
    }
    return text;
}
KIT_TEXT(void)::ReleaseBuffer(int length)
{
    if (length < 0) for (length = 0; length < data()->nAllocLength && text[length];) ++length;
    data()->nDataLength = length;
    if (data()->nAllocLength) text[length] = 0;
}
KIT_TEXT(Letter *)::GetBufferSetLength(int length) { return GetBuffer(length), ReleaseBuffer(length), text; }
KIT_TEXT(void)::fill(const Letter *from, int length)
{
    if (!length) {
        CStringData *const none = data()->pStringMgr->GetNilString();
        let_go(), text = reinterpret_cast<Letter *>(none + 1);
        return;
    }
    CStringData *const made = data()->pStringMgr->Allocate(length, sizeof(Letter)); // `from` may be a part of this very text
    if (!made) not_there("There is not enough memory for a text.");
    Letter *const to = reinterpret_cast<Letter *>(made + 1);
    memcpy(to, from, static_cast<size_t>(length) * sizeof(Letter)), to[length] = 0, made->nDataLength = length;
    let_go(), text = to;
}
KIT_TEXT(void)::Concatenate(CSimpleStringT &to, const Letter *a, int a_length, const Letter *b, int b_length)
{
    Letter *const at = to.GetBuffer(a_length + b_length);
    memcpy(at, a, static_cast<size_t>(a_length) * sizeof(Letter)), memcpy(at + a_length, b, static_cast<size_t>(b_length) * sizeof(Letter));
    to.ReleaseBuffer(a_length + b_length);
}
#define KIT_STRING(type) template <typename Letter, class Traits> type CStringT<Letter, Traits>
KIT_STRING()::CStringT() { this->text = reinterpret_cast<Letter *>(manager().GetNilString() + 1); }
KIT_STRING()::CStringT(IAtlStringMgr *of) { this->text = reinterpret_cast<Letter *>((of ? of : &manager())->GetNilString() + 1); }
KIT_STRING()::CStringT(const CStringT &other) : CStringT() { *this = other; }
KIT_STRING()::CStringT(const Letter *from) : CStringT()
{
    if (reinterpret_cast<size_t>(from) >= 0x10000) {
        this->fill(from, this->StringLength(from));
        return;
    }
    Letter found[256]; // a small number is that of a text in the program's resources
    if (from) this->fill(found, LoadStringA(AfxFindResourceHandle(nullptr, nullptr), reinterpret_cast<size_t>(from), found, sizeof found));
}
KIT_STRING()::~CStringT() { this->let_go(); }
template <typename Letter, class Traits> CStringT<Letter, Traits> &CStringT<Letter, Traits>::operator=(const CStringT &other)
{
    CStringData *const theirs = other.data();
    if (theirs == this->data()) return *this;
    if (theirs->nRefs > 0) { // both have the same text until one changes it
        if (theirs != theirs->pStringMgr->GetNilString()) _InterlockedIncrement(&theirs->nRefs);
        this->let_go(), this->text = other.text;
    } else this->fill(other.text, theirs->nDataLength);
    return *this;
}
template <typename Letter, class Traits> CStringT<Letter, Traits> &CStringT<Letter, Traits>::operator=(const Letter *from) { return this->fill(from, this->StringLength(from)), *this; }
template <typename Letter, class Traits> CStringT<Letter, Traits> &CStringT<Letter, Traits>::operator+=(Letter more)
{
    const int length = this->GetLength();
    this->GetBuffer(length < 8 ? 16 : length + 1 > this->data()->nAllocLength ? 2 * length : length + 1)[length] = more;
    return this->ReleaseBuffer(length + 1), *this;
}
template class CSimpleStringT<char, true>;
template class CStringT<char, StrTraitMFC_DLL<char, ChTraitsCRT<char>>>;
}

// -- Objects and exceptions ----------------------------------------------------------------------------------------------------------------------
static CRuntimeClass object_class = {"CObject", sizeof(CObject), 0xffff};
#define KIT_CLASS(name, of) static CRuntimeClass name##_class = {#name, sizeof(name), 0xffff, nullptr, []() -> CRuntimeClass * { return &of##_class; }}
#define CObject_class object_class
KIT_CLASS(CException, CObject);
CRuntimeClass *CObject::GetRuntimeClass() const { return &object_class; }
BOOL CObject::IsKindOf(const CRuntimeClass *wanted) const
{
    for (const CRuntimeClass *one = GetRuntimeClass(); one; one = one->m_pfnGetBaseClass ? one->m_pfnGetBaseClass() : nullptr) if (one == wanted) return 1;
    return 0;
}
CException::CException() : heap_(1) {}
CException::CException(BOOL heap) : heap_(heap) {}
CRuntimeClass *CException::GetThisClass() { return &CException_class; }
void CException::Delete() { if (heap_) delete this; }
int CException::ReportError(UINT type, UINT id)
{
    char text[512] = "";
    if (!GetErrorMessage(text, sizeof text, nullptr)) return AfxMessageBox(CString(reinterpret_cast<const char *>(id)).IsEmpty() ? "The program met an error." : CString(reinterpret_cast<const char *>(id)), type, 0);
    return AfxMessageBox(text, type, 0);
}
// No game at hand writes its objects into archives: they only hold on to the functions for it.
void AfxThrowArchiveException(int, const char *) { not_there("Homeport's mfc71.dll has no archives (CArchive)."); }
void CArchive::FillBuffer(UINT) { AfxThrowArchiveException(0, nullptr); }
void CArchive::Flush() { AfxThrowArchiveException(0, nullptr); }
UINT CArchive::Read(void *, UINT) { return AfxThrowArchiveException(0, nullptr), 0; }
void CArchive::Write(const void *, UINT) { AfxThrowArchiveException(0, nullptr); }

// -- Threads -----------------------------------------------------------------------------------------------------------------------------------------
AFX_MODULE_STATE *AfxGetModuleState()
{
    static AFX_MODULE_STATE state;
    if (!state.m_hCurrentInstanceHandle) state.m_hCurrentInstanceHandle = state.m_hCurrentResourceHandle = GetModuleHandleA(nullptr);
    return &state;
}
HINSTANCE AfxFindResourceHandle(const char *, const char *) { return AfxGetModuleState()->m_hCurrentResourceHandle; }
CWinThread::CWinThread() : m_pMainWnd(), m_pActiveWnd(), m_bAutoDelete(1), m_hThread(), m_nThreadID(), message(), work(), given() {}
CWinThread::~CWinThread() { if (m_hThread) CloseHandle(m_hThread); }
static DWORD __stdcall begin(void *one)
{
    CWinThread *const thread = static_cast<CWinThread *>(one);
    const DWORD result = thread->work(thread->given);
    return thread->Delete(), result;
}
CWinThread *AfxBeginThread(UINT(__cdecl *work)(void *), void *given, int priority, UINT stack, DWORD flags, _SECURITY_ATTRIBUTES *security)
{
    CWinThread *const thread = new CWinThread;
    thread->work = work, thread->given = given;
    thread->m_hThread = CreateThread(security, stack, begin, thread, flags | 4, &thread->m_nThreadID); // suspended, until all is written down
    if (!thread->m_hThread) return delete thread, nullptr;
    SetThreadPriority(thread->m_hThread, priority);
    if (!(flags & 4)) ResumeThread(thread->m_hThread);
    return thread;
}
void CWinThread::Delete() { if (m_bAutoDelete) delete this; }
CWnd *CWinThread::GetMainWnd() { return m_pMainWnd ? m_pMainWnd : CWnd::any(GetActiveWindow()); } // before a program says which it is
int CWinThread::ExitInstance() { return static_cast<int>(message.wParam); }
BOOL CWinThread::OnIdle(LRESULT) { return 0; }
BOOL CWinThread::IsIdleMessage(tagMSG *) { return 1; }
BOOL CWinThread::ProcessMessageFilter(int, tagMSG *) { return 0; }
LRESULT CWinThread::ProcessWndProcException(CException *, const tagMSG *) { return 0; }
BOOL CWinThread::PreTranslateMessage(tagMSG *one) // the window it is for may take it first, and then each that it lies in
{
    for (HWND window = one->hwnd; window; window = GetParent(window)) {
        CWnd *const known = CWnd::known(window);
        if (known && known->PreTranslateMessage(one)) return 1;
        if (m_pMainWnd && window == m_pMainWnd->m_hWnd) break;
    }
    return 0;
}
BOOL CWinThread::PumpMessage()
{
    if (!GetMessageA(&message, nullptr, 0, 0)) return 0;
    if (!PreTranslateMessage(&message)) TranslateMessage(&message), DispatchMessageA(&message);
    return 1;
}
int CWinThread::Run()
{
    for (;;) {
        tagMSG next;
        for (long count = 0; !PeekMessageA(&next, nullptr, 0, 0, 0) && OnIdle(count);) ++count;
        if (!PumpMessage()) return ExitInstance();
    }
}

// -- The application -----------------------------------------------------------------------------------------------------------------------------
CWinApp::CWinApp(const char *name) : title(), company(), rest()
{
    if (name) title = copied(name);
    AfxGetModuleState()->m_pCurrentWinApp = this, m_hThread = GetCurrentThread(), m_nThreadID = GetCurrentThreadId(), m_bAutoDelete = 0;
}
CWinApp::~CWinApp()
{
    if (app() == this) AfxGetModuleState()->m_pCurrentWinApp = nullptr;
    delete[] title, delete[] company, m_hThread = nullptr;
}
int AfxWinMain(HINSTANCE, HINSTANCE, char *, int)
{
    CWinApp *const one = app();
    if (!one) return -1;
    if (!one->name()) one->InitApplication();
    if (one->InitInstance()) return one->Run();
    if (one->m_pMainWnd) one->m_pMainWnd->DestroyWindow();
    return one->ExitInstance();
}
// Its name is the text 0xe000 of its resources, or that of its file.
BOOL CWinApp::InitApplication()
{
    char found[260];
    if (!title) {
        if (!LoadStringA(AfxFindResourceHandle(nullptr, nullptr), 0xe000, found, sizeof found)) {
            found[GetModuleFileNameA(nullptr, found, sizeof found - 1)] = 0;
            char *name = found;
            for (char *p = found; *p; ++p) if (*p == '\\' || *p == '/') name = p + 1;
            for (char *p = name; *p; ++p) if (*p == '.') *p = 0;
            title = copied(name);
        } else title = copied(found);
    }
    return 1;
}
int CWinApp::Run() { return m_pMainWnd ? CWinThread::Run() : (PostQuitMessage(0), CWinThread::Run()); }
int CWinApp::ExitInstance() { return CWinThread::ExitInstance(); }
BOOL CWinApp::OnIdle(LRESULT count) { return CWinThread::OnIdle(count); }
LRESULT CWinApp::ProcessWndProcException(CException *what, const tagMSG *during)
{
    what->ReportError(0x10);
    return during->message == 1 ? -1 : 0; // a window whose making failed is none
}
BOOL CWinApp::Register() { return 1; }
BOOL CWinApp::Unregister() { return 1; }
CDocument *CWinApp::OpenDocumentFile(const char *) { return nullptr; }
void CWinApp::AddToRecentFileList(const char *) {}
BOOL CWinApp::SaveAllModified() { return 1; }
void CWinApp::DoWaitCursor(int) {}
BOOL CWinApp::OnDDECommand(char *) { return 0; }
void CWinApp::WinHelpA(DWORD, UINT) {}
void CWinApp::HtmlHelpA(DWORD, UINT) {}
void CWinApp::WinHelpInternal(DWORD, UINT) {}
void CWinApp::OnHelp() {}
HINSTANCE CWinApp::LoadAppLangResourceDLL() { return nullptr; }
BOOL CWinApp::LoadSysPolicies() { return 1; }
int CWinApp::DoMessageBox(const char *text, UINT type, UINT)
{
    if (!(type & 0xf0)) type |= (type & 0xf) < 2 ? 0x30 : (type & 0xf) < 5 ? 0x20 : 0; // "!" for news, "?" for a question
    return MessageBoxA(GetActiveWindow(), text, title ? title : "", type);
}
int AfxMessageBox(const char *text, UINT type, UINT help)
{
    return app() ? app()->DoMessageBox(text, type, help) : MessageBoxA(nullptr, text, "", type);
}
static const AFX_MSGMAP_ENTRY no_entries[] = {{}};
const AFX_MSGMAP *CWinApp::GetThisMessageMap()
{
    static const AFX_MSGMAP map = {nullptr, no_entries};
    return &map;
}

// The words of the command line behind the program's name; "..." holds one together.
void CWinApp::ParseCommandLine(CCommandLineInfo &into)
{
    char *const line = copied(GetCommandLineA()), *from = line;
    char *word = nullptr;
    for (bool first = true;; first = false) {
        while (*from == ' ' || *from == '\t') ++from;
        const bool more = *from != 0;
        if (word) {
            const bool flag = *word == '-' || *word == '/';
            into.ParseParam(word + flag, flag, !more);
        }
        if (!more) break;
        char *to = from, *const begins = from;
        bool quoted = false;
        for (; *from && (quoted || (*from != ' ' && *from != '\t')); ++from) *from == '"' ? void(quoted = !quoted) : void(*to++ = *from);
        if (*from) ++from;
        *to = 0;
        if (!first) word = begins;
    }
    delete[] line;
}
CCommandLineInfo::CCommandLineInfo() : m_bShowSplash(1), m_bRunEmbedded(0), m_bRunAutomated(0), m_nShellCommand(0) {} // FileNew
CCommandLineInfo::~CCommandLineInfo() {}
void CCommandLineInfo::ParseParam(const char *text, BOOL flag, BOOL)
{
    if (!flag && m_strFileName.IsEmpty()) m_strFileName = text, m_nShellCommand = 1; // FileOpen
}

// Settings: in the registry below Software\<company>\<program>\<section>, or in an .ini file before a company is named.
void CWinApp::SetRegistryKey(const char *name)
{
    InitApplication();
    delete[] company, company = copied(name);
}
void *CWinApp::section_key(const char *section, bool write) const
{
    void *key = reinterpret_cast<void *>(0x80000001), *inner; // HKEY_CURRENT_USER
    const char *const names[] = {"Software", company, title, section};
    for (const char *const &name : names) {
        const bool found = name && !(write ? RegCreateKeyExA(key, name, 0, nullptr, 0, 0x2001f, nullptr, &inner, nullptr) : RegOpenKeyExA(key, name, 0, 0x20019, &inner));
        if (&name != names) RegCloseKey(key);
        if (!found) return nullptr;
        key = inner;
    }
    return key;
}
static CString ini_file(const char *title)
{
    CString name(title ? title : "program");
    for (const char *more = ".ini"; *more; ++more) name += *more;
    return name;
}
UINT CWinApp::GetProfileIntA(const char *section, const char *name, int otherwise)
{
    if (!company) return GetPrivateProfileIntA(section, name, otherwise, ini_file(title));
    DWORD value = static_cast<DWORD>(otherwise), type = 0, size = sizeof value, found = 0;
    if (void *const key = section_key(section, false)) {
        if (!RegQueryValueExA(key, name, nullptr, &type, &found, &size) && type == 4) value = found;
        RegCloseKey(key);
    }
    return value;
}
CString CWinApp::GetProfileStringA(const char *section, const char *name, const char *otherwise)
{
    CString value(otherwise);
    if (!company) {
        CString found;
        return GetPrivateProfileStringA(section, name, otherwise ? otherwise : "", found.GetBuffer(4095), 4096, ini_file(title)), found.ReleaseBuffer(), found;
    }
    if (void *const key = section_key(section, false)) {
        DWORD type = 0, size = 0;
        if (!RegQueryValueExA(key, name, nullptr, &type, nullptr, &size) && type == 1) {
            char *const into = value.GetBufferSetLength(static_cast<int>(size));
            if (RegQueryValueExA(key, name, nullptr, &type, into, &size)) size = 0;
            into[size] = 0, value.ReleaseBuffer();
        }
        RegCloseKey(key);
    }
    return value;
}
BOOL CWinApp::WriteProfileInt(const char *section, const char *name, int value)
{
    if (!company) {
        char text[12] = {}, *at = text + 11;
        unsigned left = value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);
        do *--at = static_cast<char>('0' + left % 10); while (left /= 10);
        if (value < 0) *--at = '-';
        return WritePrivateProfileStringA(section, name, at, ini_file(title));
    }
    void *const key = section_key(section, true);
    const bool good = key && !RegSetValueExA(key, name, 0, 4, &value, sizeof value);
    if (key) RegCloseKey(key);
    return good;
}
BOOL CWinApp::WriteProfileStringA(const char *section, const char *name, const char *value)
{
    if (!company) return WritePrivateProfileStringA(section, name, value, ini_file(title));
    void *const key = section_key(section, true);
    if (!key) return 0;
    const bool good = name && !(value ? RegSetValueExA(key, name, 0, 1, value, strlen(value) + 1) : RegDeleteValueA(key, name));
    return RegCloseKey(key), good;
}
