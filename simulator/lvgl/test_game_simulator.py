import ctypes
import pathlib
import shutil
import struct
import subprocess
import sys
import time
import unittest


ROOT = pathlib.Path(__file__).parent / "build"
LIBRARY = ROOT / ("libsticky_game_sim.dylib" if sys.platform == "darwin" else "libsticky_game_sim.so")


def create_story(path):
    story = bytearray(0x600)
    story[0] = 3
    for offset, value in ((0x06, 0x450), (0x08, 0x420), (0x0A, 0x40),
                          (0x0C, 0x80), (0x0E, 0x400), (0x18, 0x480),
                          (0x1A, len(story) // 2)):
        struct.pack_into(">H", story, offset, value)
    story[0x12:0x18] = b"260101"
    story[0x300] = 30
    story[0x340] = 8
    story[0x421] = 4
    code = bytes([
        0xB2, 0x35, 0x51, 0xC6, 0x85, 0xBB,
        0xE4, 0x0F, 0x03, 0x00, 0x03, 0x40,
        0xD0, 0x1F, 0x03, 0x00, 0x01, 0x10,
        0x41, 0x10, ord("r"), 0xD7,  # initial r restores an existing save
        0xB5, 0xC4, 0xBA, 0xBA,
        0xE4, 0x0F, 0x03, 0x00, 0x03, 0x40,
        0xD0, 0x1F, 0x03, 0x00, 0x01, 0x10,
        0x41, 0x10, ord("r"), 0xC3, 0xBA,
        0xB6, 0xC2, 0xBE,
    ])
    story[0x450:0x450 + len(code)] = code
    path.write_bytes(story)


class GameSimulatorTest(unittest.TestCase):
    def test_story_touch_commands_save_restore(self):
        root = ROOT / "game-test-data"
        shutil.rmtree(root, ignore_errors=True)
        root.mkdir()
        create_story(root / "test.z3")
        (root / "wrong.z3").write_bytes(b"\x05")
        sim = ctypes.CDLL(str(LIBRARY.resolve()))
        sim.sim_game_init.argtypes = [ctypes.c_char_p]
        sim.sim_game_step.argtypes = [ctypes.c_uint]
        sim.sim_game_pointer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
        sim.sim_game_keyboard_action.argtypes = [ctypes.c_uint, ctypes.c_char]
        sim.sim_game_input.restype = ctypes.c_char_p
        sim.sim_game_keyboard_action.argtypes = [ctypes.c_uint, ctypes.c_char]
        sim.sim_game_output.argtypes = [ctypes.c_char_p]
        sim.sim_game_text.restype = ctypes.c_char_p
        sim.sim_game_input.restype = ctypes.c_char_p
        sim.sim_game_input_placeholder.restype = ctypes.c_char_p
        sim.sim_game_frame.restype = ctypes.POINTER(ctypes.c_ubyte)
        sim.sim_game_slot_rect.argtypes = [ctypes.c_uint, ctypes.POINTER(ctypes.c_int)]
        self.assertEqual(sim.sim_game_init(str(root.resolve()).encode()), 1)

        def tap(x, y):
            sim.sim_game_pointer(x, y, 1)
            sim.sim_game_step(50)
            sim.sim_game_pointer(x, y, 0)
            sim.sim_game_step(50)

        def wait(phase):
            for _ in range(500):
                sim.sim_game_step(20)
                if sim.sim_game_phase() == phase:
                    return
                time.sleep(0.002)
            self.fail(f"Expected phase {phase}, got {sim.sim_game_phase()}, text={sim.sim_game_text()!r}")

        def tap_slot(slot):
            sim.sim_game_step(100)
            rect = (ctypes.c_int * 4)()
            sim.sim_game_slot_rect(slot, rect)
            tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)

        def assert_idle_frame_stable():
            for _ in range(10):
                sim.sim_game_step(100)
            frame = ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3)
            for _ in range(20):
                sim.sim_game_step(100)
                self.assertEqual(ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3), frame,
                                 "Idle input must not trigger cursor-blink updates")

        try:
            sim.sim_game_step(100)
            frame = ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3)
            self.assertIn(b"\x00\x00\x00", frame)
            self.assertIn(b"\xff\xff\xff", frame)
            sim.sim_game_keyboard_action(0, b"z")
            self.assertEqual(sim.sim_game_input(), b"")
            tap(150, 100)  # first story
            wait(2)
            self.assertIn(b"hello", sim.sim_game_text())
            assert_idle_frame_stable()
            sim.sim_game_output(b"\n" + b"W" * 100 + b"\nLAST LINE\n")
            sim.sim_game_step(100)
            self.assertIn(b"LAST LINE", sim.sim_game_text())
            self.assertEqual(sim.sim_game_text_fits(), 1)
            tap(660, 442)
            self.assertEqual(sim.sim_game_text_fits(), 1)
            tap(660, 442)
            for character in "loikx":
                sim.sim_game_keyboard_action(0, character.encode())
            assert_idle_frame_stable()
            sim.sim_game_keyboard_action(1, b"\0")  # Backspace removes x
            sim.sim_game_keyboard_action(3, b"\0")  # Left
            sim.sim_game_keyboard_action(3, b"\0")  # Left
            sim.sim_game_keyboard_action(0, b"o")
            sim.sim_game_keyboard_action(2, b"\0")  # Delete
            self.assertEqual(sim.sim_game_input(), b"look")
            tap(660, 337)  # LOOK submits the shortcut
            self.assertEqual(sim.sim_game_input_placeholder(), b"Last: look")
            wait(3)
            self.assertEqual(sim.sim_game_slot_has_border(), 1)
            self.assertEqual(sim.sim_game_dialog_fits(), 1)
            tap(90, 245)   # keyboard taps outside the modal must not type ahead
            self.assertEqual(sim.sim_game_input(), b"")
            tap_slot(1)
            wait(2)
            self.assertEqual(sim.sim_game_input_placeholder(), b"Last: look")
            assert_idle_frame_stable()
            awake_frame = ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3)
            sim.sim_game_sleep_screen(1)
            sim.sim_game_step(100)
            self.assertNotEqual(ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3), awake_frame)
            tap(240, 245)  # the covered keyboard must not receive touches
            sim.sim_game_sleep_screen(0)
            sim.sim_game_step(100)
            self.assertEqual(sim.sim_game_input(), b"")
            self.assertEqual(ctypes.string_at(sim.sim_game_frame(), 800 * 480 * 3), awake_frame)
            saved = root / "test.z3.save1"
            self.assertEqual(saved.read_bytes()[0:4], b"FORM")
            self.assertEqual(saved.read_bytes()[8:12], b"IFZS")
            tap(240, 245)  # r
            self.assertEqual(sim.sim_game_input(), b"r")
            self.assertEqual(sim.sim_game_input_placeholder(), b"")
            tap(550, 310)  # enter
            wait(4)
            tap_slot(1)
            wait(2)
            tap(90, 245)   # q
            self.assertEqual(sim.sim_game_input(), b"q")
            tap(550, 310)
            wait(5)
            result = subprocess.run([sys.executable, __file__, "--restart", str(root.resolve())],
                                    text=True, capture_output=True, timeout=15)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        finally:
            sim.sim_game_close()
            shutil.rmtree(root, ignore_errors=True)

    def test_failed_slots_preserve_existing_files(self):
        for case in ("occupied", "overwrite", "corrupt", "burst", "loop", "quit", "quit-save", "quit-cancel-save"):
            result = subprocess.run([sys.executable, __file__, "--" + case],
                                    text=True, capture_output=True, timeout=15)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


