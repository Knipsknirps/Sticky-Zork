#!/usr/bin/env python3
"""Interactive native LVGL prototype. The host does not emulate Sticky hardware."""

import argparse
import ctypes
import pathlib
import sys

WIDTH, HEIGHT = 800, 480
LIBRARY_NAME = "libsticky_lvgl_sim.dylib" if sys.platform == "darwin" else "libsticky_lvgl_sim.so"


def load_library(path):
    lib = ctypes.CDLL(str(path))
    lib.sim_init.restype = ctypes.c_int
    lib.sim_step.argtypes = [ctypes.c_uint]
    lib.sim_pointer.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int]
    lib.sim_frame.restype = ctypes.POINTER(ctypes.c_ubyte)
    if not lib.sim_init():
        raise RuntimeError("Unable to initialize the LVGL simulator")
    return lib


def main():
    import tkinter as tk

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library", type=pathlib.Path,
                        default=pathlib.Path(__file__).parent / "build" / LIBRARY_NAME)
    args = parser.parse_args()
    lib = load_library(args.library.resolve())
    root = tk.Tk()
    root.title("Sticky LVGL keyboard prototype")
    root.resizable(False, False)
    label = tk.Label(root, borderwidth=0)
    label.pack()

    def pointer(event, down):
        lib.sim_pointer(max(0, min(WIDTH - 1, event.x)),
                        max(0, min(HEIGHT - 1, event.y)), down)
        lib.sim_step(40)

    label.bind("<ButtonPress-1>", lambda event: pointer(event, 1))
    label.bind("<B1-Motion>", lambda event: pointer(event, 1))
    label.bind("<ButtonRelease-1>", lambda event: pointer(event, 0))

    def update():
        lib.sim_step(20)
        frame = ctypes.string_at(lib.sim_frame(), WIDTH * HEIGHT * 3)
        image = tk.PhotoImage(data=f"P6 {WIDTH} {HEIGHT} 255\n".encode() + frame, format="PPM")
        label.configure(image=image)
        label.image = image
        root.after(20, update)

    update()
    root.mainloop()


if __name__ == "__main__":
    main()
