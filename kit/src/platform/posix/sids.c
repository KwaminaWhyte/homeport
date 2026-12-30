/* Security identifiers, which are only numbers here: there is one user, who is not an administrator. */
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

BOOL WINAPI IsValidSid(PSID sid)
{
    const SID *s = sid;
    return s && s->Revision == SID_REVISION && s->SubAuthorityCount <= SID_MAX_SUB_AUTHORITIES;
}
DWORD WINAPI GetSidLengthRequired(BYTE count) { return 8 + 4 * (DWORD)count; }
DWORD WINAPI GetLengthSid(PSID sid) { return sid ? GetSidLengthRequired(((SID *)sid)->SubAuthorityCount) : 0; }
BOOL WINAPI InitializeSid(PSID sid, PSID_IDENTIFIER_AUTHORITY authority, BYTE count)
{
    SID *s = sid;
    if (!s || !authority || count > SID_MAX_SUB_AUTHORITIES) return fails(ERROR_INVALID_PARAMETER);
    s->Revision = SID_REVISION, s->SubAuthorityCount = count, s->IdentifierAuthority = *authority;
    return TRUE;
}
BOOL WINAPI CopySid(DWORD size, PSID out, PSID sid)
{
    if (!IsValidSid(sid)) return fails(ERROR_INVALID_SID);
    if (!out || size < GetLengthSid(sid)) return fails(ERROR_INSUFFICIENT_BUFFER);
    return memmove(out, sid, GetLengthSid(sid)), TRUE;
}
BOOL WINAPI EqualSid(PSID one, PSID other)
{
    if (!IsValidSid(one) || !IsValidSid(other)) return fails(ERROR_INVALID_SID);
    return GetLengthSid(one) == GetLengthSid(other) && !memcmp(one, other, GetLengthSid(one));
}
PSID_IDENTIFIER_AUTHORITY WINAPI GetSidIdentifierAuthority(PSID sid) { return &((SID *)sid)->IdentifierAuthority; }
DWORD *WINAPI GetSidSubAuthority(PSID sid, DWORD index) { return (DWORD *)((BYTE *)sid + 8) + index; }
BYTE *WINAPI GetSidSubAuthorityCount(PSID sid) { return &((SID *)sid)->SubAuthorityCount; }
BOOL WINAPI AllocateAndInitializeSid(PSID_IDENTIFIER_AUTHORITY authority, BYTE count, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h, PSID *out)
{
    const DWORD parts[] = {a, b, c, d, e, f, g, h};
    if (!authority || !out || count > 8) return fails(ERROR_INVALID_PARAMETER);
    if (!(*out = malloc(GetSidLengthRequired(count)))) return fails(ERROR_NOT_ENOUGH_MEMORY);
    InitializeSid(*out, authority, count);
    for (DWORD i = 0; i < count; ++i) *GetSidSubAuthority(*out, i) = parts[i];
    return TRUE;
}
PVOID WINAPI FreeSid(PSID sid) { return free(sid), NULL; }

static size_t written(PSID sid, char out[200]) /* S-1-5-32-544 */
{
    const BYTE *top = GetSidIdentifierAuthority(sid)->Value;
    unsigned long long authority = 0;
    for (int i = 0; i < 6; ++i) authority = authority << 8 | top[i];
    size_t used = (size_t)snprintf(out, 200, authority >> 32 ? "S-1-0x%012llX" : "S-1-%llu", authority);
    for (DWORD i = 0; i < *GetSidSubAuthorityCount(sid); ++i) used += (size_t)snprintf(out + used, 200 - used, "-%u", (unsigned)*GetSidSubAuthority(sid, i));
    return used;
}
BOOL WINAPI ConvertSidToStringSidA(PSID sid, LPSTR *text)
{
    char plain[200];
    if (!text) return fails(ERROR_INVALID_PARAMETER);
    if (!IsValidSid(sid)) return fails(ERROR_INVALID_SID);
    const size_t size = written(sid, plain) + 1;
    if (!(*text = LocalAlloc(LMEM_FIXED, size))) return fails(ERROR_NOT_ENOUGH_MEMORY);
    return memcpy(*text, plain, size), TRUE;
}
BOOL WINAPI ConvertSidToStringSidW(PSID sid, LPWSTR *text)
{
    char plain[200];
    if (!text) return fails(ERROR_INVALID_PARAMETER);
    if (!IsValidSid(sid)) return fails(ERROR_INVALID_SID);
    const size_t letters = written(sid, plain) + 1;
    if (!(*text = LocalAlloc(LMEM_FIXED, letters * sizeof **text))) return fails(ERROR_NOT_ENOUGH_MEMORY);
    for (size_t i = 0; i < letters; ++i) (*text)[i] = (WCHAR)plain[i];
    return TRUE;
}

/* Everyone, the users who are signed in, and BUILTIN\Users: what an ordinary user belongs to. */
BOOL WINAPI CheckTokenMembership(HANDLE token, PSID sid, BOOL *member)
{
    char text[200];
    (void)token;
    if (!member) return fails(ERROR_INVALID_PARAMETER);
    if (!IsValidSid(sid)) return fails(ERROR_INVALID_SID);
    written(sid, text);
    *member = !strcmp(text, "S-1-1-0") || !strcmp(text, "S-1-5-11") || !strcmp(text, "S-1-5-4") || !strcmp(text, "S-1-5-32-545");
    return TRUE;
}
/* The names of accounts are the Mac's own business. */
BOOL WINAPI LookupAccountSidW(LPCWSTR system, PSID sid, LPWSTR name, DWORD *name_letters, LPWSTR domain, DWORD *domain_letters, DWORD *use)
{
    (void)system, (void)sid, (void)name, (void)name_letters, (void)domain, (void)domain_letters, (void)use;
    return fails(ERROR_NONE_MAPPED);
}
BOOL WINAPI RevertToSelf(void) { return TRUE; }
