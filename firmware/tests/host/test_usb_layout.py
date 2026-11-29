import os
import subprocess
import unittest

import airgrep


class UsbLayout(unittest.TestCase):
    def test_hello(self):
        frame = subprocess.run([os.environ["HELLO_FRAME"]], capture_output=True, check=True).stdout
        hello = airgrep.decode_hello(airgrep.decode_response(frame, airgrep.COMMANDS["hello"]))
        self.assertEqual(hello.variant, "Variant")
        self.assertEqual(hello.uptime, 0x0807060504030201)
        self.assertEqual(hello.internal, [1300, 1100, 1500])
        self.assertEqual(hello.psram, [2300, 2100, 2500])
        self.assertEqual((hello.health, hello.mode), (0x00014102, 1))
        self.assertEqual(airgrep.SERVICE_NAMES[hello.service], "AVAILABLE")
        self.assertEqual(hello.load, (17, 63, 40))
        self.assertEqual((hello.firmware, hello.board, hello.chip), ("Firmware", "Board", "Chip"))


if __name__ == "__main__":
    unittest.main()
