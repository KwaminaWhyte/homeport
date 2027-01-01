#!/usr/bin/env python3
"""What survey.py says a program asks for, and what is missing of it, from made-up import lists."""
import os, re, sys, tempfile, unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import bridge_lists
import own_libraries
import survey
from test_converter import minimal_pe

UCRT = 'api-ms-win-crt-runtime-l1-1-0'


class Asked(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.have, cls.have64, cls.kit = survey.bridge_calls(), survey.bridge_calls_64(), survey.kit_calls()
        cls.refused = {wide: survey.refused_calls(wide) for wide in (False, True)}

    def test_every_way_to_write_a_list_is_read(self):
        """bridge_crt*.cpp write their lists with macros of their own. The macros themselves name nothing."""
        names = bridge_lists.names_in('''#define CRT(name) {#name, cdecl_call<&own_##name>}
static uint32_t place_of(const std::string &name)
{
    if (name == "_fmode" || name == "_commode") return word(0);
}
static bool other() { return name == "not_there"; }
    OWN(Sleep), ABSENT(OpenPrinterA, 3, 0, 0, "there is none"), {"mid:dle::Name", method}, {"Later", nullptr}, CRT(fopen), CRT_AS("getc", own_fgetc), CRT_BOTH("strlen", "wcslen", length),
    CRT_DIGITS("_itoa", "_itow", int), CRT_STACK("_CIsin", sin),
    CRT_BOTH_SIZES(round), CRT_TWO_FLOAT(pow), CRT_SSE(exp),
''')
        self.assertEqual(names, {'_fmode', '_commode', 'Sleep', 'OpenPrinterA', 'fopen', 'getc', 'strlen', 'wcslen', '_itoa', '_itoa_s', '_itow', '_itow_s', '_CIsin', 'round', 'roundf', 'powf',
                                 '__libm_sse2_exp', '__libm_sse2_expf', '_libm_sse2_exp_precise'})
        self.assertTrue({'_iob', '_adjust_fdiv', '__CxxFrameHandler', '_beginthreadex', 'longjmp', '??2@YAPAXI@Z', '??_7exception@@6B@', '_CIfmod', 'wcstoul'} <= self.have)

    def ask(self, imports=(), delayed=(), wide=True, beside=(), text=b'', folder='', have=None):
        """{part: its finding} of a program with these imports: [(library, [calls])]."""
        both = lambda pe, delayed=True, late=list(delayed): list(imports) + (late if delayed else [])
        with tempfile.TemporaryDirectory() as root:
            place = os.path.join(root, folder)
            for name in beside:
                os.makedirs(os.path.dirname(os.path.join(place, name)), exist_ok=True)
                with open(os.path.join(place, name), 'wb') as f:
                    f.write(b'MZ')
            os.makedirs(place, exist_ok=True)
            path = os.path.join(place, 'game.exe')
            with open(path, 'wb') as f:
                f.write((minimal_pe(machine=0x8664, magic=0x20b) if wide else minimal_pe()) + text)
            with mock.patch.object(survey, 'imports', both), mock.patch.object(survey, 'bridge_calls_64', lambda: have or self.have64), \
                    mock.patch.object(survey, 'refused_calls', self.refused.__getitem__):
                found = survey.survey(path, self.have, self.kit)['found']
        self.assertFalse([f for f in found if '\u2014' in f['more'] or '\u2013' in f['more']])
        return {f['what']: f for f in found}

    def states(self, *a, **k):
        return {what: f['state'] for what, f in self.ask(*a, **k).items()}

    def test_what_the_64_bit_bridge_has_is_read_from_its_tables(self):
        compiler = [('d3dcompiler_47', ['D3DCompile', 'D3DReflect'])]
        self.assertEqual(self.states(compiler)['D3DCompiler shaders'], survey.PART)
        self.assertIn('shaders of models 2 to 5', self.ask(compiler)['D3DCompiler shaders']['more'])  # and the rest is not hidden
        self.assertEqual(self.states(compiler, have=self.have64 - {'D3DCompile', 'D3DReflect'})['D3DCompiler shaders'], survey.MISSING)
        self.assertEqual(self.states([('d3d10', ['D3D10CreateDevice'])])['Direct3D 10'], survey.PART)
        self.assertEqual(self.states([('d3d8', ['Direct3DCreate8'])])['Direct3D 8'], survey.MISSING)
        self.assertNotIn('bcryptprimitives.dll', self.states([('bcryptprimitives', ['ProcessPrng'])]))

    def test_a_call_that_only_says_no_is_not_a_part_that_is_there(self):
        self.assertIn('GetThreadContext', self.have64 & self.refused[True])
        self.assertEqual(self.states([('d3d12', ['#101', 'D3D12SerializeRootSignature'])])['Direct3D 12'], survey.PART)     # as Microsoft's import library asks for it
        self.assertFalse({'CreateFileW', 'wglCreateContext', 'Direct3DCreate9', 'D3D11CreateDevice', 'D3D12CreateDevice', 'D3DCompile'} & self.refused[True])
        with mock.patch.dict(self.refused, {True: self.refused[True] | {'D3D12CreateDevice'}}):
            self.assertEqual(self.states([('d3d12', ['D3D12CreateDevice'])])['Direct3D 12'], survey.MISSING)
        self.assertEqual(self.states([('opengl32', ['wglCreateContext'])])['OpenGL'], survey.PART)

    def test_a_second_way_to_draw(self):
        eleven = ('d3d11', ['D3D11CreateDevice'])
        vulkan = [('vulkan-1', ['vkCreateInstance', 'vkCmdDraw'])]
        self.assertEqual(self.states([eleven], vulkan, wide=False)['Vulkan'], survey.OPTIONAL)
        self.assertEqual(self.states(vulkan, wide=False)['Vulkan'], survey.MISSING)
        self.assertEqual(self.states(vulkan)['Vulkan'], survey.PART)    # MoltenVK, for 64-bit programs
        nine = ('d3d9', ['Direct3DCreate9'])
        self.assertEqual(self.states([nine, ('gdiplus', ['GdiplusStartup'])], wide=False)['GDI+'], survey.PART)
        for wide in (False, True): self.assertEqual(self.states([('gdiplus', ['GdiplusStartup'])], wide=wide)['GDI+'], survey.PART)    # it loads, saves and draws pictures
        states = self.states([('d3d12', ['D3D12CreateDevice']), ('dxgi', ['CreateDXGIFactory1'])], text=b'opengl32.dll')
        self.assertEqual((states['Direct3D 12'], states['OpenGL']), (survey.PART, survey.PART))
        self.assertNotIn('Direct3D 11', states)     # DXGI alone does not ask for it

    def test_missing_calls_have_names(self):
        found = self.ask([('gdi32', ['BitBlt', 'NoSuchCallA']), ('kernel32', ['CreateFileW', 'NoSuchCallB']), ('own', ['One', 'Two'])], beside=['own.dll'])
        self.assertEqual((found['GDI']['state'], found['GDI']['more']), (survey.PART, 'not there: NoSuchCallA'))
        calls = found['2 of its 4 Windows calls']   # the game's own libraries are not Windows
        self.assertIn('NoSuchCallA, NoSuchCallB', calls['more'])
        self.assertEqual(survey.listed(['#3', 'b', 'a', 'c'], 2), 'a, b and 2 more')

    def test_parts_of_windows_are_not_the_games_own(self):
        found = self.ask([('wtsapi32', ['WTSNoSuchCall']), ('wevtapi', ['#32'])])
        part = found['wevtapi.dll, wtsapi32.dll']
        self.assertEqual(part['state'], survey.OPTIONAL)
        self.assertIn('of Windows that are not there yet: WTSNoSuchCall, #32', part['more'])
        own = self.ask([('engine', ['Run'])])['engine.dll']
        self.assertEqual((own['state'], own['lost']), (survey.MISSING, 'game'))
        self.assertEqual(self.ask([('engine', ['Run'])], beside=['engine.dll'])['engine.dll']['state'], survey.PART)
        self.assertEqual(self.ask([], [('engine', ['Run'])])['engine.dll']['state'], survey.OPTIONAL)    # asked for only when it is used

    @mock.patch.object(own_libraries, 'FOLDERS', [])
    def test_microsofts_newer_libraries(self):
        found = self.ask([('msvcp140', ['x']), ('concrt140', ['x']), ('msvcp140_atomic_wait', ['x'])])
        lacking = found['concrt140.dll, msvcp140.dll, msvcp140_atomic_wait.dll']
        self.assertEqual((lacking['kind'], lacking['state'], lacking['libraries']), ('runtime', survey.MISSING, ['concrt140.dll', 'msvcp140.dll', 'msvcp140_atomic_wait.dll']))
        self.assertIn('Their terms do not allow Homeport to convert them', lacking['more'])
        self.assertEqual(self.ask([('atlantis', ['x'])])['atlantis.dll']['lost'], 'game')
        self.assertEqual(self.states([], [('mfc90u', ['x'])])['mfc90u.dll'], survey.OPTIONAL)      # asked for only when it is used
        self.assertEqual(self.states([('vcruntime140', ['memcpy'])])['vcruntime140.dll'], survey.PART)     # the kit's own
        start = [(UCRT, ['_configure_narrow_argv', '_crt_atexit'])]
        c_library = 'the C library of Visual C++ 2015 and later'
        self.assertNotIn(c_library, self.states(start))
        self.assertEqual(self.states(start, wide=False).get(c_library), None if '_crt_atexit' in self.have else survey.MISSING)

    def test_calls_that_crash_reports_make(self):
        reach = 'access to other programs and drivers'
        both = [('kernel32', ['OpenProcess', 'ReadProcessMemory'])]
        self.assertEqual(self.states(both)[reach], survey.PART)  # of its own memory
        self.assertEqual(self.states(both, have=self.have64 - {'ReadProcessMemory'})[reach], survey.OPTIONAL)
        self.assertEqual(self.states([('kernel32', ['OpenProcess'])])[reach], survey.PART)

    def test_the_web(self):
        web = [('wininet', ['InternetOpenA', 'InternetReadFile'])]
        self.assertEqual(self.states(web)['web'], survey.OPTIONAL)
        self.assertEqual(self.states(web, wide=False)['web'], survey.OPTIONAL)
        self.assertEqual(self.states([('urlmon', ['URLDownloadToFileA'])], wide=False)['web downloads'], survey.MISSING)  # convert.py does not take such a program

    def test_the_games_film_and_sound_libraries(self):
        bink = [('binkw32', ['BinkOpen'])]
        self.assertEqual(self.states(bink, wide=False)['Bink video'], survey.MISSING)
        self.assertEqual(self.states(bink, wide=False, beside=['binkw32.dll'])['Bink video'], survey.PART)

    def test_calls_by_number(self):
        self.assertIn('XINPUT1_3#2', self.have)
        self.assertEqual(self.states([('xinput1_3', ['#2', '#3'])], wide=False)['XInput'], survey.WORKS)
        for calls in (survey.bridge_calls(), survey.bridge_calls_64()):
            self.assertLessEqual({f'DSOUND#{n}' for n in (1, 2, 3, 6, 7, 8, 11, 12)}, calls)
            self.assertLessEqual({f'XINPUT1_{version}#{n}' for version in '1234' for n in (2, 3, 4, 5, 7, 8, 100, 101, 103)}, calls)

    def test_unreal_by_the_place_of_its_program(self):
        self.assertEqual(self.states(folder='Game/Binaries/Win64')['Unreal'], survey.PART)
        self.assertNotIn('Unreal', self.states(folder='Game/Binaries'))


if __name__ == '__main__':
    unittest.main()
