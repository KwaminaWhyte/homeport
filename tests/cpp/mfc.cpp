// A program of Visual C++ 2003 built on MFC: an application, a window with a message table, dialogs from its resources, settings and a thread.
// It asks mfc71.dll for everything by number, as such programs do. Places inside an object stand here as numbers, as they were read in WinMerge.
#include "../../kit/third_party/cpp/old/mfc71.h"
extern "C" {
__declspec(dllimport) size_t __cdecl fwrite(const void *, size_t, size_t, void *);
__declspec(dllimport) char *__cdecl __p__iob();
__declspec(dllimport) int __cdecl memcmp(const void *, const void *, size_t);
__declspec(dllimport) DWORD __stdcall WaitForSingleObject(void *, DWORD);
}
static int failed;
static void print(const char *text) { fwrite(text, 1, strlen(text), __p__iob() + 32); }
static void say(const char *what, bool right) { print(right ? "ok      " : "FAILED  "), print(what), print("\n"), failed += !right; }
static bool same(const char *a, const char *b) { return strlen(a) == strlen(b) && !memcmp(a, b, strlen(a)); }
template <typename Kind> static Kind at(const void *object, int place) { return *reinterpret_cast<const Kind *>(static_cast<const char *>(object) + place); }
typedef void (CCmdTarget::*Any)();
#define HANDLER(function) reinterpret_cast<Any>(static_cast<void (CCmdTarget::*)()>(reinterpret_cast<void (CCmdTarget::*)()>(&function)))

static void texts()
{
    CString none, a("abc"), b(a), from_resources(reinterpret_cast<const char *>(7));
    say("an empty text", none.IsEmpty() && !none.GetLength() && same(none, ""));
    say("a copy shares its text", static_cast<const char *>(a) == static_cast<const char *>(b) && at<int>(static_cast<const char *>(a), -12) == 3 && at<int>(static_cast<const char *>(a), -4) == 2);
    b += 'd';
    say("and has its own once it changes", same(a, "abc") && same(b, "abcd") && at<int>(static_cast<const char *>(a), -4) == 1);
    for (int i = 0; i < 1000; ++i) b += 'x';
    say("it grows", b.GetLength() == 1004 && b[1003] == 'x' && !b[1004]);
    memcpy(a.GetBuffer(20), "from a buffer", 14), a.ReleaseBuffer();
    say("a buffer", a.GetLength() == 13 && same(a, "from a buffer"));
    a = static_cast<const char *>(a) + 5;
    say("a part of itself", same(a, "a buffer"));
    a = static_cast<const char *>(nullptr);
    say("nothing at all", a.IsEmpty() && same(from_resources, "A text of the resources"));
    for (int i = 0; i < 3; ++i) { CString other(none.GetManager()); other = none, none = other; }
    say("the manager", none.IsEmpty() && none.GetManager() == b.GetManager());
}

class Trouble : public CException {
public:
    Trouble(const char *what, int &gone) : text(what), ended(gone) {}
    ~Trouble() override { ++ended; }
    BOOL GetErrorMessage(char *to, UINT, UINT *) override { return memcpy(to, text, strlen(text) + 1), 1; }
    const char *text;
    int &ended;
};
static int troubles_gone, heard[32], order;
enum Event { CREATED = 1, SIZED, TIMED, CLOSING, DESTROYED, PLAIN, RANGE, TOLD, BUTTON, CHOICE, TROUBLE, OFF, ON, BEHIND };

