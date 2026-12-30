/* An option of a picture's writer, for a program whose records are laid out for 32 bits. A value below 0 is none. */
#ifndef KIT_GDIPLUS_WIC_QUALITY_H
#define KIT_GDIPLUS_WIC_QUALITY_H
#include <wincodec.h>
void kit_wic_option(IPropertyBag2 *options, const WCHAR *name, double value);
#endif
