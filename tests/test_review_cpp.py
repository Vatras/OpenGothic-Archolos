"""Exercise changed-line reporting with real Git, CMake, Ninja and Clang tools."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REVIEW = Path(__file__).resolve().parents[1] / 'scripts/review-cpp.py'


class Review(unittest.TestCase):
    def test_changed_header(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)

            def run(*args):
                return subprocess.check_output(args, cwd=root, text=True)

            run('git', 'init', '-q')
            run('git', 'config', 'user.name', 'Test')
            run('git', 'config', 'user.email', 'test@example.invalid')
            (root / 'common').mkdir()
            (root / 'lib').mkdir()
            (root / '.clang-format').write_bytes((REVIEW.parents[1] / '.clang-format').read_bytes())
            (root / 'CMakeLists.txt').write_text(
                'cmake_minimum_required(VERSION 3.20)\nproject(probe LANGUAGES CXX)\n'
                'add_library(probe STATIC common/main.cpp common/other.cpp)\n')
            (root / 'common/main.cpp').write_text('#include <cstddef>\n#include "middle.h"\n')
            (root / 'common/other.cpp').write_text('int other = 0;\n')
            (root / 'common/middle.h').write_text('#include "probe.h"\n#include "../lib/skip.h"\n')
            (root / 'lib/skip.h').write_text('int *vendored = 0;\n')
            header = root / 'common/probe.h'
            header.write_text('int *old = 0;\n')
            run('git', 'add', '.')
            run('git', 'commit', '-qm', 'base')
            header.write_text('int *old = 0;\nint *changed=0;\n')
            run('git', 'commit', '-qam', 'change header')
            for build in ('build-ci', 'build-tests'):
                run('cmake', '-G', 'Ninja', '-B', build, '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON')
                run('cmake', '--build', build)

            result = run(sys.executable, REVIEW, 'HEAD^')
            self.assertIn('build-ci: 1 affected translation units', result)
            self.assertIn('modernize-use-nullptr', result)
            self.assertNotIn('Results may be incomplete', result)
            self.assertIn('clang-format replace lines 2–2:%0Aint* changed = 0;', result)
            self.assertIn('file=common/probe.h,line=2', result)
            self.assertNotIn('line=1,', result)
            self.assertNotIn('skip.h', result)
            self.assertEqual(header.read_text(), 'int *old = 0;\nint *changed=0;\n')
            (root / 'common/other.cpp').write_text('int *other=0;\n')
            run('git', 'commit', '-qam', 'change source')
            result = run(sys.executable, REVIEW, 'HEAD^')
            self.assertIn('file=common/other.cpp,line=1', result)
            self.assertIn('modernize-use-nullptr', result)
            self.assertNotIn('probe.h', result)
            (root / 'common/other.cpp').write_text(
                'class Example {\n        public:\n        int foo;\n        private:\n        int bar;\n};\n')
            run('git', 'commit', '-qam', 'change indentation')
            result = run(sys.executable, REVIEW, 'HEAD^')
            self.assertIn('file=common/other.cpp,line=2,col=1::clang-format indentation:%0A  public:', result)
            self.assertIn('file=common/other.cpp,line=4,col=1::clang-format indentation:%0A  private:', result)
            self.assertIn('file=common/other.cpp,line=6,col=1::clang-format indentation:%0A  };', result)
            self.assertIn('No added C++ lines', run(sys.executable, REVIEW, 'HEAD'))


if __name__ == '__main__':
    unittest.main()
