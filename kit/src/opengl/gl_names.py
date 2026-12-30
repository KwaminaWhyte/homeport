#!/usr/bin/env python3
"""gl_names.py: writes gl_names.inc, every OpenGL function that a program can get here.

For whoever changes the list: run it and check the list in. The names, and the version or extension that each belongs to, are
facts of Khronos' registry, read from the headers generated from it that come with SDL. Only what Apple's OpenGL has is listed."""
import os, re, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
HEADERS = '/opt/homebrew/include/SDL3'
# Functions of a newer version that an extension brings to an older one under the same names. The headers do not repeat them there.
SAME_NAMES = {
    'GL_ARB_framebuffer_object': 'IsRenderbuffer BindRenderbuffer DeleteRenderbuffers GenRenderbuffers RenderbufferStorage RenderbufferStorageMultisample '
        'GetRenderbufferParameteriv IsFramebuffer BindFramebuffer DeleteFramebuffers GenFramebuffers CheckFramebufferStatus FramebufferTexture1D '
        'FramebufferTexture2D FramebufferTexture3D FramebufferTextureLayer FramebufferRenderbuffer GetFramebufferAttachmentParameteriv BlitFramebuffer GenerateMipmap',
    'GL_ARB_sync': 'FenceSync IsSync DeleteSync ClientWaitSync WaitSync GetInteger64v GetSynciv',
    'GL_ARB_draw_elements_base_vertex': 'DrawElementsBaseVertex DrawRangeElementsBaseVertex DrawElementsInstancedBaseVertex MultiDrawElementsBaseVertex',
    'GL_ARB_provoking_vertex': 'ProvokingVertex',
    'GL_ARB_texture_storage': 'TexStorage1D TexStorage2D TexStorage3D',
    'GL_ARB_internalformat_query': 'GetInternalformativ',
}
# What a pointer of a function is, for the bridges to converted programs: see Kind in convert/bridge/gl_call.h. Any other is in the program's memory.
KINDS = {
    'Own': 'GetString GetStringi GetPointerv GetVertexAttribPointerv GetVertexAttribPointervARB GetVertexAttribPointervNV '
        'GetBufferPointerv GetBufferPointervARB MapBuffer MapBufferARB MapBufferRange UnmapBuffer UnmapBufferARB '
        'FlushMappedBufferRange FlushMappedBufferRangeAPPLE ShaderSource ShaderSourceARB CompileShaderIncludeARB CreateShaderProgramv '
        'TransformFeedbackVaryings TransformFeedbackVaryingsEXT GetUniformIndices MultiDrawElements MultiDrawElementsEXT '
        'MultiDrawElementsBaseVertex GetAttachedObjectsARB GetTexParameterPointervAPPLE',
    'Vertices': 'VertexPointer NormalPointer ColorPointer IndexPointer TexCoordPointer EdgeFlagPointer InterleavedArrays SecondaryColorPointer '
        'SecondaryColorPointerEXT FogCoordPointer FogCoordPointerEXT VertexAttribPointer VertexAttribPointerARB VertexAttribPointerNV '
        'VertexAttribIPointer VertexAttribIPointerEXT VertexAttribLPointer VertexAttribLPointerEXT VertexWeightPointerEXT '
        'WeightPointerARB MatrixIndexPointerARB',
    'Indices': 'DrawElements DrawRangeElements DrawRangeElementsEXT DrawElementsInstanced DrawElementsInstancedARB DrawElementsInstancedEXT '
        'DrawElementsBaseVertex DrawRangeElementsBaseVertex DrawElementsInstancedBaseVertex',
    'Unpack': 'TexImage1D TexImage2D TexImage3D TexImage3DEXT TexSubImage1D TexSubImage2D TexSubImage3D TexSubImage1DEXT TexSubImage2DEXT '
        'TexSubImage3DEXT CompressedTexImage1D CompressedTexImage2D CompressedTexImage3D CompressedTexSubImage1D '
        'CompressedTexSubImage2D CompressedTexSubImage3D CompressedTexImage1DARB CompressedTexImage2DARB CompressedTexImage3DARB '
        'CompressedTexSubImage1DARB CompressedTexSubImage2DARB CompressedTexSubImage3DARB DrawPixels Bitmap PolygonStipple ColorTable '
        'ColorSubTable ConvolutionFilter1D ConvolutionFilter2D SeparableFilter2D PixelMapfv PixelMapuiv PixelMapusv',
    'Pack': 'ReadPixels GetTexImage GetCompressedTexImage GetCompressedTexImageARB GetPolygonStipple GetColorTable GetConvolutionFilter '
        'GetSeparableFilter GetHistogram GetMinmax GetPixelMapfv GetPixelMapuiv GetPixelMapusv',
    'Indirect': 'DrawArraysIndirect DrawElementsIndirect',
    'Handles': 'DeleteObjectARB GetHandleARB DetachObjectARB CreateShaderObjectARB CompileShaderARB CreateProgramObjectARB AttachObjectARB '
        'LinkProgramARB UseProgramObjectARB ValidateProgramARB GetObjectParameterfvARB GetObjectParameterivARB GetInfoLogARB '
        'GetUniformLocationARB GetActiveUniformARB GetUniformfvARB GetUniformivARB GetShaderSourceARB BindAttribLocationARB '
        'GetActiveAttribARB GetAttribLocationARB',
}


def main():
    sdk = subprocess.run(['xcrun', '--show-sdk-path'], capture_output=True, text=True, check=True).stdout.strip()
    with open(f'{sdk}/System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGL.tbd') as f:
        there = set(re.findall(r'\b_(gl[A-Z]\w*)', f.read()))
    places = {}  # name -> the parts of the headers that declare it
    for header in ('SDL_opengl.h', 'SDL_opengl_glext.h'):
        part = 'GL_VERSION_1_1'
        with open(f'{HEADERS}/{header}') as f:
            for line in f:
                if header != 'SDL_opengl.h' and (m := re.match(r'#ifndef (GL_\w+)', line)): part = m[1]
                if m := re.match(r'\s*GLAPI\s.*?(?:GLAPIENTRY|APIENTRY)\s+(\w+)', line): places.setdefault(m[1], []).append(part)
    other = {f'gl{n}': extension for extension, names in SAME_NAMES.items() for n in names.split()}
    kinds = {f'gl{n}': kind for kind, all in KINDS.items() for n in all.split()}
    lines = []
    for name in sorted(there & set(places)):
        part = places[name][-1]
        m = re.fullmatch(r'GL_VERSION_(\d)_(\d)', part)
        extension = other.get(name, '') if m else part
        lines.append(f'GL({name}, {m[1] + m[2] if m else 0}, "{extension}", {kinds.get(name, "Plain")})')
    with open(f'{HERE}/gl_names.inc', 'w') as f:
        f.write('/* Written by gl_names.py. GL(name, the version of OpenGL that has it or 0, the extension that has it or "", what its pointers are): 11 is in opengl32.dll. */\n' + '\n'.join(' '.join(lines[i:i + 2]) for i in range(0, len(lines), 2)) + '\n')
    print(f'{len(lines)} functions')


if __name__ == '__main__': main()
