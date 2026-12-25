"""Report Clang findings on added lines, including headers reached via Ninja."""
import difflib
import json
import os
import re
import subprocess
import sys
from pathlib import Path


def output(*args):
    return subprocess.check_output(args, text=True)


def changed_lines(base):
    diff = ['git', '--literal-pathspecs', 'diff', '--no-renames', '--no-ext-diff', base, 'HEAD']
    files = output(*diff, '--name-only', '-z', '--diff-filter=AM', '--',
                   'common', 'game', 'spacer', 'tests')
    changes = {}
    for name in files.split('\0'):
        path = Path(name)
        if path.suffix not in {'.cpp', '.h', '.hpp'} or path.is_symlink() or not path.is_file():
            continue
        patch = output(*diff, '--unified=0', '--', name)
        spans = []
        for start, count in re.findall(r'^@@ -[\d,]+ \+(\d+)(?:,(\d+))? @@', patch, re.MULTILINE):
            if count != '0':
                spans.append([int(start), int(start) + int(count or 1) - 1])
        if spans:
            changes[path.resolve()] = spans
    return changes


def affected_sources(build, changes):
    # Ninja records transitive includes for each object after a successful build.
    deps = output('ninja', '-C', build, '-t', 'deps')
    affected = set()
    names = {path.name for path in changes}
    for block in deps.split('\n\n'):
        target, separator, body = block.partition(': #deps ')
        paths = (line.strip() for line in body.splitlines()[1:])
        if separator and any(os.path.basename(path) in names and (build / path).resolve() in changes
                             for path in paths):
            affected.add((build / target).resolve())
    for entry in json.loads((build / 'compile_commands.json').read_text()):
        source = (Path(entry['directory']) / entry['file']).resolve()
        obj = (Path(entry['directory']) / entry['output']).resolve()
        if source.suffix == '.cpp' and (source in changes or obj in affected):
            yield source


def escape(text):
    return text.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')


def annotation(path, line, column, message):
    name = escape(str(path.relative_to(Path.cwd()))).replace(',', '%2C').replace(':', '%3A')
    return f'::warning file={name},line={line},col={column}::{escape(message)}'


def preview(path, spans):
    args = [f'--lines={first}:{last}' for first, last in spans]
    original = path.read_text().splitlines()
    formatted = output('clang-format', '--style=file', *args, path).splitlines()
    # Match the code before comparing indentation. Repeated closing braces
    # otherwise make a reindented block look like a move across functions.
    matcher = difflib.SequenceMatcher(None, [s.strip() for s in original], [s.strip() for s in formatted])
    for kind, i, j, a, b in matcher.get_opcodes():
        if kind == 'equal':
            for n in range(i, j):
                line = formatted[a + n - i]
                if original[n] != line and any(lo <= n + 1 <= hi for lo, hi in spans):
                    yield annotation(path, n + 1, 1, f'clang-format indentation:\n{line}')
            continue
        # Clang can reflow surrounding lines. Only suggest edits inside the diff.
        if not any(lo <= i + 1 and max(i + 1, j) <= hi for lo, hi in spans):
            continue
        suggestion = '\n'.join(formatted[a:b]) if a < b else '(remove)'
        yield annotation(path, i + 1, 1, f'clang-format {kind} lines {i + 1}–{max(i + 1, j)}:\n{suggestion}')


def main(base):
    changes = changed_lines(base)
    if not changes:
        print('No added C++ lines.')
        return
    findings = set()

    def report(tool, *args):
        result = subprocess.run([tool, *args], capture_output=True, text=True, check=False)
        for line in (result.stdout + '\n' + result.stderr).splitlines():
            match = re.match(r'^(.+?):(\d+):(\d+): (?:warning|error): (.*)', line)
            if not match:
                continue
            path = Path(match[1]).resolve()
            number = int(match[2])
            if any(first <= number <= last for first, last in changes.get(path, [])):
                findings.add(annotation(path, number, match[3], f'{tool}: {match[4]}'))
        if result.returncode:
            print(f'::warning::{tool} exited with {result.returncode}. Results may be incomplete.')

    for path, spans in changes.items():
        findings.update(preview(path, spans))

    filters = json.dumps([{'name': str(path), 'lines': spans} for path, spans in changes.items()])
    for build in (Path('build-ci'), Path('build-tests')):
        sources = sorted(set(affected_sources(build, changes)))
        print(f'{build}: {len(sources)} affected translation units')
        if sources:
            report('clang-tidy', '-p', build, '--quiet', '--header-filter=.*',
                   '--checks=-*,bugprone-*,performance-*,modernize-use-nullptr',
                   '--extra-arg=-Wno-error', '--line-filter=' + filters, *sources)
    for finding in sorted(findings):
        print(finding)


if __name__ == '__main__':
    main(sys.argv[1])
