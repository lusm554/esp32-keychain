"""Run the ESP32 sketch and its browser preview using Python 3 and a C++17 compiler."""

import ctypes
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import webbrowser

PREVIEW = Path(__file__).resolve().parent
SKETCH = PREVIEW.parent / "firmware" / "Lily" / "Lily.ino"
SETTINGS = Path.home() / ".esp32-keychain" / "preview-palette"
URL = "http://localhost:8080/preview"
SavePalette = ctypes.CFUNCTYPE(ctypes.c_bool, ctypes.c_int)
Frame = ctypes.c_uint8 * (240 * 240 * 4)


def compile_sketch(build):
    stem = Path(build) / "esp32_preview"
    args = [str(PREVIEW / "BrowserPreview.cpp"), str(SKETCH)]
    flags = ["ESP32_PREVIEW", "ESP32_BROWSER_PREVIEW"]
    msvc = shutil.which("cl") if sys.platform == "win32" else None
    if msvc:
        library = stem.with_suffix(".dll")
        command = [msvc, "/nologo", "/std:c++17", "/utf-8", "/EHsc", "/O2",
                   "/LD", "/I" + str(PREVIEW), *["/D" + flag for flag in flags],
                   "/TP", *args, "/Fe:" + str(library)]
    else:
        compiler = shutil.which("g++") or shutil.which("clang++")
        if not compiler:
            raise RuntimeError("Нужен компилятор C++17 в PATH: g++, clang++ или MSVC cl.")
        library = stem.with_suffix(".dll" if sys.platform == "win32" else ".so")
        command = [compiler, "-std=c++17", "-O2", "-shared",
                   *(["-pthread", "-fPIC"] if sys.platform != "win32" else []), "-I", str(PREVIEW), *["-D" + flag for flag in flags],
                   "-x", "c++", *args, "-o", str(library)]
    subprocess.run(command, cwd=build, check=True)
    lib = ctypes.CDLL(str(library))
    lib.startPreview.argtypes = [ctypes.c_int, SavePalette]
    lib.stepPreview.argtypes = []
    lib.pressPreviewBoot.argtypes = []
    lib.readPreview.argtypes = [ctypes.POINTER(ctypes.c_uint8)]
    string_out = ctypes.POINTER(ctypes.c_char_p)
    lib.requestPreview.argtypes = [
        ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32, string_out, string_out,
    ]
    lib.requestPreview.restype = ctypes.c_int
    for func in (lib.startPreview, lib.stepPreview, lib.pressPreviewBoot, lib.readPreview):
        func.restype = None
    return lib


def load_palette():
    try:
        return int(SETTINGS.read_text(encoding="ascii"))
    except (OSError, ValueError):
        return 0


@SavePalette
def save_palette(value):
    try:
        SETTINGS.parent.mkdir(parents=True, exist_ok=True)
        temporary = SETTINGS.with_suffix(".tmp")
        temporary.write_text(str(value), encoding="ascii")
        temporary.replace(SETTINGS)
        return True
    except OSError:
        return False


def serve(lib):
    lock = threading.Lock()
    stopped = threading.Event()
    frame = Frame()
    page = (PREVIEW / "browser.html").read_bytes()

    class Request(BaseHTTPRequestHandler):
        def do_GET(self):
            self.respond()

        def do_POST(self):
            self.respond()

        def respond(self):
            with lock:
                if self.command == "GET" and self.path == "/preview":
                    status, content_type, body = 200, "text/html; charset=utf-8", page
                elif self.command == "GET" and self.path == "/preview/frame":
                    lib.readPreview(frame)
                    status, content_type, body = 200, "application/octet-stream", bytes(frame)
                elif self.command == "POST" and self.path == "/preview/boot":
                    lib.pressPreviewBoot()
                    status, content_type, body = 200, "text/plain", b""
                else:
                    address = int(ipaddress.IPv4Address(self.client_address[0]))
                    content = ctypes.c_char_p()
                    mime = ctypes.c_char_p()
                    status = lib.requestPreview(self.command.encode(), self.path.encode(), address,
                                                ctypes.byref(content), ctypes.byref(mime))
                    content_type, body = mime.value.decode(), content.value
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            try:
                self.wfile.write(body)
            except (BrokenPipeError, ConnectionResetError):
                pass

        def log_message(self, *_):
            pass

    def animate():
        while not stopped.is_set():
            with lock:
                lib.stepPreview()
            stopped.wait(0.001)

    with ThreadingHTTPServer(("127.0.0.1", 8080), Request) as server:
        lib.startPreview(load_palette(), save_palette)
        sketch = threading.Thread(target=animate)
        sketch.start()
        print(URL, flush=True)
        threading.Thread(target=webbrowser.open, args=(URL,), daemon=True).start()
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            stopped.set()
            sketch.join()


if __name__ == "__main__":
    try:
        with tempfile.TemporaryDirectory(prefix="esp32-browser-") as build:
            library = compile_sketch(build)
            try:
                serve(library)
            finally:
                if sys.platform == "win32":
                    # Windows holds the DLL file open until FreeLibrary.
                    import _ctypes
                    _ctypes.FreeLibrary(library._handle)
    except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
