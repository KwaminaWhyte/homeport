"""Builds a Unity Mono game's internal-call objects and copies its Mono runtime into an app. Used by make_game.py."""
import os, shutil, sys


def build_icalls(mono, work, code, objects, compiler, here, report, untranslated, run, bundled, say, Problem):
    """Generate the internal calls into code/ and put their assembly object beside the other objects.
    Returns the build report and the extra objects to link into libgame.dylib."""
    icalls = os.path.join(work, 'icalls')
    shutil.rmtree(icalls, ignore_errors=True)
    os.makedirs(icalls)
    script = next((p for p in (os.path.join(here, 'convert/unity/gen_icalls.py'), os.path.join(os.path.dirname(here), 'convert/unity/gen_icalls.py')) if os.path.isfile(p)), '')
    if not script:
        raise Problem('Homeport is incomplete.', 'Its Unity internal-call generator is missing. Get Homeport again.', mac=True)
    icall_report = run(sys.executable, '-IB', script, mono['managed'], mono['engine'], icalls).strip()
    report = (report + '\n' + icall_report).strip()
    say(step='Building it for this Mac', done=.35, report=report, untranslated=untranslated)
    shutil.copyfile(os.path.join(icalls, 'mono_icalls.c'), os.path.join(code, 'mono_icalls.c'))
    stubs = os.path.join(objects, 'mono_icalls_stubs.o')
    run(bundled('compiler', 'bin', 'clang'), '--no-default-config', '-target', 'arm64-apple-macos13', '-c',
        os.path.join(icalls, 'mono_icalls.s'), '-o', stubs)
    return report, [stubs]


def carry_runtime(mono, contents, here, Problem):
    """Copy the matching Mac Mono runtime into the app's Frameworks."""
    runtime = os.path.join(here, 'mono', mono['runtime'] or '', 'libmonoboehm-2.0.1.dylib')
    if not mono['runtime'] or not os.path.isfile(runtime):
        raise Problem('Homeport is incomplete.', f'Its Mono runtime for Unity {mono["version"] or "of this kind"} is missing. Get Homeport again.', mac=True)
    shutil.copy(runtime, os.path.join(contents, 'Frameworks', 'libmonoboehm-2.0.1.dylib'))
