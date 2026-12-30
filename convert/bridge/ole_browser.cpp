// The web browser that a program puts into its own window through OLE: CLSID_WebBrowser, which every Windows has. A program that cannot
// make it often does without the whole window that it stands in. kit/src/window/web_page.c shows a page's text; there are no events, no
// scripts, and nothing comes from the internet. One source for programs of 32 and of 64 bits: see ole_places.h.
#include "ole_places.h"

#include "../../kit/src/window/web_page.h"

#include <oleauto.h>

#include <string>
#include <vector>

namespace {

const HRESULT NO_CLASS = static_cast<HRESULT>(0x80040154u), BAD_VERB = 0x00040180; // REGDB_E_CLASSNOTREG, OLEOBJ_S_INVALIDVERB
const GUID WEB_BROWSER = {0x8856F961, 0x340A, 0x11D0, {0xA9, 0x6B, 0x00, 0xC0, 0x4F, 0xD7, 0x05, 0xA2}};
const GUID IS_UNKNOWN = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, IS_FACTORY = {1, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, IS_DISPATCH = {0x20400, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}},
           IS_OBJECT = {0x112, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, IS_WINDOW = {0x114, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, IS_IN_PLACE = {0x113, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}},
           IS_BROWSER = {0xEAB22AC1, 0x30C1, 0x11CF, {0xA7, 0xEB, 0x00, 0x00, 0xC0, 0x5B, 0xAE, 0x0B}}, IS_APP = {0x0002DF05, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}},
           IS_BROWSER2 = {0xD30C1661, 0xCDAF, 0x11D0, {0x8A, 0x3E, 0x00, 0xC0, 0x4F, 0xC9, 0xE2, 0x6E}}, IS_DOCUMENT = {0x626FC520, 0xA41E, 0x11CF, {0xA7, 0x31, 0x00, 0xA0, 0xC9, 0x08, 0x26, 0x37}},
           IS_DOCUMENT2 = {0x332C4425, 0x26CB, 0x11D0, {0xB4, 0x83, 0x00, 0xC0, 0x4F, 0xD9, 0x01, 0x19}};
bool same(const GUID &one, const GUID &two) { return !std::memcmp(&one, &two, sizeof one); }

// The methods in the order of Microsoft's descriptions. DO: written out below. OK: nothing to do. NO: not done, with a line in the log.
// The number says how many places of 32 bits its arguments take, which a 32-bit method has to know.
#define DISPATCH_METHODS(NO) NO(GetTypeInfoCount, 1) NO(GetTypeInfo, 3) NO(GetIDsOfNames, 5) NO(Invoke, 8)
#define OBJECT_METHODS(DO, OK, NO) \
    OK(SetClientSite, 1) NO(GetClientSite, 1) OK(SetHostNames, 2) DO(Close, (DWORD how)) OK(SetMoniker, 2) NO(GetMoniker, 3) NO(InitFromData, 3) NO(GetClipboardData, 2) \
    DO(DoVerb, (LONG verb, Place message, Place site, LONG index, HWND parent, const RECT *place)) NO(EnumVerbs, 1) OK(Update, 0) OK(IsUpToDate, 0) NO(GetUserClassID, 1) \
    NO(GetUserType, 2) OK(SetExtent, 2) NO(GetExtent, 2) NO(Advise, 2) NO(Unadvise, 1) NO(EnumAdvise, 1) DO(GetMiscStatus, (DWORD aspect, DWORD *out)) NO(SetColorScheme, 1)
#define IN_PLACE_METHODS(DO, OK, NO) \
    DO(GetWindow, (HWND *out)) NO(ContextSensitiveHelp, 1) OK(InPlaceDeactivate, 0) OK(UIDeactivate, 0) DO(SetObjectRects, (const RECT *place, const RECT *part)) NO(ReactivateAndUndo, 0)
#define BROWSER_METHODS(DO, OK, NO) DISPATCH_METHODS(NO) \
    NO(GoBack, 0) NO(GoForward, 0) NO(GoHome, 0) NO(GoSearch, 0) DO(Navigate, (Place address, Place flags, Place frame, Place data, Place headers)) OK(Refresh, 0) OK(Refresh2, 1) \
    OK(Stop, 0) NO(get_Application, 1) NO(get_Parent, 1) NO(get_Container, 1) DO(get_Document, (Document **out)) NO(get_TopLevelContainer, 1) NO(get_Type, 1) \
    DO(get_Left, (LONG *out)) DO(put_Left, (LONG to)) DO(get_Top, (LONG *out)) DO(put_Top, (LONG to)) DO(get_Width, (LONG *out)) DO(put_Width, (LONG to)) \
    DO(get_Height, (LONG *out)) DO(put_Height, (LONG to)) DO(get_LocationName, (Place *out)) DO(get_LocationURL, (Place *out)) DO(get_Busy, (SHORT *out)) OK(Quit, 0) \
    NO(ClientToWindow, 2) NO(PutProperty, 5) NO(GetProperty, 2) NO(get_Name, 1) NO(get_HWND, 1) NO(get_FullName, 1) NO(get_Path, 1) NO(get_Visible, 1) DO(put_Visible, (SHORT to)) \
    NO(get_StatusBar, 1) OK(put_StatusBar, 1) NO(get_StatusText, 1) OK(put_StatusText, 1) NO(get_ToolBar, 1) OK(put_ToolBar, 1) NO(get_MenuBar, 1) OK(put_MenuBar, 1) \
    NO(get_FullScreen, 1) OK(put_FullScreen, 1) DO(Navigate2, (Place address, Place flags, Place frame, Place data, Place headers)) NO(QueryStatusWB, 2) NO(ExecWB, 4) \
    NO(ShowBrowserBar, 3) DO(get_ReadyState, (LONG *out)) NO(get_Offline, 1) OK(put_Offline, 1) NO(get_Silent, 1) OK(put_Silent, 1) NO(get_RegisterAsBrowser, 1) \
    OK(put_RegisterAsBrowser, 1) NO(get_RegisterAsDropTarget, 1) OK(put_RegisterAsDropTarget, 1) NO(get_TheaterMode, 1) OK(put_TheaterMode, 1) NO(get_AddressBar, 1) \
    OK(put_AddressBar, 1) NO(get_Resizable, 1) OK(put_Resizable, 1)
#define DOCUMENT_METHODS(DO, OK, NO) DISPATCH_METHODS(NO) \
    NO(get_Script, 1) NO(get_all, 1) NO(get_body, 1) NO(get_activeElement, 1) NO(get_images, 1) NO(get_applets, 1) NO(get_links, 1) NO(get_forms, 1) NO(get_anchors, 1) \
    OK(put_title, 1) NO(get_title, 1) NO(get_scripts, 1) OK(put_designMode, 1) NO(get_designMode, 1) NO(get_selection, 1) DO(get_readyState, (Place *out)) NO(get_frames, 1) \
    NO(get_embeds, 1) NO(get_plugins, 1) OK(put_alinkColor, 4) NO(get_alinkColor, 1) OK(put_bgColor, 4) NO(get_bgColor, 1) OK(put_fgColor, 4) NO(get_fgColor, 1) OK(put_linkColor, 4) \
    NO(get_linkColor, 1) OK(put_vlinkColor, 4) NO(get_vlinkColor, 1) NO(get_referrer, 1) NO(get_location, 1) NO(get_lastModified, 1) NO(put_URL, 1) NO(get_URL, 1) NO(put_domain, 1) \
    NO(get_domain, 1) NO(put_cookie, 1) NO(get_cookie, 1) NO(put_expando, 1) NO(get_expando, 1) NO(put_charset, 1) NO(get_charset, 1) NO(put_defaultCharset, 1) \
    NO(get_defaultCharset, 1) NO(get_mimeType, 1) NO(get_fileSize, 1) NO(get_fileCreatedDate, 1) NO(get_fileModifiedDate, 1) NO(get_fileUpdatedDate, 1) NO(get_security, 1) \
    NO(get_protocol, 1) NO(get_nameProp, 1) DO(write, (Place texts)) DO(writeln, (Place texts)) NO(open, 14) DO(close, ()) DO(clear, ()) NO(queryCommandSupported, 2) \
    NO(queryCommandEnabled, 2) NO(queryCommandState, 2) NO(queryCommandIndeterm, 2) NO(queryCommandText, 2) NO(queryCommandValue, 2) NO(execCommand, 7) NO(execCommandShowHelp, 2) \
    NO(createElement, 2)

HRESULT not_done(const char *what)
{
    static std::vector<const char *> told;
    for (const char *one : told) if (one == what) return E_NOTIMPL;
    told.push_back(what);
    std::fprintf(stderr, "web page: %s is not done\n", what);
    return E_NOTIMPL;
}

struct Document;
#define DECLARE(name, arguments) virtual HRESULT STDMETHODCALLTYPE name arguments = 0;
#define ACCEPT(name, places) virtual HRESULT STDMETHODCALLTYPE name() { return S_OK; }
#define REFUSE(name, places) virtual HRESULT STDMETHODCALLTYPE name() { return not_done(#name); }
struct OleObject : IUnknown { OBJECT_METHODS(DECLARE, ACCEPT, REFUSE) };
struct InPlace : IUnknown { IN_PLACE_METHODS(DECLARE, ACCEPT, REFUSE) };
struct WebBrowser : IUnknown { BROWSER_METHODS(DECLARE, ACCEPT, REFUSE) };
struct Document : IUnknown { DOCUMENT_METHODS(DECLARE, ACCEPT, REFUSE) };
struct Factory : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **out) = 0;
    virtual HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) = 0;
};