def run_failure(case):
    root = ROOT / ("game-test-" + case)
    shutil.rmtree(root, ignore_errors=True)
    root.mkdir()
    story_path = root / "test.z3"
    create_story(story_path)
    if case == "quit-cancel-save":
        story = bytearray(story_path.read_bytes())
        save_op = story.index(b"\xb5\xc4\xba\xba", 0x450)
        story[save_op + 2:save_op + 4] = b"\xb4\xb4"  # continue after failed save
        story_path.write_bytes(story)
    elif case == "loop":
        story = bytearray(story_path.read_bytes())
        story[0x450:0x453] = bytes([0x8C, 0xFF, 0xFF])
        story_path.write_bytes(story)
    elif case == "burst":
        story = bytearray(story_path.read_bytes())
        story.extend(bytes(0x3000 - len(story)))
        struct.pack_into(">H", story, 0x1A, len(story) // 2)
        # 6,000 characters exceed the bounded output queue; "hello" follows.
        word = struct.pack(">H", (6 << 10) | (6 << 5) | 6)
        final = struct.pack(">H", 0x8000 | (6 << 10) | (6 << 5) | 6)
        code = b"\xb4" * 5000 + b"\xb2" + word * 1999 + final + bytes([
            0xBB, 0xB2, 0x35, 0x51, 0xC6, 0x85, 0xBB,
            0xE4, 0x0F, 0x03, 0x00, 0x03, 0x40, 0xBA,
        ])
        story[0x450:0x450 + len(code)] = code
        story_path.write_bytes(story)
    elif case == "corrupt":
        story = bytearray(story_path.read_bytes())
        story[0x450:0x453] = bytes([0xB6, 0xC2, 0xBA])  # restore; quit on failure
        story_path.write_bytes(story)
    save = root / "test.z3.save1"
    save.write_bytes(b"keep this invalid save")
    sim = ctypes.CDLL(str(LIBRARY.resolve()))
    sim.sim_game_init.argtypes = [ctypes.c_char_p]
    sim.sim_game_step.argtypes = [ctypes.c_uint]
    sim.sim_game_pointer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
    sim.sim_game_slot_rect.argtypes = [ctypes.c_uint, ctypes.POINTER(ctypes.c_int)]
    sim.sim_game_text.restype = ctypes.c_char_p
    sim.sim_game_input.restype = ctypes.c_char_p
    sim.sim_game_keyboard_action.argtypes = [ctypes.c_uint, ctypes.c_char]
    assert sim.sim_game_init(str(root.resolve()).encode()) == 1

    def tick_until(phase):
        for _ in range(500):
            sim.sim_game_step(20)
            if sim.sim_game_phase() == phase:
                return
            time.sleep(0.002)
        raise AssertionError((phase, sim.sim_game_phase(), sim.sim_game_text()))

    def tap(x, y):
        sim.sim_game_pointer(x, y, 1)
        sim.sim_game_step(50)
        sim.sim_game_pointer(x, y, 0)
        sim.sim_game_step(50)

    def swipe(y1, y2):
        sim.sim_game_pointer(80, y1, 1)
        sim.sim_game_step(50)
        sim.sim_game_pointer(80, y2, 1)
        sim.sim_game_step(50)
        sim.sim_game_pointer(80, y2, 0)
        sim.sim_game_step(50)

    try:
        sim.sim_game_step(100)
        tap(150, 100)
        if case == "loop":
            for _ in range(500):
                sim.sim_game_step(20)
                if sim.sim_game_yields() >= 2:
                    return
                time.sleep(0.002)
            raise AssertionError("Infinite-loop story did not yield")
        elif case == "burst":
            tick_until(2)
            assert sim.sim_game_yields() >= 2
            assert b"hello" in sim.sim_game_text(), sim.sim_game_text()
            swipe(30, 120)  # older transcript
            assert b"hello" not in sim.sim_game_text(), sim.sim_game_text()
            swipe(120, 30)  # newer transcript
            assert b"hello" in sim.sim_game_text(), sim.sim_game_text()
            tap(660, 442)  # hide keyboard
            swipe(50, 350)
            assert b"hello" not in sim.sim_game_text(), sim.sim_game_text()
            swipe(350, 50)
            assert b"hello" in sim.sim_game_text(), sim.sim_game_text()
            tap(660, 442)  # show keyboard
            tap(660, 337)
            tick_until(5)
            return
        elif case in ("quit", "quit-save", "quit-cancel-save"):
            tick_until(2)
            tap(745, 442)  # menu
            sim.sim_game_keyboard_action(0, b"x")
            assert sim.sim_game_input() == b""
            tap(450, 245)  # quit
            if case == "quit":
                tap(240, 245)  # cancel
                assert sim.sim_game_phase() == 2
                tap(745, 442)
                tap(450, 245)
                tap(500, 245)  # quit without saving
                tick_until(5)
                return
            tap(340, 245)  # save before quitting
            tick_until(3)
            sim.sim_game_step(100)
            rect = (ctypes.c_int * 4)()
            if case == "quit-cancel-save":
                sim.sim_game_slot_rect(0, rect)
                tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)
                tick_until(2)
                for _ in range(10):
                    sim.sim_game_step(100)
                assert sim.sim_game_phase() == 2
                assert not (root / "test.z3.save2").exists()
                return
            sim.sim_game_slot_rect(2, rect)
            tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)
            tick_until(5)
            assert (root / "test.z3.save2").read_bytes()[:4] == b"FORM"
            return
        elif case in ("occupied", "overwrite"):
            tick_until(2)
            sim.sim_game_keyboard_action(0, b"x")
            sim.sim_game_keyboard_action(5, b"\0")  # Enter
            assert sim.sim_game_awaiting_response() == 1
            tick_until(3)
            assert sim.sim_game_awaiting_response() == 0  # slot dialog must be drawn
        else:
            tick_until(4)
        sim.sim_game_step(100)
        rect = (ctypes.c_int * 4)()
        sim.sim_game_slot_rect(1, rect)
        tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)
        if case in ("occupied", "overwrite"):
            assert sim.sim_game_dialog_fits() == 1
        if case == "overwrite":
            assert save.read_bytes() == b"keep this invalid save"
            tap(465, 240)
            tick_until(2)
            assert save.read_bytes()[:4] == b"FORM"
            assert not (root / "test.z3.bak1").exists()
            return
        if case == "occupied":
            # Declining overwrite must keep the original and allow another slot.
            tap(285, 240)
            assert save.read_bytes() == b"keep this invalid save"
            sim.sim_game_step(100)
            sim.sim_game_slot_rect(2, rect)
            tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)
            tick_until(2)
            assert save.read_bytes() == b"keep this invalid save"
            assert (root / "test.z3.save2").read_bytes()[:4] == b"FORM"
            return
        tick_until(5)
        assert save.read_bytes() == b"keep this invalid save"
        assert not (root / "test.z3.part1").exists()
        assert b"error" in sim.sim_game_text().lower(), sim.sim_game_text()
    finally:
        sim.sim_game_close()
        shutil.rmtree(root, ignore_errors=True)


