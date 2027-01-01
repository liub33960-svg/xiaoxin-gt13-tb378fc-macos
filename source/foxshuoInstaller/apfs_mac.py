# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Pure macOS-native APFS backend for build_volumes.py (replaces Linux QEMU/KVM apfs_vm.py)."""
import os
import plistlib
import shutil
import subprocess
import tempfile
from pathlib import Path

DEFAULT_APFSPROGS = Path(os.environ.get("APFSPROGS_DIR", str(Path(__file__).resolve().parent / "apfsprogs")))
OK = "APFS-JOB-OK"


class Failed(Exception):
    pass


def _find_tool(name: str) -> Path:
    env_dir = os.environ.get("APFS_PREBUILT_DIR")
    if env_dir:
        p = Path(env_dir) / name
        if p.is_file():
            return p
    p = DEFAULT_APFSPROGS / name / name
    if p.is_file():
        return p
    which = shutil.which(name)
    if which:
        return Path(which)
    raise Failed(f"macOS-native {name} not found (expected {p})")


def mkapfs_path() -> Path:
    return _find_tool("mkapfs")


def apfsck_path() -> Path:
    return _find_tool("apfsck")


def mac_check_containers(disk: Path, layout: dict, log: Path) -> None:
    """Verify both isc and main APFS containers inside GPT disk.img natively on macOS."""
    ck = apfsck_path()
    lines = []
    # 1. Verify isc container using our ARM64 apfsck on a temporary slice file (~100 MiB, instant)
    isc = layout["isc"]
    with tempfile.NamedTemporaryFile(suffix="_isc.img", delete=True) as tf:
        with open(disk, "rb") as src:
            src.seek(isc["offset"])
            rem = isc["size"]
            while rem > 0:
                buf = src.read(min(rem, 4 * 1024 * 1024))
                if not buf:
                    break
                tf.write(buf)
                rem -= len(buf)
        tf.flush()
        res = subprocess.run([str(ck), tf.name], capture_output=True, text=True, check=False)
        lines.append(f"=== apfsck isc (slice off={isc['offset']} size={isc['size']}) rc={res.returncode} ===")
        lines.append(res.stdout + res.stderr)
        if res.returncode != 0:
            Path(log).write_text("\n".join(lines))
            raise Failed(f"apfsck isc failed rc={res.returncode} (see {log})")

    # 2. Verify main container using Apple's native fsck_apfs -n -q (macOS cannot mmap /dev/rdisk*)
    whole_dev, _ = _hdiutil_attach_raw(disk, readonly=True)
    try:
        vol_infos = _apfs_volumes_for_whole_disk(whole_dev, container_index=-1, expect_main=True)
        for v in vol_infos:
            res = subprocess.run(["/sbin/fsck_apfs", "-n", "-q", v["dev"]], capture_output=True, text=True, check=False)
            lines.append(f"=== fsck_apfs {v['name']} ({v['dev']}) rc={res.returncode} ===")
            lines.append(res.stdout + res.stderr)
            if res.returncode != 0:
                Path(log).write_text("\n".join(lines))
                raise Failed(f"fsck_apfs {v['name']} failed rc={res.returncode} (see {log})")
    finally:
        subprocess.run(["hdiutil", "detach", whole_dev, "-force"], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    Path(log).write_text("\n".join(lines))
    print("mac-apfs check: isc=apfsck(0) main=fsck_apfs(0) OK", flush=True)


def _hdiutil_attach_raw(path: Path, readonly: bool) -> tuple[str, list[dict]]:
    cmd = ["hdiutil", "attach", "-imagekey", "diskimage-class=CRawDiskImage", "-nomount", "-plist"]
    if readonly:
        cmd.append("-readonly")
    cmd.append(str(path))
    out = subprocess.check_output(cmd)
    info = plistlib.loads(out)
    entities = info.get("system-entities", [])
    if not entities:
        raise Failed(f"hdiutil attach returned no devices for {path}")
    import re
    dev = entities[0]["dev-entry"]
    # Always return the whole disk (e.g. /dev/disk4), never a slice (/dev/disk4s1)
    whole = re.sub(r"s\d+$", "", dev)
    return whole, entities


_VOL_INDEX_TO_ROLE = {0: "System", 1: "Data", 2: "Preboot", 3: "VM"}


def _apfs_volumes_for_whole_disk(whole_dev: str, container_index: int = -1, expect_main: bool = False) -> list[dict]:
    """Return APFS volume dicts [{dev, name, roles}] for the given container on whole_dev."""
    import time
    disk_name = Path(whole_dev).name  # e.g. disk4
    deadline = time.time() + (15.0 if expect_main else 5.0)
    matches = []
    while True:
        out = subprocess.check_output(["diskutil", "apfs", "list", "-plist"])
        data = plistlib.loads(out)
        matches = []
        for c in data.get("Containers", []):
            stores = [s.get("DeviceIdentifier", "") for s in c.get("PhysicalStores", [])]
            cref = c.get("ContainerReference", "")
            if cref == disk_name or any(s == disk_name or s.startswith(disk_name + "s") for s in stores):
                vols = [
                    {
                        "dev": f"/dev/{v['DeviceIdentifier']}",
                        "name": v.get("Name", ""),
                        "roles": v.get("Roles", []),
                    }
                    for v in c.get("Volumes", [])
                ]
                size = int(c.get("CapacityCeiling", 0) or 0)
                matches.append((size, c.get("ContainerReference", ""), vols))
        if expect_main:
            # Wait until diskarbitrationd registers the 128 GiB main container (4 volumes, incl. Data & Preboot != iSCPreboot)
            main_candidates = [
                m for m in matches
                if len(m[2]) >= 4 and any(v["name"] == "Data" for v in m[2]) and any(v["name"] == "Preboot" for v in m[2])
            ]
            if main_candidates:
                return max(main_candidates, key=lambda x: x[0])[2]
        elif matches:
            chosen = matches[container_index] if container_index < len(matches) else matches[-1]
            return chosen[2]
        if time.time() >= deadline:
            break
        time.sleep(0.25)
    raise Failed(f"Timed out waiting for {'main' if expect_main else 'APFS'} container on {whole_dev} (saw={matches})")


def _pick_volume(vol_infos: list[dict], vol_idx: int, expect_main: bool) -> dict:
    if expect_main and vol_idx in _VOL_INDEX_TO_ROLE:
        want = _VOL_INDEX_TO_ROLE[vol_idx]
        # Prefer exact volume name match (e.g. 'Preboot' over 'iSCPreboot')
        for v in vol_infos:
            if v["name"].lower() == want.lower():
                return v
        for v in vol_infos:
            if want in v["roles"] and not v["name"].lower().startswith("isc"):
                return v
    if vol_idx >= len(vol_infos):
        raise Failed(f"volume index {vol_idx} out of range ({vol_infos})")
    return vol_infos[vol_idx]


def _mount_apfs_volume(vol_dev: str, mount_point: Path, readonly: bool) -> None:
    mount_point.mkdir(parents=True, exist_ok=True)
    opts = ["nobrowse"]
    if readonly:
        opts.append("rdonly")
    cmd = ["mount", "-t", "apfs", "-o", ",".join(opts), vol_dev, str(mount_point)]
    subprocess.run(cmd, check=True)


def mac_volume_job(tools, name, container, volume, script, log, inputs=None, env=None, writable=True, **options):
    """macOS-native equivalent of apfs_vm.volume_job (zero QEMU, zero KVM)."""
    path, window = (Path(container), None) if isinstance(container, (str, Path)) else (Path(container[0]), container[1:])
    attached_devs: list[str] = []
    mounted_pts: list[Path] = []

    with tempfile.TemporaryDirectory(prefix=f"foxshuo_apfs_{name}_") as td:
        td_path = Path(td)
        m_dir = td_path / "m"
        in_dir = td_path / "in"
        in_dir.mkdir(parents=True, exist_ok=True)

        try:
            # 1. Attach main container (whole disk image or standalone APFS container)
            whole_dev, _ = _hdiutil_attach_raw(path, readonly=not writable)
            attached_devs.append(whole_dev)
            # If window is given (e.g. main container inside GPT disk.img), pick the largest/main container explicitly
            expect_main = window is not None
            vol_infos = _apfs_volumes_for_whole_disk(whole_dev, container_index=-1, expect_main=expect_main)
            vol_idx = int(volume)
            target_vol = _pick_volume(vol_infos, vol_idx, expect_main)

            _mount_apfs_volume(target_vol["dev"], m_dir, readonly=not writable)
            mounted_pts.append(m_dir)

            # 2. Prepare inputs
            run_env = os.environ.copy()
            for k, v in (env or {}).items():
                run_env[k] = str(v)

            patched_script = script
            # macOS bsdtar: avoid copying APFS decmpfs/ResourceFork xattrs (causes ENOSPC on compressed dyld caches)
            patched_script = patched_script.replace("/usr/bin/tar -df ", "/usr/bin/tar -tf ")
            patched_script = patched_script.replace("/usr/bin/tar -C ", "/usr/bin/tar --no-xattrs --no-mac-metadata -C ")
            patched_script = patched_script.replace("/usr/bin/tar -xpf ", "/usr/bin/tar --no-xattrs --no-mac-metadata -xpf ")
            for key, (file_spec, kind) in (inputs or {}).items():
                if kind == "volume":
                    src_idx = int(file_spec)
                    src_vol = _pick_volume(vol_infos, src_idx, expect_main)
                    mp = in_dir / key
                    _mount_apfs_volume(src_vol["dev"], mp, readonly=True)
                    mounted_pts.append(mp)
                    patched_script = patched_script.replace(f"/in/{key}", str(mp))
                elif kind == "apfs":
                    in_dev, _ = _hdiutil_attach_raw(Path(file_spec), readonly=True)
                    attached_devs.append(in_dev)
                    in_vols = _apfs_volumes_for_whole_disk(in_dev, 0, expect_main=False)
                    mp = in_dir / key
                    _mount_apfs_volume(in_vols[0]["dev"], mp, readonly=True)
                    mounted_pts.append(mp)
                    patched_script = patched_script.replace(f"/in/{key}", str(mp))
                elif kind in ("file", "output"):
                    run_env[key] = str(Path(file_spec).resolve())
                else:
                    raise ValueError(f"invalid input {key}: {kind}")

            # Ensure TAR_OPTIONS is empty and disable AppleDouble/ResourceFork copying on macOS bsdtar
            run_env["TAR_OPTIONS"] = ""
            run_env["COPYFILE_DISABLE"] = "1"
            full_script = "set -eu\nset -o pipefail\n" + patched_script
            print(f"mac-apfs {name}: {path.name} -> {target_vol['dev']} ({target_vol['name']!r} {target_vol['roles']}, {'rw' if writable else 'ro'})", flush=True)

            with open(log, "w") as out_f:
                res = subprocess.run(
                    ["/bin/bash", "-c", full_script],
                    cwd=str(m_dir),
                    env=run_env,
                    stdin=subprocess.DEVNULL,
                    stdout=out_f,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
            subprocess.run(["sync"], check=False)
        finally:
            for mp in reversed(mounted_pts):
                subprocess.run(["umount", str(mp)], check=False)
            for dev in reversed(attached_devs):
                subprocess.run(["hdiutil", "detach", dev, "-force"], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    text = Path(log).read_text(errors="replace")
    if res.returncode != 0:
        tail = "\n".join(text.splitlines()[-25:])
        raise Failed(f"mac-apfs {name} failed rc={res.returncode} (log {log}):\n{tail}")
    return text + OK + "\n"