const WCHAR *letters(Place at) { return reinterpret_cast<const WCHAR *>(&M8(at)); }
void append(std::vector<WCHAR> &to, Place text) { if (text) to.insert(to.end(), letters(text), letters(text) + ole_bstr_len(text)); }
Place text_of(const std::vector<WCHAR> &from)
{
    const Place room = place_alloc((from.size() + 1) * sizeof(WCHAR));
    if (!room) return 0;
    std::memcpy(&M8(room), from.data(), from.size() * sizeof(WCHAR));
    const Place made = ole_bstr_alloc(room, static_cast<uint32_t>(from.size()));
    place_free(room);
    return made;
}

// One object, with a table for each interface. It is never freed: the program's own numbers for its interfaces stay right that way, and
// the next browser takes it over.
struct Browser final : OleObject, InPlace, WebBrowser, Document {
    static HRESULT make(REFIID iid, void **out)
    {
        static std::vector<Browser *> all;
        Browser *free = nullptr;
        for (Browser *one : all) if (!one->references) free = one;
        if (!free) all.push_back(free = new Browser);
        free->references = 1, free->box = {0, 0, 0, 0}, free->page = nullptr, free->address.clear(), free->html.clear(), free->written = false;
        const HRESULT result = free->QueryInterface(iid, out);
        free->Release();
        return result;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (same(iid, IS_UNKNOWN) || same(iid, IS_OBJECT)) *out = static_cast<OleObject *>(this);
        else if (same(iid, IS_WINDOW) || same(iid, IS_IN_PLACE)) *out = static_cast<InPlace *>(this);
        else if (same(iid, IS_DISPATCH) || same(iid, IS_BROWSER) || same(iid, IS_APP) || same(iid, IS_BROWSER2)) *out = static_cast<WebBrowser *>(this);
        else if (same(iid, IS_DOCUMENT) || same(iid, IS_DOCUMENT2)) *out = static_cast<Document *>(this);
        if (!*out) return E_NOINTERFACE;
        return ++references, S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        if (references && !--references) end_page();
        return references;
    }

