// The D3DX calls that the kit does not have, for both bridges: how many arguments, the first that gets a result
// (-1: none; 0 alone, any other with all behind it), which result is a DWORD and no pointer (0: none), and what is missing.
// tests/windows/refused_d3dx.h has them once more, by name, from Microsoft's reference: both have to agree.
MISSING64(D3DXCreateTextureGutterHelper, 5, 4, 0, "gutter helpers are not implemented")
MISSING64(D3DXCreateEffectCompiler, 7, 5, 0, "ID3DXEffectCompiler is not implemented")
MISSING64(D3DXCreateEffectCompilerFromFileA, 6, 4, 0, "ID3DXEffectCompiler is not implemented")
MISSING64(D3DXCreateEffectCompilerFromFileW, 6, 4, 0, "ID3DXEffectCompiler is not implemented")
MISSING64(D3DXCreateEffectCompilerFromResourceA, 7, 5, 0, "ID3DXEffectCompiler is not implemented")
MISSING64(D3DXCreateEffectCompilerFromResourceW, 7, 5, 0, "ID3DXEffectCompiler is not implemented")
