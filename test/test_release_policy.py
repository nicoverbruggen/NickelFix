from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]

class ReleasePolicy(unittest.TestCase):
    def test_each_qt_build_uploads_its_own_package(self):
        workflow = (ROOT / '.github/workflows/build.yml').read_text()
        uploads = workflow.split('uses: actions/upload-artifact@')[1:]
        self.assertEqual(len(uploads), 2)
        for qt, name, package in ((5, 'NickelFix4', 'KoboRoot.tgz'),
                                  (6, 'NickelFix6', 'Kobo.tgz')):
            with self.subTest(qt=qt):
                matching = [step for step in uploads if f'if: matrix.qt == {qt}' in step]
                self.assertEqual(len(matching), 1)
                self.assertIn(f'name: {name}\n', matching[0])
                self.assertIn(f'build/qt{qt}/{package}\n', matching[0])
                self.assertIn(f'build/qt{qt}/LICENSE\n', matching[0])
                self.assertIn('if-no-files-found: error', matching[0])
                self.assertNotIn(f'build/qt{11-qt}/', matching[0])
        self.assertNotIn('contents: write', workflow)

if __name__ == '__main__':
    unittest.main()
