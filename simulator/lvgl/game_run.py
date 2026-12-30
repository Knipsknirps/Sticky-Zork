#!/usr/bin/env python3
"""Play a user-supplied V3 story with the native touch-game simulator."""

import argparse
import ctypes
import pathlib
import sys
import tkinter as tk

WIDTH, HEIGHT = 800, 480
LIBRARY = "libsticky_game_sim.dylib" if sys.platform == "darwin" else "libsticky_game_sim.so"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("games", type=pathlib.Path,
                        help="directory with legal .z3 files; saves are written here")
    parser.add_argument("--library", type=pathlib.Path,
                        default=pathlib.Path(__file__).parent / "build" / LIBRARY)
    args = parser.parse_args()
    lib = ctypes.CDLL(str(args.library.resolve()))
    lib.sim_game_init.argtypes = [ctypes.c_char_p]
    lib.sim_game_step.argtypes = [ctypes.c_uint]
    lib.sim_game_pointer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
    lib.sim_game_frame.restype = ctypes.POINTER(ctypes.c_ubyte)
    if not lib.sim_game_init(str(args.games.resolve()).encode()):
        raise RuntimeError("Unable to initialize the game simulator")

    root = tk.Tk()
    root.title("Sticky Z-machine touch prototype (native simulator)")
    root.resizable(False, False)
    label = tk.Label(root, borderwidth=0)
    label.pack()

    def pointer(event, down):
        lib.sim_game_pointer(max(0, min(WIDTH - 1, event.x)),
                             max(0, min(HEIGHT - 1, event.y)), down)
        lib.sim_game_step(40)

    label.bind("<ButtonPress-1>", lambda event: pointer(event, 1))
    label.bind("<B1-Motion>", lambda event: pointer(event, 1))
    label.bind("<ButtonRelease-1>", lambda event: pointer(event, 0))

    def update():
        lib.sim_game_step(20)
        frame = ctypes.string_at(lib.sim_game_frame(), WIDTH * HEIGHT * 3)
        image = tk.PhotoImage(data=f"P6 {WIDTH} {HEIGHT} 255\n".encode() + frame, format="PPM")
        label.configure(image=image)
        label.image = image
        root.after(20, update)

    def close():
        lib.sim_game_close()
        root.destroy()

    root.protocol("WM_DELETE_WINDOW", close)
    update()
    root.mainloop()


if __name__ == "__main__":
    main()
