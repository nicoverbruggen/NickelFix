"""Run the real USB adapter against synthetic mountinfo and configfs files."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class UsbDevice(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.gadget = self.root / 'gadgets/g1'
        self.lun = self.gadget / 'functions/mass_storage.0/lun.0/file'
        self.lun.parent.mkdir(parents=True)
        self.lun.touch()
        self.udc = self.gadget / 'UDC'
        self.udc.touch()
        self.mounts = self.root / 'mountinfo'
        self.local = '1 0 179:12 / /mnt/onboard rw,noatime - vfat /dev/mmcblk0p12 rw\n'
        self.mounts.write_text(self.local)
        self.script = self.root / 'device'
        source = (Path(__file__).parents[1] / 'res/nickelfix-device').read_text()
        source = source.replace('/sys/kernel/config/usb_gadget', str(self.root / 'gadgets'))
        source = source.replace('cat /sys/class/block/mmcblk0p12/dev', 'echo 179:12')
        source = source.replace('/proc/self/mountinfo', '"$fixture/mountinfo"')
        source = source.replace('/tmp/kobo-wired-adb', '$fixture/adb')
        source = source.replace('/usr/local/Kobo/wired-adb', '$fixture/payload')
        source = source.replace('[ -b "$disk" ] && [ -d "/sys/class/udc/$controller" ]', 'true')
        source = source.replace('/sys/class/extcon', '$fixture/extcon')
        source = source.replace('/sys/class/power_supply', '$fixture/power')
        self.script.write_text(source)

    def call(self, operation='state'):
        return subprocess.run(['sh', self.script, operation], check=False,
                              env={'fixture': str(self.root), 'PRODUCT_ID': '0x4162',
                                   'SN': 'fixture', 'VERSION': '4'}).returncode

    def test_usb_connector_precedes_charger(self):
        supply = self.root / 'power/bd71827_ac'
        supply.mkdir(parents=True)
        (supply / 'type').write_text('Mains\n')
        (supply / 'online').write_text('2\n')
        self.assertNotEqual(self.call('cable'), 0)
        connector = self.root / 'extcon/extcon0'
        connector.mkdir(parents=True)
        (connector / 'state').write_text('USB=1\nUSB_HOST=0\n')
        self.assertEqual(self.call('cable'), 0)
        (connector / 'state').write_text('USB=0\nUSB_HOST=1\n')
        (supply / 'type').write_text('USB\n')
        (supply / 'online').write_text('1\n')
        self.assertNotEqual(self.call('cable'), 0)
        (connector / 'state').unlink()
        self.assertEqual(self.call('cable'), 0)

    def test_alias_or_foreign_mount(self):
        self.assertEqual(self.call(), 0)
        for extra in (self.local.replace('onboard', 'alias'),
                      self.local.replace('179:12', '7:0')):
            self.mounts.write_text(self.local + extra)
            self.assertEqual(self.call(), 1)
            self.assertNotEqual(self.call('bind'), 0)
            self.assertEqual(self.lun.read_text(), '')

    def test_eject_and_teardown(self):
        self.mounts.write_text('1 0 0:1 / / rw - tmpfs root rw\n')
        self.assertEqual(self.call(), 10)
        self.assertEqual(self.call('bind'), 0)
        self.assertEqual(self.call(), 11)
        self.lun.write_text('')
        self.assertEqual(self.call(), 12)
        self.assertEqual(self.call('unbind'), 0)
        self.assertEqual(self.call(), 10)

    def test_extra_lun(self):
        extra = self.lun.parent.with_name('lun.1')
        extra.mkdir()
        (extra / 'file').write_text('/dev/other')
        self.assertEqual(self.call(), 1)
        self.mounts.write_text('1 0 0:1 / / rw - tmpfs root rw\n')
        self.assertNotEqual(self.call('bind'), 0)
        self.assertEqual(self.udc.read_text(), '')

    def test_leave_other_owners_alone(self):
        self.mounts.write_text('1 0 0:1 / / rw - tmpfs root rw\n')
        self.udc.write_text('11211000.usb')
        for path in ('adb', 'payload/storage-handoff.sh', 'gadgets/kobo_wired_adb',
                     'gadgets/g1/functions/ffs.adb'):
            marker = self.root / path
            marker.mkdir(parents=True)
            self.assertNotEqual(self.call('unbind'), 0)
            self.assertEqual(self.udc.read_text(), '11211000.usb')
            marker.rmdir()