def run_restart(root):
    sim = ctypes.CDLL(str(LIBRARY.resolve()))
    sim.sim_game_init.argtypes = [ctypes.c_char_p]
    sim.sim_game_step.argtypes = [ctypes.c_uint]
    sim.sim_game_pointer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
    sim.sim_game_slot_rect.argtypes = [ctypes.c_uint, ctypes.POINTER(ctypes.c_int)]
    sim.sim_game_input.restype = ctypes.c_char_p
    assert sim.sim_game_init(str(root).encode()) == 1

    def wait(phase):
        for _ in range(500):
            sim.sim_game_step(20)
            if sim.sim_game_phase() == phase:
                return
            time.sleep(0.002)
        raise AssertionError((phase, sim.sim_game_phase()))

    def tap(x, y):
        sim.sim_game_pointer(x, y, 1)
        sim.sim_game_step(50)
        sim.sim_game_pointer(x, y, 0)
        sim.sim_game_step(50)

    try:
        sim.sim_game_step(100)
        tap(150, 100)
        wait(2)
        tap(240, 245)
        assert sim.sim_game_input() == b"r"
        tap(550, 310)
        wait(4)
        sim.sim_game_step(100)
        rect = (ctypes.c_int * 4)()
        sim.sim_game_slot_rect(1, rect)
        tap((rect[0] + rect[2]) // 2, (rect[1] + rect[3]) // 2)
        wait(2)
        tap(90, 245)
        assert sim.sim_game_input() == b"q"
        tap(550, 310)
        wait(5)
    finally:
        sim.sim_game_close()


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] in ("--occupied", "--overwrite", "--corrupt", "--burst", "--loop",
                                              "--quit", "--quit-save", "--quit-cancel-save"):
        run_failure(sys.argv[1][2:])
    elif len(sys.argv) == 3 and sys.argv[1] == "--restart":
        run_restart(pathlib.Path(sys.argv[2]))
    else:
        unittest.main()
