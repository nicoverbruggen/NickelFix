"""Interrupt the real request driver without touching a mount or USB gadget."""
import os
from pathlib import Path
import select
import subprocess
import tempfile
import unittest


class UsbLock(unittest.TestCase):
    def test_adapter_keeps_lock_after_parent_dies(self):
        src = Path(__file__).parents[1] / 'src/nickel-qt5/connectivity'
        with tempfile.TemporaryDirectory(dir=Path(__file__).parent) as tmp:
            root = Path(tmp).resolve()
            # Substitute only the device paths, root identity and unmount syscall.
            driver = (src / 'usb_main.cc').read_text()
            driver = driver.replace('/tmp/nickelfix-usb', str(root))
            driver = driver.replace('/usr/local/Kobo/nickelfix-device', str(root / 'adapter'))
            driver = driver.replace('dir.st_uid != 0', 'dir.st_uid != geteuid()')
            driver = driver.replace('umount("/mnt/onboard")', '0')
            self.assertNotIn('/mnt/onboard', driver)
            binary = root / 'driver'
            subprocess.run(['c++', '-std=c++11', '-I', src, '-x', 'c++', '-', '-o', binary],
                           input=driver, text=True, check=True)
            (root / 'adapter').write_text("""case "$1" in
    state)
        if [ -f exported ]; then exit 11; fi
        if [ -f pending ] && [ ! -f local ]; then exit 10; fi ;;
    bind)
        echo paused
        read resume || exit 1
        touch exported ;;
    unbind) rm exported ;;
    mount) touch local ;;
esac
""")
            with subprocess.Popen([binary], env=dict(os.environ, ACTION='add'),
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE) as add:
                self.assertTrue(select.select([add.stdout], [], [], 5)[0])
                self.assertEqual(add.stdout.readline(), b'paused\n')
                add.kill()
                add.wait(timeout=5)
                with subprocess.Popen([binary], env=dict(os.environ, ACTION='remove')) as remove:
                    try:
                        with self.assertRaises(subprocess.TimeoutExpired):
                            remove.wait(timeout=0.3)
                    finally:
                        add.stdin.write(b'resume\n')
                        add.stdin.flush()
                    self.assertEqual(remove.wait(timeout=5), 0)
            self.assertTrue((root / 'local').exists())
            self.assertFalse((root / 'pending').exists())
            self.assertFalse((root / 'exported').exists())
