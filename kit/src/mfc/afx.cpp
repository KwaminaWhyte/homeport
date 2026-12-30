#include <afxwin.h>

#include <vector>

extern "C" const char kit_program_name[] __attribute__((weak));
extern "C" bool rr95_windows_format(const char *format, char *out, size_t size);

CString &CString::operator=(LPCSTR text)
{
    if (text && IS_INTRESOURCE(text)) LoadString((UINT)(ULONG_PTR)text);
    else text_ = text ? text : "";
    return *this;
}

LPSTR CString::GetBuffer(int size)
{
    if (size > GetLength()) text_.resize((size_t)size);
    return &text_[0];
}

void CString::ReleaseBuffer(int length)
{
    text_.resize(length < 0 ? strlen(text_.c_str()) : (size_t)length);
}

CString CString::Mid(int first, int count) const
{
    first = first < 0 ? 0 : first;
    if (first >= GetLength() || count <= 0) return CString();
    CString part;
    part.text_ = text_.substr((size_t)first, (size_t)count);
    return part;
}

void CString::TrimLeft()
{
    text_.erase(0, strspn(text_.c_str(), " \t\r\n\v\f"));
}

void CString::TrimRight()
{
    text_.erase(text_.find_last_not_of(" \t\r\n\v\f") + 1);
}

BOOL CString::LoadString(UINT id)
{
    char text[4096];
    int length = ::LoadStringA(AfxGetResourceHandle(), id, text, sizeof text);
    text_.assign(text, length > 0 ? (size_t)length : 0);
    return length > 0;
}

void CString::FormatV(LPCSTR format, va_list args)
{
    std::vector<char> native(strlen(format) + 1);
    rr95_windows_format(format, native.data(), native.size());
    format = native.data();
    va_list again;
    va_copy(again, args);
    int length = vsnprintf(NULL, 0, format, again);
    va_end(again);
    std::vector<char> text((size_t)(length < 0 ? 0 : length) + 1);
    if (length >= 0) vsnprintf(text.data(), text.size(), format, args);
    text_ = text.data();
}

CString CTime::Format(LPCSTR format) const
{
    char text[256];
    struct tm at = parts();
    return CString(text, (int)strftime(text, sizeof text, format, &at));
}

CFile::CFile(LPCSTR name, UINT flags)
{
    CFileException error;
    if (!Open(name, flags, &error)) throw new CFileException(error.m_cause, error.m_lOsError);
}

CFile::~CFile()
{
    if (m_hFile != INVALID_HANDLE_VALUE) CloseHandle(m_hFile);
}

BOOL CFile::Open(LPCSTR name, UINT flags, CFileException *error)
{
    static const DWORD access[] = {GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE, 0};
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    switch (flags & 0x70) {
    case shareCompat:
    case shareExclusive: share = 0; break;
    case shareDenyWrite: share = FILE_SHARE_READ; break;
    case shareDenyRead: share = FILE_SHARE_WRITE; break;
    }
    DWORD make = !(flags & modeCreate) ? OPEN_EXISTING : flags & modeNoTruncate ? OPEN_ALWAYS : CREATE_ALWAYS;
    m_hFile = CreateFileA(name, access[flags & 3], share, NULL, make, FILE_ATTRIBUTE_NORMAL, NULL);
    if (m_hFile != INVALID_HANDLE_VALUE) return TRUE;
    if (error) {
        error->m_lOsError = (LONG)GetLastError();
        error->m_cause = error->m_lOsError == ERROR_FILE_NOT_FOUND   ? CFileException::fileNotFound
                         : error->m_lOsError == ERROR_PATH_NOT_FOUND ? CFileException::badPath
                         : error->m_lOsError == ERROR_ACCESS_DENIED  ? CFileException::accessDenied
                                                                     : CFileException::genericException;
    }
    return FALSE;
}

static void failed()
{
    throw new CFileException(CFileException::genericException, (LONG)GetLastError());
}

UINT CFile::Read(void *buffer, UINT count)
{
    DWORD done = 0;
    if (count && !ReadFile(m_hFile, buffer, count, &done, NULL)) failed();
    return done;
}

void CFile::Write(const void *buffer, UINT count)
{
    DWORD done = 0;
    if (count && (!WriteFile(m_hFile, buffer, count, &done, NULL) || done != count)) failed();
}

LONG CFile::Seek(LONG offset, UINT from)
{
    DWORD at = SetFilePointer(m_hFile, offset, NULL, from);
    if (at == INVALID_SET_FILE_POINTER) failed();
    return (LONG)at;
}

DWORD CFile::GetPosition() const { return SetFilePointer(m_hFile, 0, NULL, FILE_CURRENT); }
DWORD CFile::GetLength() const { return GetFileSize(m_hFile, NULL); }

void CFile::Close()
{
    if (m_hFile != INVALID_HANDLE_VALUE && !CloseHandle(m_hFile)) failed();
    m_hFile = INVALID_HANDLE_VALUE;
}

HINSTANCE AfxGetInstanceHandle() { return GetModuleHandleA(NULL); }
HINSTANCE AfxGetResourceHandle() { return GetModuleHandleA(NULL); }

BOOL AfxIsValidAddress(const void *address, UINT_PTR size, BOOL write)
{
    return address && !IsBadReadPtr(address, size) && (!write || !IsBadWritePtr((LPVOID)address, size));
}

BOOL AfxIsValidString(LPCSTR text, int length)
{
    return text && !IsBadReadPtr(text, length < 0 ? 1 : (UINT_PTR)length);
}

int AfxMessageBox(LPCSTR text, UINT type, UINT) { return MessageBoxA(NULL, text, kit_program_name, type); }