class Window : public CWnd {
public:
    int OnCreate(tagCREATESTRUCTA *wish) { return heard[CREATED] = same(wish->lpszName, "The title") && Default() == 0 ? ++order : -1, 0; }
    void OnSize(UINT, int width, int height) { heard[SIZED] = width > 0 && height > 0 ? width : -1; }
    void OnTimer(UINT id) { heard[TIMED] = static_cast<int>(id); }
    void OnClose() { heard[CLOSING] = ++order, Default(); }
    void OnDestroy() { CWnd::OnDestroy(), heard[DESTROYED] = ++order; }
    void OnPlain() { heard[PLAIN] = ++order; }
    void OnRange(UINT id) { heard[RANGE] = heard[RANGE] * 1000 + static_cast<int>(id); }
    BOOL OnTold(UINT id) { return heard[TOLD] = static_cast<int>(id), 1; }
    void OnTrouble() { throw new Trouble("as planned", troubles_gone); }
    void PostNcDestroy() override { CWnd::PostNcDestroy(), delete this; }
    void BeginModalState() override { ++heard[OFF], CWnd::BeginModalState(); }
    ~Window() override { heard[31] = ++order; }
protected:
    static const AFX_MSGMAP *__stdcall map();
    const AFX_MSGMAP *GetMessageMap() const override { return map(); }
};
const AFX_MSGMAP *Window::map()
{
    static const AFX_MSGMAP_ENTRY entries[] = {
        {1, 0, 0, 0, 0x0d, HANDLER(Window::OnCreate)}, {5, 0, 0, 0, 0x16, HANDLER(Window::OnSize)}, {0x113, 0, 0, 0, 0x11, HANDLER(Window::OnTimer)},
        {0x10, 0, 0, 0, 0x10, HANDLER(Window::OnClose)}, {2, 0, 0, 0, 0x10, HANDLER(Window::OnDestroy)}, {0x111, 0, 100, 100, 0x35, HANDLER(Window::OnPlain)},
        {0x111, 0, 200, 209, 0x37, HANDLER(Window::OnRange)}, {0x111, 0, 300, 300, 0x38, HANDLER(Window::OnTold)}, {0x111, 0, 400, 400, 0x35, HANDLER(Window::OnTrouble)}, {}};
    static const AFX_MSGMAP one = {CWnd::GetThisMessageMap, entries};
    return &one;
}

class Choice : public CComboBox {
    BOOL OnChildNotify(UINT message, UINT w, LPARAM l, LRESULT *result) override { return heard[CHOICE] |= message == 0x111 && w >> 16 == 1, CComboBox::OnChildNotify(message, w, l, result); }
};
class Dialog : public CDialog {
public:
    Dialog(CWnd *parent, UINT by) : CDialog(50, parent), name("before"), end_with(by) {}
    CString name;
    CButton button;
    Choice choice;
    CToolTipCtrl tips;
    UINT end_with;
    bool begun = false, tip = false, behind_off = false;
protected:
    void DoDataExchange(CDataExchange *exchange) override { DDX_Control(exchange, 10, button), DDX_Control(exchange, 11, choice), DDX_Text(exchange, 12, name); }
    BOOL OnInitDialog() override
    {
        CDialog::OnInitDialog();
        char now[32] = "";
        GetWindowTextA(GetDlgItem(12)->m_hWnd, now, sizeof now);
        begun = same(now, "before") && button.m_hWnd && GetDlgItem(10) == &button && at<HWND>(&choice, 0x20) == choice.m_hWnd && GetDlgItem(12)->IsWindowEnabled();
        behind_off = GetParent(m_hWnd) && !windows::IsWindowEnabled(GetParent(m_hWnd));
        tip = tips.Create(this) && tips.AddTool(&button, "What it does", nullptr, 0);
        windows::SetWindowTextA(GetDlgItem(12)->m_hWnd, "after");
        windows::SendMessageA(choice.m_hWnd, 0x143, 0, reinterpret_cast<LPARAM>("one"));
        PostMessageA(m_hWnd, 0x111, 10, reinterpret_cast<LPARAM>(button.m_hWnd));
        PostMessageA(m_hWnd, 0x111, 11 | 1 << 16, reinterpret_cast<LPARAM>(choice.m_hWnd));
        if (end_with == 27) PostMessageA(GetDlgItem(12)->m_hWnd, 0x100, 27, 1); // the Escape key
        else PostMessageA(m_hWnd, 0x111, end_with, 0);
        return 1;
    }
    void OnButton() { heard[BUTTON] = ++order; }
    static const AFX_MSGMAP *__stdcall map()
    {
        static const AFX_MSGMAP_ENTRY entries[] = {{0x111, 0, 10, 10, 0x35, HANDLER(Dialog::OnButton)}, {}};
        static const AFX_MSGMAP one = {CDialog::GetThisMessageMap, entries};
        return &one;
    }
    const AFX_MSGMAP *GetMessageMap() const override { return map(); }
};
static DWORD worker_saw;
static UINT __cdecl worker(void *given) { return worker_saw = *static_cast<DWORD *>(given) + 1, 5; }

