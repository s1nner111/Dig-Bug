import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import shutil
import subprocess
import sys
import webbrowser


def emscripten_toolchain(configured_sdk, environment):
    candidates = []
    sdk = environment.get("EMSDK") or configured_sdk
    if sdk:
        candidates.append(Path(sdk) / "upstream" / "emscripten")
    compiler = shutil.which("emcc")
    if compiler:
        candidates.append(Path(compiler).resolve().parent)
    for directory in candidates:
        toolchain = directory / "cmake" / "Modules" / "Platform" / "Emscripten.cmake"
        if toolchain.is_file():
            sdk_root = directory.parent.parent
            config = sdk_root / ".emscripten"
            if config.is_file():
                environment.setdefault("EM_CONFIG", str(config))
            environment["PATH"] = str(directory) + os.pathsep + environment["PATH"]
            environment.setdefault("EMSDK_PYTHON", sys.executable)
            return toolchain
    raise RuntimeError("Emscripten SDK is unavailable. Activate emsdk before starting Dig-Bug.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("cmake")
    parser.add_argument("--sdk")
    parser.add_argument("--ninja")
    parser.add_argument("--build-only", action="store_true")
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    build = source / "build-web"
    site = build / "site"
    environment = os.environ.copy()
    toolchain = emscripten_toolchain(args.sdk, environment)
    ninja = shutil.which("ninja") or args.ninja
    if not ninja:
        raise RuntimeError("Ninja is unavailable. Add ninja to PATH before starting Dig-Bug.")
    subprocess.run(
        [args.cmake, "-S", str(source), "-B", str(build), "-G", "Ninja",
         f"-DCMAKE_MAKE_PROGRAM={ninja}", f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
         "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_TESTING=OFF"],
        check=True, env=environment,
    )
    subprocess.run([args.cmake, "--build", str(build)], check=True, env=environment)
    if not all((site / f"digbug.{extension}").is_file() for extension in ("html", "js", "wasm")):
        raise RuntimeError("The Web build did not produce the expected game files.")
    if args.build_only:
        return
    handler = partial(SimpleHTTPRequestHandler, directory=site)
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        url = f"http://127.0.0.1:{server.server_port}/digbug.html"
        print(f"Dig-Bug: {url}\nPress Ctrl+C to stop the server.", flush=True)
        if not webbrowser.open(url):
            print("No default browser could be opened. Open the link above.", file=sys.stderr)
        server.serve_forever()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"Web launch failed: {error}", file=sys.stderr)
        sys.exit(1)