    // IOleObject and IOleInPlaceObject
    HRESULT STDMETHODCALLTYPE Close(DWORD) override { return end_page(), S_OK; }
    HRESULT STDMETHODCALLTYPE DoVerb(LONG verb, Place, Place, LONG, HWND parent, const RECT *place) override
    {
        enum { HIDE = -3, IN_PLACE = -5, IN_PLACE_WITH_MENUS = -4, SHOW = -1, FIRST = 0 }; // OLEIVERB_...
        if (verb == HIDE) return page ? (void)ShowWindow(page, SW_HIDE) : void(), S_OK;
        if (verb != SHOW && verb != FIRST && verb != IN_PLACE && verb != IN_PLACE_WITH_MENUS) return BAD_VERB;
        if (page && IsWindow(page)) return ShowWindow(page, SW_SHOW), S_OK;
        if (place) box = *place;
        page = kit_web_page_make(parent, &box);
        if (page && !html.empty()) show();
        else if (page && !address.empty()) go();
        return page ? S_OK : E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE GetMiscStatus(DWORD, DWORD *out) override { return out ? *out = 0x20191, S_OK : E_POINTER; } // a window of its own, inside out
    HRESULT STDMETHODCALLTYPE GetWindow(HWND *out) override { return out ? *out = page, page ? S_OK : E_FAIL : E_POINTER; }
    HRESULT STDMETHODCALLTYPE SetObjectRects(const RECT *place, const RECT *) override { return place ? box = *place, moved() : E_POINTER; }

    // IWebBrowser2
    HRESULT STDMETHODCALLTYPE Navigate(Place text, Place, Place, Place, Place) override
    {
        address.clear(), html.clear();
        append(address, text);
        return go();
    }
    HRESULT STDMETHODCALLTYPE Navigate2(Place variant, Place, Place, Place, Place) override
    {
        if (!variant || (M16(variant) & 0xfff) != 8 /* VT_BSTR */) return E_INVALIDARG;
        const Place text = HELD(variant + 8);
        return Navigate(M16(variant) & 0x4000 /* VT_BYREF */ ? HELD(text) : text, 0, 0, 0, 0);
    }
    HRESULT STDMETHODCALLTYPE get_Document(Document **out) override { return out ? *out = this, ++references, S_OK : E_POINTER; }
    HRESULT STDMETHODCALLTYPE get_Left(LONG *out) override { return give(out, box.left); }
    HRESULT STDMETHODCALLTYPE get_Top(LONG *out) override { return give(out, box.top); }
    HRESULT STDMETHODCALLTYPE get_Width(LONG *out) override { return give(out, box.right - box.left); }
    HRESULT STDMETHODCALLTYPE get_Height(LONG *out) override { return give(out, box.bottom - box.top); }
    HRESULT STDMETHODCALLTYPE put_Left(LONG to) override { return box.right += to - box.left, box.left = to, moved(); }
    HRESULT STDMETHODCALLTYPE put_Top(LONG to) override { return box.bottom += to - box.top, box.top = to, moved(); }
    HRESULT STDMETHODCALLTYPE put_Width(LONG to) override { return box.right = box.left + to, moved(); }
    HRESULT STDMETHODCALLTYPE put_Height(LONG to) override { return box.bottom = box.top + to, moved(); }
    HRESULT STDMETHODCALLTYPE get_LocationName(Place *out) override { return get_LocationURL(out); }
    HRESULT STDMETHODCALLTYPE get_LocationURL(Place *out) override { return out ? *out = text_of(address), S_OK : E_POINTER; }
    HRESULT STDMETHODCALLTYPE get_Busy(SHORT *out) override { return give<SHORT>(out, 0); }
    HRESULT STDMETHODCALLTYPE get_ReadyState(LONG *out) override { return give<LONG>(out, 4); } // READYSTATE_COMPLETE: a page is there at once
    HRESULT STDMETHODCALLTYPE put_Visible(SHORT to) override { return page ? (void)ShowWindow(page, to ? SW_SHOW : SW_HIDE) : void(), S_OK; }

    // IHTMLDocument2
    HRESULT STDMETHODCALLTYPE get_readyState(Place *out) override
    {
        static const char word[] = "complete";
        return out ? *out = text_of({word, word + sizeof word - 1}), S_OK : E_POINTER;
    }
    HRESULT STDMETHODCALLTYPE write(Place texts) override
    {
        if (!texts || M16(texts) != 1) return E_INVALIDARG;
        if (written) html.clear(), written = false;
        const bool wide = sizeof(Place) == 8; // where a SAFEARRAY has its data and its one bound
        const Place data = HELD(texts + (wide ? 16 : 12));
        const uint32_t count = M32(texts + (wide ? 24 : 16));
        for (uint32_t i = 0; data && i < count; ++i) if (M16(data + i * VARIANT_BYTES) == 8) append(html, HELD(data + i * VARIANT_BYTES + 8));
        return show(), S_OK;
    }
    HRESULT STDMETHODCALLTYPE writeln(Place texts) override
    {
        const HRESULT result = write(texts);
        return html.push_back('\n'), result;
    }
    HRESULT STDMETHODCALLTYPE close() override { return written = true, S_OK; } // what is written next begins a new page
    HRESULT STDMETHODCALLTYPE clear() override { return html.clear(), show(), S_OK; }

  private:
    template <class T> static HRESULT give(T *out, T value) { return out ? *out = value, S_OK : E_POINTER; }
    HRESULT moved()
    {
        if (page && IsWindow(page)) MoveWindow(page, box.left, box.top, std::max(box.right - box.left, 0), std::max(box.bottom - box.top, 0), TRUE);
        return S_OK;
    }
    HRESULT go()
    {
        std::vector<WCHAR> ended = address;
        ended.push_back(0);
        if (page && IsWindow(page)) kit_web_page_go(page, ended.data());
        return S_OK;
    }
    void show() { if (page && IsWindow(page)) kit_web_page_show(page, html.data(), static_cast<int>(html.size())); }
    void end_page()
    {
        if (page && IsWindow(page)) DestroyWindow(page);
        page = nullptr;
    }

    ULONG references = 0;
    HWND page = nullptr;
    RECT box = {0, 0, 0, 0};
    std::vector<WCHAR> address, html;
    bool written = false;
};

struct BrowserFactory final : Factory {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = same(iid, IS_UNKNOWN) || same(iid, IS_FACTORY) ? static_cast<Factory *>(this) : nullptr;
        return *out ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; } // there is one, for good
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **out) override { return outer ? static_cast<HRESULT>(0x80040110u) /* CLASS_E_NOAGGREGATION */ : Browser::make(iid, out); }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }
};
BrowserFactory factory;

} // namespace

