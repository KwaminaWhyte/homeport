/* The part of the Microsoft Foundation Classes that programs use without its application framework:
 * strings, points and rectangles, files, times and the helper macros. There are no message maps, no
 * CWinApp and no control classes; a program that needs one of those does not compile. */
#ifndef __AFX_H__
#define __AFX_H__

#ifndef __cplusplus
#error MFC needs C++
#endif

#include <crtdbg.h>
#include <stdio.h>
#include <tchar.h>
#include <time.h>
#include <windows.h>
#include <windowsx.h>

#include <string>
#include <type_traits>

#define AFXAPI
#define AFX_CDECL
#define AFX_DATA
#define AFX_EXT_CLASS
#define BASED_CODE
#define EXPORT
#define _AFX

#ifdef _DEBUG
#define ASSERT(expression) ((expression) ? (void)0 : (void)fprintf(stderr, "ASSERT failed, %s:%d: %s\n", __FILE__, __LINE__, #expression))
#define VERIFY(expression) ASSERT(expression)
#define TRACE(...) ((void)fprintf(stderr, __VA_ARGS__))
#define DEBUG_NEW new
#else
#define ASSERT(expression) ((void)0)
#define VERIFY(expression) ((void)(expression))
#define TRACE(...) ((void)0)
#endif
#define ASSERT_VALID(object) ((void)0)
#define TRACE0(text) TRACE(text)
#define TRACE1(text, a) TRACE(text, a)
#define TRACE2(text, a, b) TRACE(text, a, b)

class CObject {
  public:
    virtual ~CObject() {}
    virtual void AssertValid() const {}

  protected:
    CObject() {}

  private:
    CObject(const CObject &) = delete;
    void operator=(const CObject &) = delete;
};

class CString {
  public:
    CString() {}
    CString(const CString &) = default;
    CString(LPCSTR text) { *this = text; }
    CString(LPCSTR text, int length) : text_(text, (size_t)length) {}
    CString(TCHAR letter, int count = 1) : text_((size_t)count, letter) {}
    CString &operator=(const CString &) = default;
    /* A small number in place of a pointer names a string resource. */
    CString &operator=(LPCSTR text);

    operator LPCSTR() const { return text_.c_str(); }
    int GetLength() const { return (int)text_.size(); }
    BOOL IsEmpty() const { return text_.empty(); }
    void Empty() { text_.clear(); }
    TCHAR GetAt(int index) const { return text_[(size_t)index]; }
    TCHAR operator[](int index) const { return text_[(size_t)index]; }
    void SetAt(int index, TCHAR letter) { text_[(size_t)index] = letter; }

    LPSTR GetBuffer(int size);
    void ReleaseBuffer(int length = -1);

    CString &operator+=(const CString &more) { text_ += more.text_; return *this; }
    CString &operator+=(LPCSTR more) { if (more) text_ += more; return *this; }
    CString &operator+=(TCHAR letter) { text_ += letter; return *this; }

    int Compare(LPCSTR other) const { return strcmp(*this, other); }
    int CompareNoCase(LPCSTR other) const { return strcasecmp(*this, other); }
    int Find(TCHAR letter) const { return (int)text_.find(letter); }
    int Find(LPCSTR part) const { return (int)text_.find(part); }
    int ReverseFind(TCHAR letter) const { return (int)text_.rfind(letter); }
    CString Mid(int first) const { return Mid(first, GetLength()); }
    CString Mid(int first, int count) const;
    CString Left(int count) const { return Mid(0, count); }
    CString Right(int count) const { return Mid(max_(GetLength() - count, 0)); }
    void MakeUpper() { CharUpperA(&text_[0]); }
    void MakeLower() { CharLowerA(&text_[0]); }
    void TrimLeft();
    void TrimRight();
    BOOL LoadString(UINT id);
    template <class... Args> void Format(LPCSTR format, const Args &...args);
    void FormatV(LPCSTR format, va_list args);

  private:
    static int max_(int a, int b) { return a > b ? a : b; }
    void format(LPCSTR format, ...) { va_list args; va_start(args, format); FormatV(format, args); va_end(args); }
    std::string text_;
};

inline CString operator+(const CString &a, const CString &b) { CString both(a); return both += b; }
inline CString operator+(const CString &a, LPCSTR b) { CString both(a); return both += b; }
inline CString operator+(LPCSTR a, const CString &b) { CString both(a); return both += b; }
inline CString operator+(const CString &a, TCHAR b) { CString both(a); return both += b; }
inline bool operator==(const CString &a, const CString &b) { return !a.Compare(b); }
inline bool operator==(const CString &a, LPCSTR b) { return !a.Compare(b); }
inline bool operator==(LPCSTR a, const CString &b) { return !b.Compare(a); }
inline bool operator!=(const CString &a, const CString &b) { return a.Compare(b) != 0; }
inline bool operator!=(const CString &a, LPCSTR b) { return a.Compare(b) != 0; }
inline bool operator!=(LPCSTR a, const CString &b) { return b.Compare(a) != 0; }
inline bool operator<(const CString &a, const CString &b) { return a.Compare(b) < 0; }

