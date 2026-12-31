// The states of Direct3D 9 effects by the names that a text gives them (Microsoft: Effect States), and the words for their values.
#ifndef CONVERT_EFFECT_STATES_H
#define CONVERT_EFFECT_STATES_H

#include "../../kit/src/d3dx/effect_fixed.h"

#include <cstdint>

namespace effect_text {
namespace {

struct Choice { const char *name; uint32_t value; };
const Choice BLENDS[] = {{"zero", 1}, {"one", 2}, {"srccolor", 3}, {"invsrccolor", 4}, {"srcalpha", 5}, {"invsrcalpha", 6}, {"destalpha", 7}, {"invdestalpha", 8},
    {"destcolor", 9}, {"invdestcolor", 10}, {"srcalphasat", 11}, {"bothsrcalpha", 12}, {"bothinvsrcalpha", 13}, {"blendfactor", 14}, {"invblendfactor", 15}, {}};
const Choice COMPARES[] = {{"never", 1}, {"less", 2}, {"equal", 3}, {"lessequal", 4}, {"greater", 5}, {"notequal", 6}, {"greaterequal", 7}, {"always", 8}, {}};
const Choice STENCILS[] = {{"keep", 1}, {"zero", 2}, {"replace", 3}, {"incrsat", 4}, {"decrsat", 5}, {"invert", 6}, {"incr", 7}, {"decr", 8}, {}};
const Choice CULLS[] = {{"none", 1}, {"cw", 2}, {"ccw", 3}, {}};
const Choice FILLS[] = {{"point", 1}, {"wireframe", 2}, {"solid", 3}, {}};
const Choice SHADES[] = {{"flat", 1}, {"gouraud", 2}, {"phong", 3}, {}};
const Choice FOGS[] = {{"none", 0}, {"exp", 1}, {"exp2", 2}, {"linear", 3}, {}};
const Choice DEPTH_BUFFERS[] = {{"usew", 2}, {}};
const Choice BLEND_OPS[] = {{"add", 1}, {"subtract", 2}, {"revsubtract", 3}, {"min", 4}, {"max", 5}, {}};
const Choice CHANNELS[] = {{"red", 1}, {"green", 2}, {"blue", 4}, {"alpha", 8}, {}};
const Choice SOURCES[] = {{"material", 0}, {"color1", 1}, {"color2", 2}, {}};
const Choice VERTEX_BLENDS[] = {{"disable", 0}, {"1weights", 1}, {"2weights", 2}, {"3weights", 3}, {"tweening", 255}, {"0weights", 256}, {}};
const Choice CLIP_PLANES[] = {{"clipplane0", 1}, {"clipplane1", 2}, {"clipplane2", 4}, {"clipplane3", 8}, {"clipplane4", 16}, {"clipplane5", 32}, {}};
const Choice COORDINATES[] = {{"coord0", 1}, {"u", 1}, {"coord1", 2}, {"v", 2}, {"coord2", 4}, {"w", 4}, {"coord3", 8}, {}};
const Choice EDGES[] = {{"discrete", 0}, {"continuous", 1}, {}};
const Choice DEGREES[] = {{"linear", 1}, {"quadratic", 2}, {"cubic", 3}, {"quintic", 5}, {}};
const Choice ADDRESSINGS[] = {{"wrap", 1}, {"mirror", 2}, {"clamp", 3}, {"border", 4}, {"mirroronce", 5}, {}};
const Choice FILTERS[] = {{"none", 0}, {"point", 1}, {"linear", 2}, {"anisotropic", 3}, {"pyramidalquad", 6}, {"gaussianquad", 7}, {}};
const Choice STAGE_OPS[] = {{"disable", 1}, {"selectarg1", 2}, {"selectarg2", 3}, {"modulate", 4}, {"modulate2x", 5}, {"modulate4x", 6}, {"add", 7}, {"addsigned", 8}, {"addsigned2x", 9},
    {"subtract", 10}, {"addsmooth", 11}, {"blenddiffusealpha", 12}, {"blendtexturealpha", 13}, {"blendfactoralpha", 14}, {"blendtexturealphapm", 15}, {"blendcurrentalpha", 16},
    {"premodulate", 17}, {"modulatealpha_addcolor", 18}, {"modulatecolor_addalpha", 19}, {"modulateinvalpha_addcolor", 20}, {"modulateinvcolor_addalpha", 21}, {"bumpenvmap", 22},
    {"bumpenvmapluminance", 23}, {"dotproduct3", 24}, {"multiplyadd", 25}, {"lerp", 26}, {}};
const Choice STAGE_ARGUMENTS[] = {{"diffuse", 0}, {"current", 1}, {"texture", 2}, {"tfactor", 3}, {"specular", 4}, {"temp", 5}, {"constant", 6}, {"complement", 0x10}, {"alphareplicate", 0x20}, {}};
const Choice PLACES[] = {{"passthru", 0}, {"cameraspacenormal", 0x10000}, {"cameraspaceposition", 0x20000}, {"cameraspacereflectionvector", 0x30000}, {"spheremap", 0x40000}, {}};
const Choice TRANSFORMS[] = {{"disable", 0}, {"count1", 1}, {"count2", 2}, {"count3", 3}, {"count4", 4}, {"projected", 256}, {}};
const Choice PLAIN[] = {{}};

struct State { const char *name; const Choice *choices; bool number; };
// In the order of their numbers in a compiled effect.
const State STATES[] = {{"zenable", DEPTH_BUFFERS, false}, {"fillmode", FILLS, false}, {"shademode", SHADES, false}, {"zwriteenable", PLAIN, false}, {"alphatestenable", PLAIN, false},
    {"lastpixel", PLAIN, false}, {"srcblend", BLENDS, false}, {"destblend", BLENDS, false}, {"cullmode", CULLS, false}, {"zfunc", COMPARES, false}, {"alpharef", PLAIN, false},
    {"alphafunc", COMPARES, false}, {"ditherenable", PLAIN, false}, {"alphablendenable", PLAIN, false}, {"fogenable", PLAIN, false}, {"specularenable", PLAIN, false},
    {"fogcolor", PLAIN, false}, {"fogtablemode", FOGS, false}, {"fogstart", PLAIN, true}, {"fogend", PLAIN, true}, {"fogdensity", PLAIN, true}, {"rangefogenable", PLAIN, false},
    {"stencilenable", PLAIN, false}, {"stencilfail", STENCILS, false}, {"stencilzfail", STENCILS, false}, {"stencilpass", STENCILS, false}, {"stencilfunc", COMPARES, false},
    {"stencilref", PLAIN, false}, {"stencilmask", PLAIN, false}, {"stencilwritemask", PLAIN, false}, {"texturefactor", PLAIN, false},
    {"wrap0", COORDINATES, false}, {"wrap1", COORDINATES, false}, {"wrap2", COORDINATES, false}, {"wrap3", COORDINATES, false}, {"wrap4", COORDINATES, false}, {"wrap5", COORDINATES, false}, {"wrap6", COORDINATES, false}, {"wrap7", COORDINATES, false},
    {"wrap8", COORDINATES, false}, {"wrap9", COORDINATES, false}, {"wrap10", COORDINATES, false}, {"wrap11", COORDINATES, false}, {"wrap12", COORDINATES, false}, {"wrap13", COORDINATES, false}, {"wrap14", COORDINATES, false}, {"wrap15", COORDINATES, false},
    {"clipping", PLAIN, false}, {"lighting", PLAIN, false}, {"ambient", PLAIN, false}, {"fogvertexmode", FOGS, false}, {"colorvertex", PLAIN, false}, {"localviewer", PLAIN, false},
    {"normalizenormals", PLAIN, false}, {"diffusematerialsource", SOURCES, false}, {"specularmaterialsource", SOURCES, false}, {"ambientmaterialsource", SOURCES, false},
    {"emissivematerialsource", SOURCES, false}, {"vertexblend", VERTEX_BLENDS, false}, {"clipplaneenable", CLIP_PLANES, false}, {"pointsize", PLAIN, true}, {"pointsize_min", PLAIN, true},
    {"pointspriteenable", PLAIN, false}, {"pointscaleenable", PLAIN, false}, {"pointscale_a", PLAIN, true}, {"pointscale_b", PLAIN, true}, {"pointscale_c", PLAIN, true},
    {"multisampleantialias", PLAIN, false}, {"multisamplemask", PLAIN, false}, {"patchedgestyle", EDGES, false}, {"debugmonitortoken", PLAIN, false}, {"pointsize_max", PLAIN, true},
    {"indexedvertexblendenable", PLAIN, false}, {"colorwriteenable", CHANNELS, false}, {"tweenfactor", PLAIN, true}, {"blendop", BLEND_OPS, false}, {"positiondegree", DEGREES, false},
    {"normaldegree", DEGREES, false}, {"scissortestenable", PLAIN, false}, {"slopescaledepthbias", PLAIN, true}, {"antialiasedlineenable", PLAIN, false},
    {"mintessellationlevel", PLAIN, true}, {"maxtessellationlevel", PLAIN, true}, {"adaptivetess_x", PLAIN, true}, {"adaptivetess_y", PLAIN, true}, {"adaptivetess_z", PLAIN, true},
    {"adaptivetess_w", PLAIN, true}, {"enableadaptivetessellation", PLAIN, false}, {"twosidedstencilmode", PLAIN, false}, {"ccw_stencilfail", STENCILS, false},
    {"ccw_stencilzfail", STENCILS, false}, {"ccw_stencilpass", STENCILS, false}, {"ccw_stencilfunc", COMPARES, false}, {"colorwriteenable1", CHANNELS, false},
    {"colorwriteenable2", CHANNELS, false}, {"colorwriteenable3", CHANNELS, false}, {"blendfactor", PLAIN, false}, {"srgbwriteenable", PLAIN, false}, {"depthbias", PLAIN, true},
    {"separatealphablendenable", PLAIN, false}, {"srcblendalpha", BLENDS, false}, {"destblendalpha", BLENDS, false}, {"blendopalpha", BLEND_OPS, false}};
static_assert(sizeof STATES / sizeof *STATES == 103, "as many as effect_draw.cpp has");

// Of a texture stage, whose number stands behind the name: they follow the others.
const State STAGE_STATES[] = {{"colorop", STAGE_OPS, false}, {"colorarg1", STAGE_ARGUMENTS, false}, {"colorarg2", STAGE_ARGUMENTS, false}, {"alphaop", STAGE_OPS, false},
    {"alphaarg1", STAGE_ARGUMENTS, false}, {"alphaarg2", STAGE_ARGUMENTS, false}, {"bumpenvmat00", PLAIN, true}, {"bumpenvmat01", PLAIN, true}, {"bumpenvmat10", PLAIN, true},
    {"bumpenvmat11", PLAIN, true}, {"texcoordindex", PLACES, false}, {"bumpenvlscale", PLAIN, true}, {"bumpenvloffset", PLAIN, true}, {"texturetransformflags", TRANSFORMS, false},
    {"colorarg0", STAGE_ARGUMENTS, false}, {"alphaarg0", STAGE_ARGUMENTS, false}, {"resultarg", STAGE_ARGUMENTS, false}, {"constant", PLAIN, false}};
static_assert(sizeof STAGE_STATES / sizeof *STAGE_STATES == 18, "as many as effect_draw.cpp has");

// Of a sampler: they follow its texture.
enum : uint32_t { SET_VERTEX_SHADER = 146, SET_PIXEL_SHADER = 147, SET_STAGE = sizeof STATES / sizeof *STATES, SET_SAMPLER_TEXTURE = 164 };
const State SAMPLER_STATES[] = {{"addressu", ADDRESSINGS, false}, {"addressv", ADDRESSINGS, false}, {"addressw", ADDRESSINGS, false}, {"bordercolor", PLAIN, false},
    {"magfilter", FILTERS, false}, {"minfilter", FILTERS, false}, {"mipfilter", FILTERS, false}, {"mipmaplodbias", PLAIN, true}, {"maxmiplevel", PLAIN, false},
    {"maxanisotropy", PLAIN, false}, {"srgbtexture", PLAIN, false}, {"elementindex", PLAIN, false}, {"dmapoffset", PLAIN, false}};

// Lights, materials, transforms and constants. Their numbers are the kit's own. A single number has the choices of a state; others
// have the type of their value, and without one the text's own value tells it. `most` is the largest index.
const Choice LIGHTS[] = {{"point", 1}, {"spot", 2}, {"directional", 3}, {}};
struct Fixed { const char *name; uint32_t operation; const char *type; uint32_t most; };
const Fixed FIXED[] = {{"lighttype", KIT_FX_LIGHT_TYPE, "int", 0xffff}, {"lightdiffuse", KIT_FX_LIGHT_DIFFUSE, "float4", 0xffff}, {"lightspecular", KIT_FX_LIGHT_SPECULAR, "float4", 0xffff},
    {"lightambient", KIT_FX_LIGHT_AMBIENT, "float4", 0xffff}, {"lightposition", KIT_FX_LIGHT_POSITION, "float3", 0xffff}, {"lightdirection", KIT_FX_LIGHT_DIRECTION, "float3", 0xffff},
    {"lightrange", KIT_FX_LIGHT_RANGE, "float", 0xffff}, {"lightfalloff", KIT_FX_LIGHT_FALLOFF, "float", 0xffff}, {"lightattenuation0", KIT_FX_LIGHT_ATTENUATION0, "float", 0xffff},
    {"lightattenuation1", KIT_FX_LIGHT_ATTENUATION1, "float", 0xffff}, {"lightattenuation2", KIT_FX_LIGHT_ATTENUATION2, "float", 0xffff}, {"lighttheta", KIT_FX_LIGHT_THETA, "float", 0xffff},
    {"lightphi", KIT_FX_LIGHT_PHI, "float", 0xffff}, {"lightenable", KIT_FX_LIGHT_ENABLE, "bool", 0xffff}, {"materialdiffuse", KIT_FX_MATERIAL_DIFFUSE, "float4", 0},
    {"materialambient", KIT_FX_MATERIAL_AMBIENT, "float4", 0}, {"materialspecular", KIT_FX_MATERIAL_SPECULAR, "float4", 0}, {"materialemissive", KIT_FX_MATERIAL_EMISSIVE, "float4", 0},
    {"materialpower", KIT_FX_MATERIAL_POWER, "float", 0}, {"patchsegments", KIT_FX_PATCH_SEGMENTS, "float", 0}, {"worldtransform", KIT_FX_WORLD, "float4x4", 255},
    {"viewtransform", KIT_FX_VIEW, "float4x4", 0}, {"projectiontransform", KIT_FX_PROJECTION, "float4x4", 0}, {"texturetransform", KIT_FX_TEXTURE_TRANSFORM, "float4x4", 7},
    {"sampler", KIT_FX_SAMPLER, "", 15}, {"vertexshaderconstant", KIT_FX_VERTEX_FLOATS, "float", 255}, {"vertexshaderconstantf", KIT_FX_VERTEX_FLOATS, "float", 255},
    {"vertexshaderconstant1", KIT_FX_VERTEX_FLOATS, "float4", 255}, {"vertexshaderconstant2", KIT_FX_VERTEX_FLOATS, "float4x2", 255}, {"vertexshaderconstant3", KIT_FX_VERTEX_FLOATS, "float4x3", 255},
    {"vertexshaderconstant4", KIT_FX_VERTEX_FLOATS, "float4x4", 255}, {"vertexshaderconstanti", KIT_FX_VERTEX_INTS, "int", 15}, {"vertexshaderconstantb", KIT_FX_VERTEX_BOOLS, "bool", 15},
    {"pixelshaderconstant", KIT_FX_PIXEL_FLOATS, "float", 223}, {"pixelshaderconstantf", KIT_FX_PIXEL_FLOATS, "float", 223}, {"pixelshaderconstant1", KIT_FX_PIXEL_FLOATS, "float4", 223},
    {"pixelshaderconstant2", KIT_FX_PIXEL_FLOATS, "float4x2", 223}, {"pixelshaderconstant3", KIT_FX_PIXEL_FLOATS, "float4x3", 223}, {"pixelshaderconstant4", KIT_FX_PIXEL_FLOATS, "float4x4", 223},
    {"pixelshaderconstanti", KIT_FX_PIXEL_INTS, "int", 15}, {"pixelshaderconstantb", KIT_FX_PIXEL_BOOLS, "bool", 15}};

}
}

#endif