#ifdef OLE_64
static void know_interfaces();
#endif
bool ole_browser_create(REFIID clsid, IUnknown *outer, REFIID iid, void **out, HRESULT *result)
{
    if (!same(clsid, WEB_BROWSER)) return false;
#ifdef OLE_64
    know_interfaces();
#endif
    return *result = factory.CreateInstance(outer, iid, out), true;
}

#ifdef OLE_64
namespace {
#define ROW(name, ignored) METHOD64(I_, name),
#define UNKNOWN_ROWS METHOD64(I_, QueryInterface), METHOD64(I_, AddRef), METHOD64(I_, Release),
#define I_ OleObject
INTERFACE64(OleObject, &IS_OBJECT, UNKNOWN_ROWS OBJECT_METHODS(ROW, ROW, ROW))
#undef I_
#define I_ InPlace
INTERFACE64(InPlace, &IS_IN_PLACE, UNKNOWN_ROWS IN_PLACE_METHODS(ROW, ROW, ROW))
#undef I_
#define I_ WebBrowser
INTERFACE64(WebBrowser, &IS_BROWSER2, UNKNOWN_ROWS BROWSER_METHODS(ROW, ROW, ROW))
#undef I_
#define I_ Document
INTERFACE64(Document, &IS_DOCUMENT2, UNKNOWN_ROWS DOCUMENT_METHODS(ROW, ROW, ROW))
#undef I_
#define I_ Factory
INTERFACE64(Factory, &IS_FACTORY, UNKNOWN_ROWS METHOD64(I_, CreateInstance), METHOD64(I_, LockServer))
#undef I_
} // namespace

