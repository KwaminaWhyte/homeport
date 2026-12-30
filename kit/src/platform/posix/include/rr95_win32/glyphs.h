/* Fonts as outlines: their measures, single glyphs, and which fonts there are. */
#ifndef KIT_WIN32_GLYPHS_H
#define KIT_WIN32_GLYPHS_H

#include "gdi.h"
#include "wide.h"

RR95_EXTERN_C_BEGIN

typedef struct tagTEXTMETRICW {
    LONG tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading, tmAveCharWidth, tmMaxCharWidth, tmWeight, tmOverhang;
    LONG tmDigitizedAspectX, tmDigitizedAspectY;
    WCHAR tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar;
    BYTE tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet;
} TEXTMETRICW, *PTEXTMETRICW, *LPTEXTMETRICW;

typedef struct tagPANOSE {
    BYTE bFamilyType, bSerifStyle, bWeight, bProportion, bContrast, bStrokeVariation, bArmStyle, bLetterform, bMidline, bXHeight;
} PANOSE, *LPPANOSE;

/* The four texts at the end are given by how far from the start of the structure they lie. */
#define RR95_OUTLINE_METRICS(suffix) \
    typedef struct _OUTLINETEXTMETRIC##suffix { \
        UINT otmSize; \
        TEXTMETRIC##suffix otmTextMetrics; \
        BYTE otmFiller; \
        PANOSE otmPanoseNumber; \
        UINT otmfsSelection, otmfsType; \
        int otmsCharSlopeRise, otmsCharSlopeRun, otmItalicAngle; \
        UINT otmEMSquare; \
        int otmAscent, otmDescent; \
        UINT otmLineGap, otmsCapEmHeight, otmsXHeight; \
        RECT otmrcFontBox; \
        int otmMacAscent, otmMacDescent; \
        UINT otmMacLineGap, otmusMinimumPPEM; \
        POINT otmptSubscriptSize, otmptSubscriptOffset, otmptSuperscriptSize, otmptSuperscriptOffset; \
        UINT otmsStrikeoutSize; \
        int otmsStrikeoutPosition, otmsUnderscoreSize, otmsUnderscorePosition; \
        PSTR otmpFamilyName, otmpFaceName, otmpStyleName, otmpFullName; \
    } OUTLINETEXTMETRIC##suffix, *POUTLINETEXTMETRIC##suffix, *LPOUTLINETEXTMETRIC##suffix
RR95_OUTLINE_METRICS(A);
RR95_OUTLINE_METRICS(W);
UINT WINAPI GetOutlineTextMetricsA(HDC dc, UINT size, LPOUTLINETEXTMETRICA out);
UINT WINAPI GetOutlineTextMetricsW(HDC dc, UINT size, LPOUTLINETEXTMETRICW out);

typedef struct _GLYPHMETRICS {
    UINT gmBlackBoxX, gmBlackBoxY;
    POINT gmptGlyphOrigin;
    short gmCellIncX, gmCellIncY;
} GLYPHMETRICS, *LPGLYPHMETRICS;
typedef struct _FIXED {
    WORD fract;
    short value;
} FIXED;
typedef struct _MAT2 {
    FIXED eM11, eM12, eM21, eM22;
} MAT2, *LPMAT2;
typedef struct tagPOINTFX {
    FIXED x, y;
} POINTFX, *LPPOINTFX;
typedef struct tagTTPOLYCURVE {
    WORD wType, cpfx;
    POINTFX apfx[1];
} TTPOLYCURVE, *LPTTPOLYCURVE;
typedef struct tagTTPOLYGONHEADER {
    DWORD cb, dwType;
    POINTFX pfxStart;
} TTPOLYGONHEADER, *LPTTPOLYGONHEADER;
#define TT_POLYGON_TYPE 24
#define TT_PRIM_LINE 1
#define GGO_METRICS 0
#define GGO_BITMAP 1
#define GGO_NATIVE 2
#define GGO_GRAY2_BITMAP 4
#define GGO_GRAY4_BITMAP 5
#define GGO_GRAY8_BITMAP 6
#define GGO_GLYPH_INDEX 0x0080
#define GGO_UNHINTED 0x0100
DWORD WINAPI GetGlyphOutlineA(HDC dc, UINT character, UINT format, LPGLYPHMETRICS metrics, DWORD size, LPVOID out, const MAT2 *matrix);
DWORD WINAPI GetGlyphOutlineW(HDC dc, UINT character, UINT format, LPGLYPHMETRICS metrics, DWORD size, LPVOID out, const MAT2 *matrix);

