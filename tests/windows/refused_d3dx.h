// The D3DX calls that the kit does not have, the same checks for a 32-bit and a 64-bit program: each one fails, takes as many
// arguments as Microsoft's reference gives it, and leaves no result as it was. A program that tests a result and not the error
// would go to a wild address. Written from the reference, apart from the converter's own list, and every call of that list is here.
#pragma once
namespace refused {

// One sign for an argument: . a value, d a double, p gets a pointer, n gets a DWORD, a gets more than that (its beginning is looked at).
struct Refused { const char *name, *arguments; };
static const Refused ALL[] = {
    {"D3DXSaveVolumeToFileInMemory", "p...."}, {"D3DXSaveVolumeToFileA", "....."}, {"D3DXSaveVolumeToFileW", "....."},
    {"D3DXCreateRenderToSurface", "......p"}, {"D3DXCreateRenderToEnvMap", "......p"},
    {"D3DXFillTexture", "..."}, {"D3DXFillCubeTexture", "..."}, {"D3DXFillVolumeTexture", "..."},
    {"D3DXCreateBox", "....pp"}, {"D3DXCreateSphere", "....pp"}, {"D3DXCreateCylinder", "......pp"}, {"D3DXCreateTeapot", ".pp"},
    {"D3DXCreateTorus", ".....pp"}, {"D3DXCreatePolygon", "...pp"}, {"D3DXCreateTextA", ".....ppa"}, {"D3DXCreateTextW", ".....ppa"},
    {"D3DXCreateMesh", ".....p"}, {"D3DXCreateMeshFVF", ".....p"},
    {"D3DXCreateSkinInfo", "...p"}, {"D3DXCreateSkinInfoFVF", "...p"}, {"D3DXCreateSkinInfoFromBlendedMesh", "...p"},
    {"D3DXLoadMeshFromXA", "...pppnp"}, {"D3DXLoadMeshFromXW", "...pppnp"}, {"D3DXLoadMeshFromXInMemory", "....pppnp"}, {"D3DXLoadMeshFromXResource", ".....pppnp"},
    {"D3DXLoadMeshFromXof", "...pppnp"}, {"D3DXLoadSkinMeshFromXof", "...pppnpp"}, {"D3DXSaveMeshToXA", "......."}, {"D3DXSaveMeshToXW", "......."},
    {"D3DXCleanMesh", "...pap"}, {"D3DXSimplifyMesh", "......p"}, {"D3DXComputeNormals", ".."}, {"D3DXComputeTangent", "......"},
    {"D3DXComputeTangentFrameEx", "..............pp"}, {"D3DXValidMesh", "..p"}, {"D3DXCreateTextureGutterHelper", "....p"},
    {"D3DXCreateEffectFromResourceA", ".......pp"}, {"D3DXCreateEffectFromResourceW", ".......pp"}, {"D3DXCreateEffectFromResourceExA", "........pp"}, {"D3DXCreateEffectFromResourceExW", "........pp"},
    {"D3DXCreateEffectCompiler", ".....pp"}, {"D3DXCreateEffectCompilerFromFileA", "....pp"}, {"D3DXCreateEffectCompilerFromFileW", "....pp"},
    {"D3DXCreateEffectCompilerFromResourceA", ".....pp"}, {"D3DXCreateEffectCompilerFromResourceW", ".....pp"},
    {"D3DXCreateAnimationController", "....p"}, {"D3DXCreateKeyframedAnimationSet", ".d....p"}, {"D3DXCreateCompressedAnimationSet", ".d....p"},
    {"D3DXLoadMeshHierarchyFromXA", ".....pp"}, {"D3DXLoadMeshHierarchyFromXW", ".....pp"}, {"D3DXLoadMeshHierarchyFromXInMemory", "......pp"},
    {"D3DXSaveMeshHierarchyToFileA", "....."}, {"D3DXSaveMeshHierarchyToFileW", "....."},
    {"D3DXGetImageInfoFromResourceA", "..a"}, {"D3DXGetImageInfoFromResourceW", "..a"},
    {"D3DXLoadSurfaceFromResourceA", "........a"}, {"D3DXLoadSurfaceFromResourceW", "........a"}, {"D3DXLoadVolumeFromResourceA", "........a"}, {"D3DXLoadVolumeFromResourceW", "........a"},
    {"D3DXCreateTextureFromResourceA", "...p"}, {"D3DXCreateTextureFromResourceW", "...p"}, {"D3DXCreateTextureFromResourceExA", "............aap"}, {"D3DXCreateTextureFromResourceExW", "............aap"},
    {"D3DXCreateCubeTextureFromResourceA", "...p"}, {"D3DXCreateCubeTextureFromResourceW", "...p"}, {"D3DXCreateCubeTextureFromResourceExA", "...........aap"}, {"D3DXCreateCubeTextureFromResourceExW", "...........aap"},
    {"D3DXCreateVolumeTextureFromResourceA", "...p"}, {"D3DXCreateVolumeTextureFromResourceW", "...p"}, {"D3DXCreateVolumeTextureFromResourceExA", ".............aap"}, {"D3DXCreateVolumeTextureFromResourceExW", ".............aap"},
    {"D3DXDisassembleShader", "...p"}, {"D3DXDisassembleEffect", "..p"}, {"D3DXPreprocessShader", "....pp"}, {"D3DXPreprocessShaderFromFileA", "...pp"}, {"D3DXPreprocessShaderFromFileW", "...pp"},
};
#define MISSING64(name, arguments, first, number, what) #name,
static const char *const LISTED[] = {
#include "../../convert/shared/bridge64_d3dx_missing.inc"
};
#undef MISSING64

static bool equal(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
// `left`: what the call did not take off the stack, or took too much.
#ifdef _WIN64
static int call_it(void *function, const u64 *w, int, int *left)
{
    typedef int (*All)(u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64, u64);
    return *left = 0, ((All)function)(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
}
typedef u64 Word;
#else
__attribute__((noinline)) static int call_it(void *function, const u32 *w, int count, int *left)
{
    int result, moved;
    __asm {
        mov esi, esp
        mov ecx, count
        mov edx, w
    next:
        push dword ptr [edx + ecx * 4 - 4]
        dec ecx
        jnz next
        call function
        mov result, eax
        mov eax, esi
        sub eax, esp
        mov esp, esi
        mov moved, eax
    }
    return *left = moved, result;
}
typedef u32 Word;
#endif

__attribute__((noinline)) static void check()
{
    struct Place { u32 low, high; };
    const u32 RUBBISH = 0x5a5a5a5a;
    void *library = LoadLibraryA("d3dx9_43.dll");
    bool all = library != nullptr;
    for (const char *name : LISTED) {
        bool here = false;
        for (const Refused &one : ALL) here = here || equal(one.name, name);
        if (!here) say(name, false), all = false;
    }
    say("refused: every call of the list is in this test", all);
    for (const Refused &one : ALL) {
        void *function = GetProcAddress(library, one.name);
        Place places[16];
        Word words[17] = {};
        int count = 0, taken = 0, left = 1;
        for (Place &p : places) p.low = p.high = RUBBISH;
        for (; one.arguments[count]; ++count) {
            const char kind = one.arguments[count];
            if (kind != '.' && kind != 'd') words[taken] = (Word)&places[count];
            taken += kind == 'd' && sizeof(Word) == 4 ? 2 : 1;
        }
        const bool failed = function && call_it(function, words, taken, &left) == (int)0x80004001;
        bool cleared = true;
        for (int i = 0; i < count; ++i) {
            const char kind = one.arguments[i];
            const bool result = kind != '.' && kind != 'd', wide = kind == 'p' && sizeof(void *) == 8;
            cleared = cleared && places[i].low == (result ? 0 : RUBBISH) && (kind == 'a' || places[i].high == (wide ? 0 : RUBBISH));
        }
        if (!failed || !cleared || left) say(one.name, false), all = false;
    }
    say("refused: each call fails, with nothing left in its results", all);
}

} // namespace refused
