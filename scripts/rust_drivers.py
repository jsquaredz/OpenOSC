"""The ZT702S's Rust drivers (rust/zt702s): built with cargo as a static library for the
Cortex-M4F and linked into env:zt702s_firmware. See docs/ZT702S_PORT.md."""
from pathlib import Path
import os
import shutil
import subprocess

TARGET = "thumbv7em-none-eabihf"  # Cortex-M4F, hard float: the AT32F403A, -mfpu=fpv4-sp-d16.
CRATE = "rust/zt702s"
LIBRARY = "openosc_zt702s"  # libopenosc_zt702s.a


class RustBuildError(Exception):
    pass


def cargo():
    found = shutil.which("cargo") or str(Path.home() / ".cargo/bin/cargo")
    if not Path(found).exists():
        raise RustBuildError("cargo not found: install Rust (https://rustup.rs) and run "
                             f"`rustup target add {TARGET}`")
    return found


def own_objects(archive, output, ar):
    """Copy only the crate's own objects (fat LTO: one object holding the drivers and what they use
    of core) from cargo's archive to `output`. Cargo's archive also carries compiler_builtins, whose
    libm and soft-float routines would otherwise answer the calls GCC's LTO adds to the C++ code
    (sin, pow, __aeabi_dcmpeq...) in place of newlib's and libgcc's. Anything the crate itself needs
    from them then comes from newlib and libgcc, or the link fails and says so."""
    members = subprocess.run([ar, "t", str(archive)], capture_output=True, text=True, check=True).stdout.split()
    own = [m for m in members if m.startswith(LIBRARY + "-")]
    if not own:
        raise RustBuildError(f"no {LIBRARY} object in {archive}")
    work = output.parent / "objects"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    subprocess.run([ar, "x", str(archive.resolve()), *own], cwd=work, check=True)
    output.unlink(missing_ok=True)
    subprocess.run([ar, "rcs", str(output.resolve()), *own], cwd=work, check=True)


def build(root, build_dir, ar="arm-none-eabi-ar"):
    """Build the library (cargo is incremental) and return the folder holding the archive to link."""
    target_dir = Path(build_dir) / "rust"
    command = [cargo(), "build", "--release", "--locked", "--offline", "--target", TARGET,
               "--manifest-path", str(Path(root) / CRATE / "Cargo.toml"), "--target-dir", str(target_dir)]
    environment = dict(os.environ)
    environment.pop("RUSTFLAGS", None)  # The profile in Cargo.toml is the whole configuration.
    result = subprocess.run(command, env=environment, capture_output=True, text=True)
    if result.returncode:
        hint = f"\n(run `rustup target add {TARGET}` if the target is missing)" if TARGET in result.stderr else ""
        raise RustBuildError(result.stderr.strip() + hint)
    library = target_dir / TARGET / "release" / f"lib{LIBRARY}.a"
    if not library.exists():
        raise RustBuildError(f"cargo succeeded but {library} is missing")
    linked = target_dir / "link" / library.name
    if not linked.exists() or linked.stat().st_mtime < library.stat().st_mtime:
        linked.parent.mkdir(parents=True, exist_ok=True)
        own_objects(library, linked, ar)
    return linked.parent
