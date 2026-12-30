/* What SystemParametersInfo tells of title bars, menus and their fonts. */
#ifndef RR95_WIN32_DESKTOP_H
#define RR95_WIN32_DESKTOP_H

#define SPI_GETICONTITLELOGFONT 0x001F
typedef struct tagNONCLIENTMETRICSA {
    UINT cbSize;
    int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth, iCaptionHeight;
    LOGFONTA lfCaptionFont;
    int iSmCaptionWidth, iSmCaptionHeight;
    LOGFONTA lfSmCaptionFont;
    int iMenuWidth, iMenuHeight;
    LOGFONTA lfMenuFont, lfStatusFont, lfMessageFont;
    int iPaddedBorderWidth; /* only when cbSize counts it */
} NONCLIENTMETRICSA, *LPNONCLIENTMETRICSA;
typedef struct tagNONCLIENTMETRICSW {
    UINT cbSize;
    int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth, iCaptionHeight;
    LOGFONTW lfCaptionFont;
    int iSmCaptionWidth, iSmCaptionHeight;
    LOGFONTW lfSmCaptionFont;
    int iMenuWidth, iMenuHeight;
    LOGFONTW lfMenuFont, lfStatusFont, lfMessageFont;
    int iPaddedBorderWidth; /* only when cbSize counts it */
} NONCLIENTMETRICSW, *LPNONCLIENTMETRICSW;

#endif