/* A CString is one pointer to its text, so programs pass it straight to printf's "%s". Here the
 * formatting calls turn each CString into that pointer. */
template <class T> inline const T &AfxVararg(const T &value) { return value; }
inline LPCSTR AfxVararg(const CString &text) { return text; }
template <class... Args> using AfxHasCString = std::enable_if_t<(std::is_same_v<Args, CString> || ...), int>;

template <class... Args> void CString::Format(LPCSTR format_, const Args &...args) { format(format_, AfxVararg(args)...); }
#undef sprintf
#undef fprintf
#undef printf
template <class... Args, AfxHasCString<Args...> = 0> int sprintf(char *out, LPCSTR format, const Args &...args)
{
    return sprintf(out, format, AfxVararg(args)...);
}
template <class... Args, AfxHasCString<Args...> = 0> int fprintf(FILE *out, LPCSTR format, const Args &...args)
{
    return fprintf(out, format, AfxVararg(args)...);
}
template <class... Args, AfxHasCString<Args...> = 0> int printf(LPCSTR format, const Args &...args)
{
    return printf(format, AfxVararg(args)...);
}
template <class... Args, AfxHasCString<Args...> = 0> int wsprintfA(LPSTR out, LPCSTR format, const Args &...args)
{
    return wsprintfA(out, format, AfxVararg(args)...);
}

class CException : public CObject {
  public:
    void Delete() { delete this; }
};

class CFileException : public CException {
  public:
    enum { none, genericException, fileNotFound, badPath, accessDenied = 5, endOfFile = 12 };
    CFileException(int cause = none, LONG error = 0) : m_cause(cause), m_lOsError(error) {}
    int m_cause;
    LONG m_lOsError;
};

#define TRY try
#define CATCH(type, name) catch (type *name)
#define AND_CATCH(type, name) catch (type *name)
#define END_CATCH
#define THROW(object) throw object

class CFile : public CObject {
  public:
    enum OpenFlags {
        modeRead = 0x0000, modeWrite = 0x0001, modeReadWrite = 0x0002, shareCompat = 0x0000, shareExclusive = 0x0010,
        shareDenyWrite = 0x0020, shareDenyRead = 0x0030, shareDenyNone = 0x0040, modeCreate = 0x1000,
        modeNoTruncate = 0x2000, typeText = 0x4000, typeBinary = 0x8000
    };
    enum SeekPosition { begin, current, end };

    CFile() {}
    /* Throws a CFileException when the file does not open. */
    CFile(LPCSTR name, UINT flags);
    virtual ~CFile();
    virtual BOOL Open(LPCSTR name, UINT flags, CFileException *error = NULL);
    virtual UINT Read(void *buffer, UINT count);
    virtual void Write(const void *buffer, UINT count);
    virtual LONG Seek(LONG offset, UINT from);
    void SeekToBegin() { Seek(0, begin); }
    DWORD SeekToEnd() { return (DWORD)Seek(0, end); }
    virtual DWORD GetPosition() const;
    virtual DWORD GetLength() const;
    virtual void Close();

    HANDLE m_hFile = INVALID_HANDLE_VALUE;
};

#undef GetCurrentTime
class CTime {
  public:
    CTime(time_t time = 0) : time_(time) {}
    static CTime GetCurrentTime() { return CTime(::time(NULL)); }
    time_t GetTime() const { return time_; }
    int GetYear() const { return parts().tm_year + 1900; }
    int GetMonth() const { return parts().tm_mon + 1; }
    int GetDay() const { return parts().tm_mday; }
    int GetHour() const { return parts().tm_hour; }
    int GetMinute() const { return parts().tm_min; }
    int GetSecond() const { return parts().tm_sec; }
    int GetDayOfWeek() const { return parts().tm_wday + 1; }
    CString Format(LPCSTR format) const;

  private:
    struct tm parts() const { struct tm out; localtime_r(&time_, &out); return out; }
    time_t time_;
};

HINSTANCE AfxGetInstanceHandle();
HINSTANCE AfxGetResourceHandle();
BOOL AfxIsValidAddress(const void *address, UINT_PTR size, BOOL write = TRUE);
BOOL AfxIsValidString(LPCSTR text, int length = -1);

#endif
