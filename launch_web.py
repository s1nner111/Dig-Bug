import argparse
from functools import partial
import hashlib
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import urllib.request
import webbrowser
import zipfile


def download(url, destination, expected_hash):
    with urllib.request.urlopen(url, timeout=120) as response:
        with destination.open("wb") as target:
            shutil.copyfileobj(response, target)
    if hashlib.sha256(destination.read_bytes()).hexdigest() != expected_hash:
        raise RuntimeError(f"Checksum mismatch: {url}")


def require_x64():
    if platform.machine().lower() not in ("amd64", "x86_64") or struct.calcsize("P") != 8:
        raise RuntimeError("Automatic Web tool installation requires a 64-bit x86 host.")


def install_ninja(cache):
    require_x64()
    if sys.platform == "win32":
        archive_name = "ninja-win.zip"
        checksum = "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65"
        executable = "ninja.exe"
    elif sys.platform == "linux":
        archive_name = "ninja-linux.zip"
        checksum = "5749cbc4e668273514150a80e387a957f933c6ed3f5f11e03fb30955e2bbead6"
        executable = "ninja"
    else:
        raise RuntimeError("Automatic Ninja installation is available on Windows and Linux.")
    target = cache / "ninja-1.13.2" / executable
    if target.is_file():
        return str(target)
    print("Downloading Ninja...", flush=True)
    with tempfile.TemporaryDirectory(dir=cache) as temporary:
        archive = Path(temporary) / archive_name
        url = f"https://github.com/ninja-build/ninja/releases/download/v1.13.2/{archive_name}"
        download(url, archive, checksum)
        with zipfile.ZipFile(archive) as package:
            binary = Path(temporary) / executable
            binary.write_bytes(package.read(executable))
            binary.chmod(0o755)
        target.parent.mkdir(exist_ok=True)
        binary.replace(target)
    return str(target)


def install_emsdk(cache, environment):
    require_x64()
    if sys.platform not in ("win32", "linux"):
        raise RuntimeError("Automatic Emscripten installation is available on Windows and Linux.")
    sdk = cache / "emsdk-4.0.21"
    if not (sdk / "emsdk.py").is_file():
        print("Downloading Emscripten SDK...", flush=True)
        with tempfile.TemporaryDirectory(dir=cache) as temporary:
            archive = Path(temporary) / "emsdk.zip"
            revision = "b2436aafa7351ee1b581f15841f1b45ed716a279"
            download(f"https://codeload.github.com/emscripten-core/emsdk/zip/{revision}",
                     archive, "50337b02bb1a22cb302d8e9a61b896bf5e8766f644e5150004dcdebe45b3d997")
            with zipfile.ZipFile(archive) as package:
                package.extractall(temporary)
            (Path(temporary) / f"emsdk-{revision}").rename(sdk)
    if not (sdk / ".digbug-ready").is_file():
        print("Installing Emscripten 4.0.21. The first download may take several minutes.", flush=True)
        command = [sys.executable, str(sdk / "emsdk.py")]
        sdk_environment = environment.copy()
        sdk_environment["EMSDK"] = str(sdk)
        sdk_environment.pop("EM_CONFIG", None)
        subprocess.run(command + ["install", "4.0.21"], cwd=sdk, env=sdk_environment, check=True)
        subprocess.run(command + ["activate", "4.0.21", "--embedded"],
                       cwd=sdk, env=sdk_environment, check=True)
        (sdk / ".digbug-ready").touch()
    return sdk / "upstream" / "emscripten"


def emscripten_toolchain(configured_sdk, environment, cache):
    candidates = []
    sdk = environment.get("EMSDK") or configured_sdk
    if sdk:
        candidates.append(Path(sdk) / "upstream" / "emscripten")
    compiler = shutil.which("emcc")
    if compiler:
        candidates.append(Path(compiler).resolve().parent)
    if not any((directory / "cmake" / "Modules" / "Platform" / "Emscripten.cmake").is_file()
               for directory in candidates):
        candidates.append(install_emsdk(cache, environment))
    for directory in candidates:
        toolchain = directory / "cmake" / "Modules" / "Platform" / "Emscripten.cmake"
        if toolchain.is_file():
            sdk_root = directory.parent.parent
            config = sdk_root / ".emscripten"
            if config.is_file():
                environment["EM_CONFIG"] = str(config)
                environment["EMSDK"] = str(sdk_root)
                sdk_python = next((sdk_root / "python").glob("*/python.exe"), None)
                if sdk_python:
                    environment["EMSDK_PYTHON"] = str(sdk_python)
            environment["PATH"] = os.pathsep.join(
                (str(directory), str(Path(sys.executable).parent), environment["PATH"]))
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
    cache = source / "build-tools"
    cache.mkdir(exist_ok=True)
    environment = os.environ.copy()
    toolchain = emscripten_toolchain(args.sdk, environment, cache)
    ninja = shutil.which("ninja")
    bundled_ninja = source / "tools" / "ninja" / ("ninja.exe" if sys.platform == "win32" else "ninja")
    if not ninja and bundled_ninja.is_file():
        ninja = str(bundled_ninja)
    if not ninja and args.ninja and Path(args.ninja).is_file():
        ninja = args.ninja
    if not ninja:
        ninja = install_ninja(cache)
    build = source / ("build-web-auto" if cache in toolchain.parents else "build-web")
    site = build / "site"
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