static void know_interfaces()
{
    static const Interface64 *const all[] = {interface64<OleObject>(), interface64<InPlace>(), interface64<WebBrowser>(), interface64<Document>(), interface64<Factory>()};
    static const bool known = (com_interfaces64(all, 5), true);
    (void)known;
}
static HRESULT own_CoGetClassObject(REFIID clsid, DWORD, void *, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    know_interfaces();
    return *out = nullptr, same(clsid, WEB_BROWSER) ? factory.QueryInterface(iid, out) : NO_CLASS;
}
static HRESULT own_OleSetContainedObject(void *, BOOL) { return S_OK; } // it says who keeps the object running, and here nothing ends by itself
#else
COM_INTERFACE(OleObject)
COM_INTERFACE(InPlace)
COM_INTERFACE(WebBrowser)
COM_INTERFACE(Document)
COM_INTERFACE(Factory)

namespace {
template <int Places> void accept(Cpu *c) { finish(c, 0, 1 + Places); }
template <class I, HRESULT (I::*Method)(), int Places> void refused(Cpu *c) { finish(c, static_cast<uint32_t>((static_cast<I *>(com_object(argument(c, 0)))->*Method)()), 1 + Places); }
void give_object(Cpu *c, HRESULT result, void *object, const GUID &iid, const char *general, uint32_t at, size_t arguments)
{
    const char *type = com_iid_is_iunknown(iid) ? general : com_iid_type(iid);
    M32(at) = SUCCEEDED(result) && object ? com_number(static_cast<IUnknown *>(object), type ? type : general) : 0;
    finish(c, static_cast<uint32_t>(result), arguments);
}
void create_instance(Cpu *c)
{
    void *object = nullptr;
    const GUID &iid = *pointer<GUID>(argument(c, 2));
    if (!argument(c, 3)) return finish(c, static_cast<uint32_t>(E_POINTER), 4);
    const HRESULT result = factory.CreateInstance(argument(c, 1) ? com_any_object(argument(c, 1)) : nullptr, iid, &object);
    give_object(c, result, object, iid, "OleObject", argument(c, 3), 4);
}
void class_object(Cpu *c)
{
    void *object = nullptr;
    const GUID &iid = *pointer<GUID>(argument(c, 3));
    if (!argument(c, 4)) return finish(c, static_cast<uint32_t>(E_POINTER), 5);
    const HRESULT result = same(*pointer<GUID>(argument(c, 0)), WEB_BROWSER) ? factory.QueryInterface(iid, &object) : NO_CLASS;
    give_object(c, result, object, iid, "Factory", argument(c, 4), 5);
}
void contained_object(Cpu *c) { finish(c, 0, 2); } // it says who keeps the object running, and here nothing ends by itself
} // namespace

