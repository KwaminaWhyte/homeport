/* D3DX families the porting kit does not provide, reported by name with E_NOTIMPL. */
#include "bridge_d3d9.h"
#include "bridge_d3d9_d3dx.h"

#include <cstdio>
#include <cstring>

/* D3DX families the kit does not provide: report the gap and fail with E_NOTIMPL (the standard "not
 * implemented" HRESULT) instead of succeeding silently. Other D3DX entry points stay out of the bridge;
 * the converter stops at the first call with a message naming the function and library. */
void tell_unsupported(const char *name, const char *what)
{
    static const char *said[64];
    for (const char *s : said) if (s && !std::strcmp(s, name)) return;
    for (const char *&s : said) if (!s) { s = name; break; }
    std::fprintf(stderr, "D3DX9: %s is not implemented by the porting kit (%s)\n", name, what);
}
template <int Args, int OutArg> void unsupported(Cpu *c, const char *name, const char *what)
{
    if (OutArg >= 0 && argument(c, OutArg)) M32(argument(c, OutArg)) = 0;
    tell_unsupported(name, what);
    finish(c, static_cast<uint32_t>(E_NOTIMPL), Args);
}
void bridge_D3DXCreateFontA(Cpu *c) { unsupported<12, 11>(c, "D3DXCreateFontA", "ID3DXFont is not implemented"); }
void bridge_D3DXCreateFontW(Cpu *c) { unsupported<12, 11>(c, "D3DXCreateFontW", "ID3DXFont is not implemented"); }
void bridge_D3DXCreateFontIndirectA(Cpu *c) { unsupported<3, 2>(c, "D3DXCreateFontIndirectA", "ID3DXFont is not implemented"); }
void bridge_D3DXCreateFontIndirectW(Cpu *c) { unsupported<3, 2>(c, "D3DXCreateFontIndirectW", "ID3DXFont is not implemented"); }
void bridge_D3DXCreateSprite(Cpu *c) { unsupported<2, 1>(c, "D3DXCreateSprite", "ID3DXSprite is not implemented"); }
void bridge_D3DXCreateLine(Cpu *c) { unsupported<2, 1>(c, "D3DXCreateLine", "ID3DXLine is not implemented"); }
void bridge_D3DXSaveVolumeToFileInMemory(Cpu *c) { unsupported<5, 0>(c, "D3DXSaveVolumeToFileInMemory", "volume textures are not saved"); }
void bridge_D3DXSaveVolumeToFileA(Cpu *c) { unsupported<5, -1>(c, "D3DXSaveVolumeToFileA", "volume textures are not saved"); }
void bridge_D3DXSaveVolumeToFileW(Cpu *c) { unsupported<5, -1>(c, "D3DXSaveVolumeToFileW", "volume textures are not saved"); }
void bridge_D3DXCreateRenderToSurface(Cpu *c) { unsupported<7, 6>(c, "D3DXCreateRenderToSurface", "ID3DXRenderToSurface is not implemented"); }
void bridge_D3DXCreateRenderToEnvMap(Cpu *c) { unsupported<7, 6>(c, "D3DXCreateRenderToEnvMap", "ID3DXRenderToEnvMap is not implemented"); }
void bridge_D3DXFillTexture(Cpu *c) { unsupported<3, -1>(c, "D3DXFillTexture", "callback texture fills are not implemented"); }
void bridge_D3DXFillCubeTexture(Cpu *c) { unsupported<3, -1>(c, "D3DXFillCubeTexture", "callback texture fills are not implemented"); }
void bridge_D3DXFillVolumeTexture(Cpu *c) { unsupported<3, -1>(c, "D3DXFillVolumeTexture", "callback texture fills are not implemented"); }
void bridge_D3DXCheckTextureRequirements(Cpu *c) { unsupported<7, -1>(c, "D3DXCheckTextureRequirements", "texture size/format checking is not implemented"); }
void bridge_D3DXCheckCubeTextureRequirements(Cpu *c) { unsupported<6, -1>(c, "D3DXCheckCubeTextureRequirements", "texture size/format checking is not implemented"); }
void bridge_D3DXCheckVolumeTextureRequirements(Cpu *c) { unsupported<8, -1>(c, "D3DXCheckVolumeTextureRequirements", "texture size/format checking is not implemented"); }
/* Mesh creation and .x loading. */
void bridge_D3DXCreateBox(Cpu *c) { unsupported<6, 4>(c, "D3DXCreateBox", "D3DX meshes are not implemented"); }
void bridge_D3DXCreateSphere(Cpu *c) { unsupported<6, 4>(c, "D3DXCreateSphere", "D3DX meshes are not implemented"); }
void bridge_D3DXCreateCylinder(Cpu *c) { unsupported<8, 6>(c, "D3DXCreateCylinder", "D3DX meshes are not implemented"); }
void bridge_D3DXCreateTeapot(Cpu *c) { unsupported<3, 1>(c, "D3DXCreateTeapot", "D3DX meshes are not implemented"); }
void bridge_D3DXCreateTorus(Cpu *c) { unsupported<7, 5>(c, "D3DXCreateTorus", "D3DX meshes are not implemented"); }
void bridge_D3DXCreatePolygon(Cpu *c) { unsupported<5, 3>(c, "D3DXCreatePolygon", "D3DX meshes are not implemented"); }
void bridge_D3DXCreateTextA(Cpu *c) { unsupported<8, 5>(c, "D3DXCreateTextA", "D3DX text meshes are not implemented"); }
void bridge_D3DXCreateTextW(Cpu *c) { unsupported<8, 5>(c, "D3DXCreateTextW", "D3DX text meshes are not implemented"); }
void bridge_D3DXCreateMesh(Cpu *c) { unsupported<6, 5>(c, "D3DXCreateMesh", "ID3DXMesh is not implemented"); }
void bridge_D3DXCreateMeshFVF(Cpu *c) { unsupported<6, 5>(c, "D3DXCreateMeshFVF", "ID3DXMesh is not implemented"); }
void bridge_D3DXCreateSkinInfo(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateSkinInfo", "ID3DXSkinInfo is not implemented"); }
void bridge_D3DXCreateSkinInfoFVF(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateSkinInfoFVF", "ID3DXSkinInfo is not implemented"); }
void bridge_D3DXCreateSkinInfoFromBlendedMesh(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateSkinInfoFromBlendedMesh", "ID3DXSkinInfo is not implemented"); }
void bridge_D3DXLoadMeshFromXA(Cpu *c) { unsupported<8, 7>(c, "D3DXLoadMeshFromXA", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXLoadMeshFromXW(Cpu *c) { unsupported<8, 7>(c, "D3DXLoadMeshFromXW", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXLoadMeshFromXInMemory(Cpu *c) { unsupported<9, 7>(c, "D3DXLoadMeshFromXInMemory", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXLoadMeshFromXResource(Cpu *c) { unsupported<10, 5>(c, "D3DXLoadMeshFromXResource", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXLoadMeshFromXof(Cpu *c) { unsupported<8, 2>(c, "D3DXLoadMeshFromXof", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXLoadSkinMeshFromXof(Cpu *c) { unsupported<8, -1>(c, "D3DXLoadSkinMeshFromXof", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXSaveMeshToXA(Cpu *c) { unsupported<7, -1>(c, "D3DXSaveMeshToXA", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXSaveMeshToXW(Cpu *c) { unsupported<7, -1>(c, "D3DXSaveMeshToXW", "D3DX .x mesh files are not implemented"); }
void bridge_D3DXCleanMesh(Cpu *c) { unsupported<6, 4>(c, "D3DXCleanMesh", "mesh processing is not implemented"); }
void bridge_D3DXSimplifyMesh(Cpu *c) { unsupported<7, 5>(c, "D3DXSimplifyMesh", "mesh processing is not implemented"); }
void bridge_D3DXComputeNormals(Cpu *c) { unsupported<2, -1>(c, "D3DXComputeNormals", "mesh processing is not implemented"); }
void bridge_D3DXComputeTangent(Cpu *c) { unsupported<6, -1>(c, "D3DXComputeTangent", "mesh processing is not implemented"); }
void bridge_D3DXComputeTangentFrameEx(Cpu *c) { unsupported<16, 14>(c, "D3DXComputeTangentFrameEx", "mesh processing is not implemented"); }
void bridge_D3DXValidMesh(Cpu *c) { unsupported<3, -1>(c, "D3DXValidMesh", "mesh processing is not implemented"); }
void bridge_D3DXCreateBuffer(Cpu *c) { unsupported<2, 1>(c, "D3DXCreateBuffer", "D3DX buffer creation is not implemented"); }
void bridge_D3DXCreateTextureGutterHelper(Cpu *c) { unsupported<5, 4>(c, "D3DXCreateTextureGutterHelper", "gutter helpers are not implemented"); }
/* Effects (.fx). */
void bridge_D3DXCreateEffectPool(Cpu *c) { unsupported<1, 0>(c, "D3DXCreateEffectPool", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffect(Cpu *c) { unsupported<9, 7>(c, "D3DXCreateEffect", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectEx(Cpu *c) { unsupported<10, 8>(c, "D3DXCreateEffectEx", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromFileA(Cpu *c) { unsupported<8, 6>(c, "D3DXCreateEffectFromFileA", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromFileW(Cpu *c) { unsupported<8, 6>(c, "D3DXCreateEffectFromFileW", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromFileExA(Cpu *c) { unsupported<9, 7>(c, "D3DXCreateEffectFromFileExA", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromFileExW(Cpu *c) { unsupported<9, 7>(c, "D3DXCreateEffectFromFileExW", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromResourceA(Cpu *c) { unsupported<9, 7>(c, "D3DXCreateEffectFromResourceA", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromResourceW(Cpu *c) { unsupported<9, 7>(c, "D3DXCreateEffectFromResourceW", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromResourceExA(Cpu *c) { unsupported<10, 8>(c, "D3DXCreateEffectFromResourceExA", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectFromResourceExW(Cpu *c) { unsupported<10, 8>(c, "D3DXCreateEffectFromResourceExW", "D3DX effects are not implemented"); }
void bridge_D3DXCreateEffectCompiler(Cpu *c) { unsupported<7, 5>(c, "D3DXCreateEffectCompiler", "ID3DXEffectCompiler is not implemented"); }
void bridge_D3DXCreateEffectCompilerFromFileA(Cpu *c) { unsupported<6, 4>(c, "D3DXCreateEffectCompilerFromFileA", "ID3DXEffectCompiler is not implemented"); }
void bridge_D3DXCreateEffectCompilerFromFileW(Cpu *c) { unsupported<6, 4>(c, "D3DXCreateEffectCompilerFromFileW", "ID3DXEffectCompiler is not implemented"); }
void bridge_D3DXCreateEffectCompilerFromResourceA(Cpu *c) { unsupported<7, 5>(c, "D3DXCreateEffectCompilerFromResourceA", "ID3DXEffectCompiler is not implemented"); }
void bridge_D3DXCreateEffectCompilerFromResourceW(Cpu *c) { unsupported<7, 5>(c, "D3DXCreateEffectCompilerFromResourceW", "ID3DXEffectCompiler is not implemented"); }
/* Animation. */
void bridge_D3DXCreateAnimationController(Cpu *c) { unsupported<5, 4>(c, "D3DXCreateAnimationController", "ID3DXAnimationController is not implemented"); }
void bridge_D3DXCreateKeyframedAnimationSet(Cpu *c) { unsupported<7, 6>(c, "D3DXCreateKeyframedAnimationSet", "D3DX animation sets are not implemented"); }
void bridge_D3DXCreateCompressedAnimationSet(Cpu *c) { unsupported<7, 6>(c, "D3DXCreateCompressedAnimationSet", "D3DX animation sets are not implemented"); }
void bridge_D3DXLoadMeshHierarchyFromXA(Cpu *c) { unsupported<7, 5>(c, "D3DXLoadMeshHierarchyFromXA", "D3DX animation hierarchies are not implemented"); }
void bridge_D3DXLoadMeshHierarchyFromXW(Cpu *c) { unsupported<7, 5>(c, "D3DXLoadMeshHierarchyFromXW", "D3DX animation hierarchies are not implemented"); }
void bridge_D3DXLoadMeshHierarchyFromXInMemory(Cpu *c) { unsupported<8, 6>(c, "D3DXLoadMeshHierarchyFromXInMemory", "D3DX animation hierarchies are not implemented"); }
void bridge_D3DXSaveMeshHierarchyToFileA(Cpu *c) { unsupported<5, -1>(c, "D3DXSaveMeshHierarchyToFileA", "D3DX animation hierarchies are not implemented"); }
void bridge_D3DXSaveMeshHierarchyToFileW(Cpu *c) { unsupported<5, -1>(c, "D3DXSaveMeshHierarchyToFileW", "D3DX animation hierarchies are not implemented"); }
/* Resource loaders and shader assembler. */
void bridge_D3DXGetImageInfoFromResourceA(Cpu *c) { unsupported<3, 2>(c, "D3DXGetImageInfoFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXGetImageInfoFromResourceW(Cpu *c) { unsupported<3, 2>(c, "D3DXGetImageInfoFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXLoadSurfaceFromResourceA(Cpu *c) { unsupported<9, -1>(c, "D3DXLoadSurfaceFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXLoadSurfaceFromResourceW(Cpu *c) { unsupported<9, -1>(c, "D3DXLoadSurfaceFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXLoadVolumeFromResourceA(Cpu *c) { unsupported<9, -1>(c, "D3DXLoadVolumeFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXLoadVolumeFromResourceW(Cpu *c) { unsupported<9, -1>(c, "D3DXLoadVolumeFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateTextureFromResourceA(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateTextureFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateTextureFromResourceW(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateTextureFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateTextureFromResourceExA(Cpu *c) { unsupported<15, 14>(c, "D3DXCreateTextureFromResourceExA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateTextureFromResourceExW(Cpu *c) { unsupported<15, 14>(c, "D3DXCreateTextureFromResourceExW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateCubeTextureFromResourceA(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateCubeTextureFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateCubeTextureFromResourceW(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateCubeTextureFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateCubeTextureFromResourceExA(Cpu *c) { unsupported<14, 13>(c, "D3DXCreateCubeTextureFromResourceExA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateCubeTextureFromResourceExW(Cpu *c) { unsupported<14, 13>(c, "D3DXCreateCubeTextureFromResourceExW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateVolumeTextureFromResourceA(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateVolumeTextureFromResourceA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateVolumeTextureFromResourceW(Cpu *c) { unsupported<4, 3>(c, "D3DXCreateVolumeTextureFromResourceW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateVolumeTextureFromResourceExA(Cpu *c) { unsupported<16, 15>(c, "D3DXCreateVolumeTextureFromResourceExA", "D3DX resource loaders are not implemented"); }
void bridge_D3DXCreateVolumeTextureFromResourceExW(Cpu *c) { unsupported<16, 15>(c, "D3DXCreateVolumeTextureFromResourceExW", "D3DX resource loaders are not implemented"); }
void bridge_D3DXAssembleShader(Cpu *c) { unsupported<7, 5>(c, "D3DXAssembleShader", "the D3DX shader assembler is not implemented"); }
void bridge_D3DXAssembleShaderFromFileA(Cpu *c) { unsupported<6, 4>(c, "D3DXAssembleShaderFromFileA", "the D3DX shader assembler is not implemented"); }
void bridge_D3DXAssembleShaderFromFileW(Cpu *c) { unsupported<6, 4>(c, "D3DXAssembleShaderFromFileW", "the D3DX shader assembler is not implemented"); }
void bridge_D3DXDisassembleShader(Cpu *c) { unsupported<4, 3>(c, "D3DXDisassembleShader", "shader disassembly is not implemented"); }
void bridge_D3DXPreprocessShader(Cpu *c) { unsupported<6, 4>(c, "D3DXPreprocessShader", "D3DX shader preprocessing is not implemented"); }
void bridge_D3DXPreprocessShaderFromFileA(Cpu *c) { unsupported<5, 3>(c, "D3DXPreprocessShaderFromFileA", "D3DX shader preprocessing is not implemented"); }
void bridge_D3DXPreprocessShaderFromFileW(Cpu *c) { unsupported<5, 3>(c, "D3DXPreprocessShaderFromFileW", "D3DX shader preprocessing is not implemented"); }
void bridge_D3DXFindShaderComment(Cpu *c) { unsupported<4, -1>(c, "D3DXFindShaderComment", "shader comment lookup is not implemented"); }
void bridge_D3DXGetShaderConstantTable(Cpu *c) { unsupported<2, 1>(c, "D3DXGetShaderConstantTable", "ID3DXConstantTable is not implemented"); }

