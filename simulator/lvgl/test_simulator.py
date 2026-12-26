import ctypes
import pathlib
import unittest

from run import HEIGHT, LIBRARY_NAME, WIDTH, load_library


class KeyboardSimulatorTest(unittest.TestCase):
    def test_render_and_pointer_interaction(self):
        library = pathlib.Path(__file__).parent / "build" / LIBRARY_NAME
        sim = load_library(library.resolve())
        sim.sim_text.restype = ctypes.c_char_p
        sim.sim_bluetooth_status.restype = ctypes.c_char_p
        sim.sim_input_has_glyph.argtypes = [ctypes.c_uint32]
        sim.sim_add_codepoint.argtypes = [ctypes.c_uint32]
        sim.sim_hidden.restype = ctypes.c_int
        sim.sim_mode.restype = ctypes.c_int
        sim.sim_ready_events.restype = ctypes.c_uint
        sim.sim_confirm_hidden.restype = ctypes.c_int
        sim.sim_layout_choice.restype = ctypes.c_uint
        sim.sim_rect.argtypes = [ctypes.c_int, ctypes.POINTER(ctypes.c_int)]
        sim.sim_step(50)

        rectangles = []
        for obj in (0, 1, 3, 4):
            rect = (ctypes.c_int * 4)()
            sim.sim_rect(obj, rect)
            rectangles.append(list(rect))
        keyboard, toggle, scan, bluetooth_status = rectangles
        self.assertEqual(keyboard, [10, 170, 609, 459])
        self.assertTrue(sim.sim_confirm_hidden())
        self.assertGreater(toggle[0], keyboard[2])
        self.assertLess(toggle[2], WIDTH)
        self.assertLess(toggle[3], HEIGHT)
        self.assertEqual(scan, [630, 14, 779, 63])
        self.assertGreaterEqual(bluetooth_status[0], scan[0])
        self.assertGreater(bluetooth_status[1], scan[3])
        self.assertEqual(sim.sim_bluetooth_status(), b"Bluetooth off")
        frame = ctypes.string_at(sim.sim_frame(), WIDTH * HEIGHT * 3)
        self.assertIn(b"\x00\x00\x00", frame)
        self.assertIn(b"\xff\xff\xff", frame)

        def tap(x, y):
            sim.sim_pointer(x, y, 1)
            sim.sim_step(50)
            sim.sim_pointer(x, y, 0)
            sim.sim_step(50)

        tap(90, 205)  # q
        self.assertEqual(sim.sim_text(), b"open chestq")
        self.assertEqual(sim.sim_ready_events(), 0)
        tap(550, 280)  # Enter submits the one-line command
        self.assertEqual(sim.sim_ready_events(), 1)
        tap(30, 275)  # uppercase
        tap(90, 205)  # Q
        self.assertEqual(sim.sim_text(), b"open chestqQ")
        tap(30, 275)  # lowercase
        tap(30, 205)  # numbers and symbols
        self.assertEqual(sim.sim_mode(), 2)
        self.assertTrue(sim.sim_confirm_hidden())
        tap(60, 205)  # 1
        tap(85, 345)  # @
        self.assertEqual(sim.sim_text(), b"open chestqQ1@")
        tap(550, 205)  # backspace
        self.assertEqual(sim.sim_text(), b"open chestqQ1")
        tap(705, 425)
        self.assertTrue(sim.sim_hidden())
        label = (ctypes.c_int * 4)()
        sim.sim_rect(2, label)
        self.assertGreaterEqual(label[0], toggle[0])
        self.assertLessEqual(label[2], toggle[2])
        tap(705, 425)
        self.assertFalse(sim.sim_hidden())
        tap(50, 425)  # X closes the keyboard
        self.assertTrue(sim.sim_hidden())
        tap(705, 425)
        self.assertFalse(sim.sim_hidden())
        tap(30, 275)  # lowercase
        tap(55, 110)  # move caret into existing text
        tap(90, 205)
        self.assertEqual(sim.sim_text(), b"oqpen chestqQ1")
        for glyph in "äöüÄÖÜß€":
            self.assertTrue(sim.sim_input_has_glyph(ord(glyph)), glyph)
        for glyph in "äöüß€":
            sim.sim_add_codepoint(ord(glyph))
        self.assertIn("äöüß€", sim.sim_text().decode())
        sim.sim_show_layout()
        sim.sim_step(50)
        tap(705, 302)
        self.assertEqual(sim.sim_layout_choice(), 1)
        tap(705, 356)
        self.assertEqual(sim.sim_layout_choice(), 2)


if __name__ == "__main__":
    unittest.main()