class Program : public CWinApp {
public:
    Program() : CWinApp(nullptr) {}
    BOOL InitInstance() override
    {
        say("the application knows its program", AfxGetModuleState()->m_pCurrentWinApp == this && at<CWinApp *>(AfxGetModuleState(), 4) == this && at<HINSTANCE>(AfxGetModuleState(), 8) == GetModuleHandleA(nullptr));
        CCommandLineInfo line;
        ParseCommandLine(line);
        say("the command line", at<CString>(&line, 0x14).IsEmpty() && !line.m_nShellCommand);
        SetRegistryKey("A company");
        say("a setting that is not there", GetProfileIntA("Of 2003", "Not there", 42) == 42 && same(GetProfileStringA("Of 2003", "Not there", "other"), "other"));
        say("settings", WriteProfileInt("Of 2003", "Number", -7) && static_cast<int>(GetProfileIntA("Of 2003", "Number", 1)) == -7 && WriteProfileStringA("Of 2003", "Text", "kept") && same(GetProfileStringA("Of 2003", "Text", "other"), "kept"));

        Window *const window = new Window;
        m_pMainWnd = window;
        const tagRECT place = {20, 30, 340, 270};
        const BOOL made = window->CreateEx(0, nullptr, "The title", 0x10cf0000, place.left, place.top, 320, 240, nullptr, nullptr, nullptr);
        say("a window", made && at<HWND>(window, 0x20) == window->m_hWnd && at<CWnd *>(this, 0x20) == window && window->IsKindOf(static_cast<CObject *>(window)->GetRuntimeClass()) && heard[CREATED] == 1 && heard[SIZED] > 200);
        const HWND handle = window->m_hWnd;
        for (const UINT *id = (const UINT[]){100, 200, 209, 210, 300, 0}; *id; ++id) windows::SendMessageA(handle, 0x111, *id, 0);
        say("commands, one and many", heard[PLAIN] == 2 && heard[RANGE] == 200209 && heard[TOLD] == 300);
        windows::SendMessageA(handle, 0x113, 77, 0);
        say("a message with an answer of its own", heard[TIMED] == 77);
        windows::SendMessageA(handle, 0x111, 400, 0);
        say("an exception in a message", heard[TROUBLE] == 1 && troubles_gone == 1);

        Dialog first(window, 1);
        const int ok = first.DoModal();
        say("a dialog", ok == 1 && first.begun && !first.m_hWnd);
        say("with its button, its choice and a tip", heard[BUTTON] && heard[CHOICE] && first.tip);
        say("its text came back", same(first.name, "after"));
        say("the window behind was off and is on again", first.behind_off && window->IsWindowEnabled());
        Dialog second(window, 27);
        say("the Escape key", second.DoModal() == 2 && same(second.name, "before"));
        Dialog third(nullptr, 1);
        m_pMainWnd = nullptr;
        say("a dialog of no window belongs to the active one", third.DoModal() == 1 && third.behind_off && window->IsWindowEnabled());
        m_pMainWnd = window;
        say("the program's own thread", at<void *>(this, 0x2c) != nullptr && at<DWORD>(this, 0x30) == m_nThreadID);
        DWORD given = 41;
        CWinThread *const thread = AfxBeginThread(worker, &given, 0, 0, 4, nullptr);
        void *const waited = at<void *>(thread, 0x2c);
        const bool early = worker_saw;
        ResumeThread(waited);
        say("a thread", !early && !WaitForSingleObject(waited, 5000) && worker_saw == 42);
        PostMessageA(handle, 0x10, 0, 0);
        return 1;
    }
    int ExitInstance() override
    {
        say("closing ends the program", heard[CLOSING] && heard[DESTROYED] > heard[CLOSING] && heard[31] > heard[DESTROYED] && !m_pMainWnd);
        return CWinApp::ExitInstance() + 3;
    }
    LRESULT ProcessWndProcException(CException *what, const tagMSG *during) override
    {
        char text[32] = "";
        what->GetErrorMessage(text, sizeof text, nullptr);
        return heard[TROUBLE] = same(text, "as planned") && during->message == 0x111 && during->wParam == 400 && what->IsKindOf(CException::GetThisClass()) && !what->IsKindOf(CDialog::GetThisClass()), 0;
    }
};
extern "C" void start()
{
    texts();
    {
        Program program;
        say("the end", AfxWinMain(GetModuleHandleA(nullptr), nullptr, GetCommandLineA(), 1) == 3);
    }
    print(failed ? "FAILED\n" : "all passed\n");
    exit(failed != 0);
}
