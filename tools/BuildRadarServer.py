"""Build the Windows and Linux x64 RadarServer releases on Windows."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
from urllib.request import urlopen


ROOT = Path(__file__).resolve().parents[1]
RELEASE = ROOT / "x64" / "Release"
CACHE = ROOT / "_scratch" / "radar-cross"


def build_windows():
    msbuild = shutil.which("MSBuild.exe")
    if not msbuild:
        vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
        msbuild = subprocess.check_output(
            [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.Component.MSBuild",
             "-find", r"MSBuild\**\Bin\MSBuild.exe", "-utf8"],
            encoding="utf-8",
        ).strip()
    if not msbuild:
        raise RuntimeError("Install Visual Studio 2022 C++ Build Tools or use --target linux")
    subprocess.run(
        [msbuild, ROOT / "AFG-Cheat-SJZ.sln", "-t:RadarServer", "-p:Configuration=Release",
         "-p:Platform=x64", "-nologo", "-verbosity:minimal"],
        check=True,
    )
    print(f"Windows x64: {RELEASE / 'RadarServer.exe'}")


def dependency(name, extension, url, sha256):
    destination = CACHE / name
    if destination.is_dir():
        return destination

    # Publish only a complete, verified extraction so an interrupted download is retryable.
    with tempfile.TemporaryDirectory(dir=CACHE) as temp:
        archive = Path(temp) / (name + extension)
        print(f"Downloading {name} ...", flush=True)
        with urlopen(url, timeout=120) as response, archive.open("wb") as output:
            shutil.copyfileobj(response, output)
        with archive.open("rb") as source:
            if hashlib.file_digest(source, "sha256").hexdigest() != sha256:
                raise RuntimeError(f"SHA-256 mismatch for {name}")
        shutil.unpack_archive(archive, temp)
        (Path(temp) / name).rename(destination)
    return destination


def linux_permissions(member):
    # Windows has no executable bit. Set it in the tar header before transfer.
    member.mode = 0o755 if member.isdir() or member.name == "RadarServer" else 0o644
    return member


def build_linux():
    CACHE.mkdir(parents=True, exist_ok=True)
    zig = dependency(
        "zig-x86_64-windows-0.14.1", ".zip",
        "https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip",
        "554f5378228923ffd558eac35e21af020c73789d87afeabf4bfd16f2e6feed2c",
    ) / "zig.exe"
    zlib = dependency(
        "zlib-1.4", ".tar.gz",
        "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.4",
        "4331355048e286908260fdbeaa0b8cf75ceaf2907c75855a093a6487c7032aaa",
    )
    target = ["-target", "x86_64-linux-musl", "-O2", "-DNDEBUG"]
    inflate_sources = ["adler32.c", "crc32.c", "inffast.c", "inflate.c", "inftrees.c", "zutil.c"]
    with tempfile.TemporaryDirectory(dir=CACHE) as temp:
        work = Path(temp)
        env = dict(os.environ, TMPDIR=temp, ZIG_GLOBAL_CACHE_DIR=str(CACHE / "cache"),
                   ZIG_LOCAL_CACHE_DIR=str(work / "local-cache"))
        subprocess.run(
            [zig, "cc", *target, "-c", *(zlib / name for name in inflate_sources), "-o", "zlib.o"],
            cwd=work, env=env, check=True,
        )
        subprocess.run(
            [zig, "c++", *target, "-std=c++17", "-Wall", "-Wextra", "-static", "-s", "-pthread",
             "-I", ROOT / "Radar", "-I", zlib, ROOT / "Server/RadarServer.cpp", "zlib.o",
             "-o", "RadarServer"],
            cwd=work, env=env, check=True,
        )
        binary = work / "RadarServer"
        package = work / "RadarServer-linux-x64.tar.gz"
        with tarfile.open(package, "w:gz") as archive:
            archive.add(binary, "RadarServer", filter=linux_permissions)
            archive.add(ROOT / "web", "web", filter=linux_permissions)
        RELEASE.mkdir(parents=True, exist_ok=True)
        shutil.copytree(ROOT / "web", RELEASE / "web", dirs_exist_ok=True)
        binary.replace(RELEASE / binary.name)
        package.replace(RELEASE / package.name)
        print(f"Linux x64: {RELEASE / binary.name}")
        print(f"Linux package: {RELEASE / package.name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("all", "windows", "linux"), default="all")
    args = parser.parse_args()
    if args.target in ("windows", "all"):
        build_windows()
    if args.target in ("linux", "all"):
        build_linux()
