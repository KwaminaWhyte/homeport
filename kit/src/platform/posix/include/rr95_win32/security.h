/* Security identifiers, from Microsoft's documentation. */
#ifndef RR95_WIN32_SECURITY_H
#define RR95_WIN32_SECURITY_H

RR95_EXTERN_C_BEGIN

typedef void *PSID;
typedef struct _SID_IDENTIFIER_AUTHORITY { BYTE Value[6]; } SID_IDENTIFIER_AUTHORITY, *PSID_IDENTIFIER_AUTHORITY;
typedef struct _SID {
    BYTE Revision, SubAuthorityCount;
    SID_IDENTIFIER_AUTHORITY IdentifierAuthority;
    DWORD SubAuthority[1];
} SID, *PISID;
#define SID_REVISION 1
#define SID_MAX_SUB_AUTHORITIES 15
#define ERROR_NONE_MAPPED 1332L
#define ERROR_INVALID_SID 1337L

BOOL WINAPI IsValidSid(PSID sid);
DWORD WINAPI GetLengthSid(PSID sid);
DWORD WINAPI GetSidLengthRequired(BYTE count);
BOOL WINAPI InitializeSid(PSID sid, PSID_IDENTIFIER_AUTHORITY authority, BYTE count);
BOOL WINAPI CopySid(DWORD size, PSID out, PSID sid);
BOOL WINAPI EqualSid(PSID one, PSID other);
PSID_IDENTIFIER_AUTHORITY WINAPI GetSidIdentifierAuthority(PSID sid);
DWORD *WINAPI GetSidSubAuthority(PSID sid, DWORD index);
BYTE *WINAPI GetSidSubAuthorityCount(PSID sid);
BOOL WINAPI AllocateAndInitializeSid(PSID_IDENTIFIER_AUTHORITY authority, BYTE count, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h, PSID *out);
PVOID WINAPI FreeSid(PSID sid);
BOOL WINAPI ConvertSidToStringSidA(PSID sid, LPSTR *text); /* freed with LocalFree */
BOOL WINAPI ConvertSidToStringSidW(PSID sid, LPWSTR *text);
BOOL WINAPI CheckTokenMembership(HANDLE token, PSID sid, BOOL *member);
BOOL WINAPI LookupAccountSidW(LPCWSTR system, PSID sid, LPWSTR name, DWORD *name_letters, LPWSTR domain, DWORD *domain_letters, DWORD *use);
BOOL WINAPI RevertToSelf(void);

RR95_EXTERN_C_END

#endif
