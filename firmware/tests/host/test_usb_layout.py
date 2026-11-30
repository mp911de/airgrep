import os
import io
from contextlib import redirect_stdout
import subprocess
import unittest

import airgrep


class UsbLayout(unittest.TestCase):
    def test_each_health_bit(self):
        encoder = os.environ["HELLO_FRAME"]
        payload = airgrep.decode_response(subprocess.check_output([encoder]), airgrep.COMMANDS["hello"])
        fields = list(airgrep.HELLO.unpack(bytes(payload)))
        statuses = subprocess.check_output([encoder, "--health"], text=True).splitlines()
        self.assertEqual(len(statuses), len(airgrep.HEALTH_NAMES))
        for bit, expected in enumerate(statuses):
            with self.subTest(bit=bit):
                fields[9] = 1 << bit
                with redirect_stdout(io.StringIO()) as out:
                    airgrep.print_hello(airgrep.HELLO.pack(*fields))
                self.assertIn(expected, out.getvalue())

    def test_hello(self):
        frame = subprocess.run([os.environ["HELLO_FRAME"]], capture_output=True, check=True).stdout
        hello = airgrep.decode_hello(airgrep.decode_response(frame, airgrep.COMMANDS["hello"]))
        self.assertEqual(hello.variant, "Variant")
        self.assertEqual(hello.uptime, 0x0807060504030201)
        self.assertEqual(hello.internal, [1300, 1100, 1500])
        self.assertEqual(hello.psram, [2300, 2100, 2500])
        self.assertEqual((hello.health, hello.mode), (0x00028026, 1))
        self.assertEqual(airgrep.SERVICE_NAMES[hello.service], "AVAILABLE")
        self.assertEqual(hello.load, (17, 63, 40))
        self.assertEqual((hello.firmware, hello.board, hello.chip), ("Firmware", "Board", "Chip"))


if __name__ == "__main__":
    unittest.main()
