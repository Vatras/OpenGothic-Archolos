"""Regression tests for the upstream comparison. Requires cppcheck on PATH."""
import os
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CHECK = Path(__file__).resolve().parents[1] / 'scripts/check-cpp.py'


class Annotations(unittest.TestCase):
    def test_command_characters(self):
        annotation = runpy.run_path(str(CHECK))['annotation']
        self.assertEqual(
            annotation('a%,:\r\n.cpp', 7, 'id', 'x%0A\r\n::warning::oops'),
            '::error file=a%25%2C%3A%0D%0A.cpp,line=7::[id] x%250A%0D%0A::warning::oops')


@unittest.skipUnless(shutil.which('cppcheck'), 'requires cppcheck on PATH')
class CppcheckComparison(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.base = self.root / 'upstream'
        for root in (self.base, self.root):
            for directory in ('common', 'game', 'spacer'):
                (root / directory).mkdir(parents=True)
                (root / directory / 'probe.cpp').write_text('int ok() { return 1; }\n')
        (self.root / 'tests').mkdir()

    def compare(self, status, summary):
        result = subprocess.run([sys.executable, CHECK, self.base], cwd=self.root, check=False,
                                capture_output=True, text=True, env=dict(os.environ, GITHUB_ACTIONS='true'))
        self.assertEqual(result.returncode, status, result.stdout + result.stderr)
        self.assertIn(summary, result.stdout)
        messages = result.stdout.splitlines()[:-1]
        self.assertEqual(len(messages), status)
        if status:
            self.assertRegex(messages[0], r'^::error file=(spacer|tests)/probe\.cpp,line=\d+::\[zerodiv\]')

    def test_spacer_counts_duplicates_after_line_shifts(self):
        error = 'int first() {\n  return 1 / 0;\n}\n'
        (self.base / 'spacer/probe.cpp').write_text(error)
        path = self.root / 'spacer/probe.cpp'
        path.write_text('\n' + error)
        self.compare(0, '0 new, 1 inherited, 0 resolved')
        path.write_text(error + error.replace('first', 'second'))
        self.compare(1, '1 new, 1 inherited, 0 resolved')

    def test_tests_directory_is_optional_in_upstream(self):
        error = 'int broken() { return 1 / 0; }\n'
        (self.root / 'tests/probe.cpp').write_text(error)
        self.compare(1, '1 new, 0 inherited, 0 resolved')
        (self.base / 'tests').mkdir()
        (self.base / 'tests/probe.cpp').write_text(error)
        self.compare(0, '0 new, 1 inherited, 0 resolved')


if __name__ == '__main__':
    unittest.main()
