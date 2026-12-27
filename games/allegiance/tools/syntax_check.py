"""syntax_check.py [part of a path ...]: syntax-check the client's files with the flags the build uses, and
rank the errors by how many files they stop. Needs cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON."""
import collections, concurrent.futures as cf, json, os, re, shlex, subprocess, sys

root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
upstream = root + '/games/allegiance/upstream/src/'
out = root + '/build/syntax'
os.makedirs(out, exist_ok=True)
jobs = []
for entry in json.load(open(root + '/build/compile_commands.json')):
    file = entry['file']
    if upstream not in file or (sys.argv[1:] and not any(part in file for part in sys.argv[1:])):
        continue
    words, command, skip = shlex.split(entry['command']), [], False
    for word in words:
        if skip or word == '-c':
            skip = False
        elif word == '-o':
            skip = True
        else:
            command.append(word)
    jobs.append((file, command + ['-fsyntax-only', '-ferror-limit=0', '-fno-caret-diagnostics'] + os.environ.get('EXTRA', '').split()))

def run(job):
    result = subprocess.run(job[1], capture_output=True, text=True)
    return job[0], result.returncode, result.stderr

good, total = collections.Counter(), collections.Counter()
seen, first = collections.defaultdict(set), {}
with cf.ThreadPoolExecutor(8) as pool:
    for file, code, text in pool.map(run, jobs):
        name = file.split(upstream)[1]
        project = name.split('/')[0]
        total[project] += 1
        good[project] += code == 0
        open(f"{out}/{name.replace('/', '-')}.txt", 'w').write(text)
        for m in re.finditer(r'^(\S+?):(\d+):\d+: (?:fatal )?error: (.*)$', text, re.M):
            seen[m[3][:150]].add(file)
            first.setdefault(m[3][:150], m[1].replace(upstream, '').replace(root, '') + ':' + m[2])
for project in total:
    print(f'{project}: {good[project]}/{total[project]} compile')
for message, files in sorted(seen.items(), key=lambda item: -len(item[1]))[:int(os.environ.get('N', '45'))]:
    print(f'{len(files):4} {message}   [{first[message]}]')
