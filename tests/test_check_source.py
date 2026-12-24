"""Run with python3 tests/test_check_source.py from a checkout."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SourceCheck(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.env = dict(os.environ, GIT_INDEX_FILE=str(Path(temp.name) / 'index'))
        self.git('read-tree', 'HEAD')

    def git(self, *args, data=None):
        return subprocess.check_output(['git', *args], input=data, cwd=ROOT, env=self.env).strip()

    def stage(self, name, data=b'example\n', mode='100644', oid=None):
        if oid is None:
            oid = self.git('hash-object', '-w', '--stdin', data=data).decode()
        self.git('update-index', '--add', '--cacheinfo', mode, oid, name)

    def scan(self, expected=0):
        result = subprocess.run([sys.executable, 'scripts/check-source.py'], cwd=ROOT,
                                env=self.env, capture_output=True, text=True)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def test_clean_index(self):
        self.scan()

    def test_index_contents_override_worktree(self):
        self.stage('README.md', b'bad\0data')
        self.assertIn('README.md', self.scan(1))
        self.stage('README.md', b'')
        self.stage('multiline\nname.txt', b'large\n' * 50000)
        self.scan()

    def test_blocked_entries(self):
        self.stage('forced.sav')
        self.stage('log-fragment.txt', b'/' + b'home/example/game')
        self.stage('link', mode='120000')
        self.stage('icon.ico')
        self.stage('lib/ZenKit', mode='160000', oid=self.git('rev-parse', 'HEAD').decode())
        output = self.scan(1)
        for label in ('forced.sav', 'log-fragment.txt', 'link', 'upstream artwork', 'submodule sources'):
            self.assertIn(label, output)

    def test_missing_blob(self):
        self.stage('absent.txt', oid='1' * 40)
        self.scan(1)


if __name__ == '__main__':
    unittest.main()