#define UNKNOWN_OF(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define ROW_OBJECT(name, ignored) METHOD(OleObject, name),
#define ROW_IN_PLACE(name, ignored) METHOD(InPlace, name),
#define ROW_BROWSER(name, ignored) METHOD(WebBrowser, name),
#define ROW_DOCUMENT(name, ignored) METHOD(Document, name),
#define ACCEPT_OBJECT(name, places) {"OleObject::" #name, accept<places>},
#define REFUSE_OBJECT(name, places) {"OleObject::" #name, refused<OleObject, &OleObject::name, places>},
#define ACCEPT_IN_PLACE(name, places) {"InPlace::" #name, accept<places>},
#define REFUSE_IN_PLACE(name, places) {"InPlace::" #name, refused<InPlace, &InPlace::name, places>},
#define ACCEPT_BROWSER(name, places) {"WebBrowser::" #name, accept<places>},
#define REFUSE_BROWSER(name, places) {"WebBrowser::" #name, refused<WebBrowser, &WebBrowser::name, places>},
#define ACCEPT_DOCUMENT(name, places) {"Document::" #name, accept<places>},
#define REFUSE_DOCUMENT(name, places) {"Document::" #name, refused<Document, &Document::name, places>},
BRIDGE_TABLE(guest_bridge_browser) {
    {"CoGetClassObject", class_object}, {"OleSetContainedObject", contained_object},
    UNKNOWN_OF(OleObject), OBJECT_METHODS(ROW_OBJECT, ACCEPT_OBJECT, REFUSE_OBJECT)
    UNKNOWN_OF(InPlace), IN_PLACE_METHODS(ROW_IN_PLACE, ACCEPT_IN_PLACE, REFUSE_IN_PLACE)
    UNKNOWN_OF(WebBrowser), BROWSER_METHODS(ROW_BROWSER, ACCEPT_BROWSER, REFUSE_BROWSER)
    UNKNOWN_OF(Document), DOCUMENT_METHODS(ROW_DOCUMENT, ACCEPT_DOCUMENT, REFUSE_DOCUMENT)
    UNKNOWN_OF(Factory), {"Factory::CreateInstance", create_instance}, {"Factory::LockServer", accept<1>},
    {nullptr, nullptr},
};
#endif
