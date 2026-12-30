// The macros and #includes that a program gives with an effect's text. Each bridge knows how to ask its program's include object.
#ifndef CONVERT_EFFECT_INCLUDES_H
#define CONVERT_EFFECT_INCLUDES_H

#include "../../kit/include_d3d9/d3dx9effect.h"

#include <string>

// `out` is the text with all it includes, `folder` where the file lies that the text is from.
extern bool (*effect_includes)(std::string &out, const std::string &source, const D3DXMACRO *macros, ID3DXInclude *include, const char *folder, std::string &error);

#endif