#define GGI_MARK_NONEXISTING_GLYPHS 1
DWORD WINAPI GetGlyphIndicesA(HDC dc, LPCSTR text, int count, LPWORD glyphs, DWORD flags);
DWORD WINAPI GetGlyphIndicesW(HDC dc, LPCWSTR text, int count, LPWORD glyphs, DWORD flags);

typedef struct _ABC {
    int abcA;
    UINT abcB;
    int abcC;
} ABC, *LPABC;
BOOL WINAPI GetCharABCWidthsA(HDC dc, UINT first, UINT last, LPABC out);
BOOL WINAPI GetCharABCWidthsW(HDC dc, UINT first, UINT last, LPABC out);
BOOL WINAPI GetCharABCWidthsI(HDC dc, UINT first, UINT count, LPWORD glyphs, LPABC out);
#define GCP_ERROR 0

typedef struct tagENUMLOGFONTEXA {
    LOGFONTA elfLogFont;
    BYTE elfFullName[64], elfStyle[32], elfScript[32];
} ENUMLOGFONTEXA, *LPENUMLOGFONTEXA;
typedef struct tagENUMLOGFONTEXW {
    LOGFONTW elfLogFont;
    WCHAR elfFullName[64], elfStyle[32], elfScript[32];
} ENUMLOGFONTEXW, *LPENUMLOGFONTEXW;
typedef struct tagFONTSIGNATURE {
    DWORD fsUsb[4], fsCsb[2];
} FONTSIGNATURE, *LPFONTSIGNATURE;
#define RR95_NEW_METRICS(suffix) \
    typedef struct tagNEWTEXTMETRICEX##suffix { \
        TEXTMETRIC##suffix ntmTm; /* on Windows the next three belong to a structure of their own */ \
        DWORD ntmFlags; \
        UINT ntmSizeEM, ntmCellHeight, ntmAvgWidth; \
        FONTSIGNATURE ntmFontSig; \
    } NEWTEXTMETRICEX##suffix
RR95_NEW_METRICS(A);
RR95_NEW_METRICS(W);
#define TRUETYPE_FONTTYPE 4
typedef int (CALLBACK *FONTENUMPROCW)(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM);
int WINAPI EnumFontFamiliesExA(HDC dc, LPLOGFONTA wanted, FONTENUMPROCA proc, LPARAM lparam, DWORD flags);
int WINAPI EnumFontFamiliesExW(HDC dc, LPLOGFONTW wanted, FONTENUMPROCW proc, LPARAM lparam, DWORD flags);
int WINAPI EnumFontFamiliesW(HDC dc, LPCWSTR family, FONTENUMPROCW proc, LPARAM lparam);

int WINAPI AddFontResourceW(LPCWSTR path);
int WINAPI AddFontResourceExW(LPCWSTR path, DWORD flags, PVOID reserved);
BOOL WINAPI RemoveFontResourceW(LPCWSTR path);
BOOL WINAPI RemoveFontResourceExW(LPCWSTR path, DWORD flags, PVOID reserved);
BOOL WINAPI GetFontResourceInfoW(LPCWSTR path, LPDWORD size, LPVOID out, DWORD kind);

BOOL WINAPI GetTextMetricsW(HDC dc, LPTEXTMETRICW out);
BOOL WINAPI ExtTextOutW(HDC dc, int x, int y, UINT options, const RECT *rect, LPCWSTR text, UINT length, const INT *dx);
BOOL WINAPI GetTextExtentPointW(HDC dc, LPCWSTR text, int length, LPSIZE size);
BOOL WINAPI GetTextExtentExPointA(HDC dc, LPCSTR text, int length, int most, LPINT fit, LPINT ends, LPSIZE size);
BOOL WINAPI GetTextExtentExPointW(HDC dc, LPCWSTR text, int length, int most, LPINT fit, LPINT ends, LPSIZE size);
BOOL WINAPI GetDCOrgEx(HDC dc, LPPOINT out);
LONG WINAPI TabbedTextOutA(HDC dc, int x, int y, LPCSTR text, int length, int stops, const INT *stop, int origin);
DWORD WINAPI GetTabbedTextExtentA(HDC dc, LPCSTR text, int length, int stops, const INT *stop);

RR95_EXTERN_C_END

#endif
