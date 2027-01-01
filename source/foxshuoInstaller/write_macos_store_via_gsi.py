#!/usr/bin/env python3
"""Safe batched-streaming Android sparse writer over adb root for /dev/block/by-name/macos.

Guarantees:
  1. Parses RAW/FILL/DONT_CARE strictly; skips DONT_CARE without zeroing.
  2. Verifies target is /dev/block/by-name/macos with exact size 0x2079DFB000 (139483656192 B).
  3. Transfers <=1 GiB batches, checks device-side SHA-256 before writing each batch from local file (no short-read risk).
  4. Commits macos-store-header.simg block 0 LAST only after all data batches succeed.
  5. Reads back block 0, first RAW chunk (bitmap), last RAW chunk, and 8 random RAW chunks to verify SHA-256.
  6. Never touches boot_b, persist, or any other partition.
"""
import hashlib
import os
import random
import struct
import subprocess
import sys
import tempfile
import time

STORE_SIMG = sys.argv[1] if len(sys.argv) > 1 else "./foxshuo128g系统/macos-store.simg"
HEADER_SIMG = sys.argv[2] if len(sys.argv) > 2 else "./foxshuo128g系统/macos-store-header.simg"
TARGET_DEV = "/dev/block/by-name/macos"
EXPECTED_BYTES = 0x2079DFB000  # 139,483,656,192
BATCH_MAX_BYTES = 1024 * 1024 * 1024  # 1 GiB per batch (fits comfortably in 4 GiB DSU userdata)
BLK = 4096


def run(cmd, check=True, capture=False):
    res = subprocess.run(cmd, check=False, capture_output=capture, text=capture)
    if check and res.returncode != 0:
        err = res.stderr.strip() if capture and res.stderr else ""
        raise RuntimeError(f"Command failed (rc={res.returncode}): {' '.join(cmd)}\n{err}")
    return res


def adb_shell(script, capture=True):
    return run(["adb", "shell", script], check=True, capture=capture)


def parse_simg_chunks(path):
    raw_chunks = []  # list of (chunk_idx, out_blk, nblks, file_offset)
    with open(path, "rb") as f:
        hdr = f.read(28)
        magic, maj, minv, fhdr_sz, chdr_sz, bsz, total_blocks, chunks, _ = struct.unpack("<IHHHHIIII", hdr)
        assert magic == 0xED26FF3A and bsz == BLK and fhdr_sz == 28 and chdr_sz == 12
        assert total_blocks * BLK == EXPECTED_BYTES, f"total_blocks mismatch: {total_blocks*BLK:#x}"
        cur_blk = 0
        for idx in range(chunks):
            ctype, _, cblocks, ctotal = struct.unpack("<HHII", f.read(12))
            plen = ctotal - 12
            if ctype == 0xCAC1:  # RAW
                assert plen == cblocks * BLK
                raw_chunks.append((idx, cur_blk, cblocks, f.tell()))
                f.seek(plen, 1)
            elif ctype == 0xCAC2:  # FILL
                raise RuntimeError("Unexpected FILL chunk (expected 0 FILL chunks per dry-run)")
            elif ctype == 0xCAC3:  # DONT_CARE -> skip without writing
                assert plen == 0
            elif ctype == 0xCAC4:  # CRC32
                f.seek(4, 1)
            else:
                raise RuntimeError(f"Unknown chunk type 0x{ctype:x}")
            cur_blk += cblocks
        assert cur_blk == total_blocks
    return raw_chunks


def main():
    t_start = time.time()
    print(f"=== 开始写入 /dev/block/by-name/macos ({time.strftime('%Y-%m-%d %H:%M:%S')}) ===", flush=True)

    # Gate 2: Verify root & exact target size
    uid_out = adb_shell("id").stdout.strip()
    print(f"device id: {uid_out}", flush=True)
    assert "uid=0(root)" in uid_out, "Not running as root!"
    real_dev = adb_shell(f"readlink -f {TARGET_DEV}").stdout.strip()
    dev_sz = int(adb_shell(f"blockdev --getsize64 {TARGET_DEV}").stdout.strip())
    print(f"target: {TARGET_DEV} -> {real_dev}, size={dev_sz} (0x{dev_sz:x})", flush=True)
    assert dev_sz == EXPECTED_BYTES, f"Target size mismatch: {dev_sz} != {EXPECTED_BYTES}"

    # Parse store chunks
    raw_chunks = parse_simg_chunks(STORE_SIMG)
    total_raw_bytes = sum(c[2] * BLK for c in raw_chunks)
    print(f"Parsed {len(raw_chunks)} RAW chunks ({total_raw_bytes/(1024**3):.2f} GiB), DONT_CARE skipped.", flush=True)

    # Group into <= 1 GiB batches
    batches = []
    cur_batch = []
    cur_bytes = 0
    for c in raw_chunks:
        cbytes = c[2] * BLK
        if cur_batch and cur_bytes + cbytes > BATCH_MAX_BYTES:
            batches.append(cur_batch)
            cur_batch = []
            cur_bytes = 0
        cur_batch.append(c)
        cur_bytes += cbytes
    if cur_batch:
        batches.append(cur_batch)
    print(f"Grouped into {len(batches)} batches (<= 1 GiB each).", flush=True)

    # Write batches
    written_bytes = 0
    with open(STORE_SIMG, "rb") as sf, tempfile.TemporaryDirectory(prefix="zhiyu_simg_") as td:
        for bi, batch in enumerate(batches, 1):
            bt0 = time.time()
            bin_path = os.path.join(td, "batch.bin")
            map_path = os.path.join(td, "batch.map")
            h = hashlib.sha256()
            in_blk = 0
            with open(bin_path, "wb") as bf, open(map_path, "w") as mf:
                for _, out_blk, nblks, foff in batch:
                    sf.seek(foff)
                    rem = nblks * BLK
                    while rem > 0:
                        buf = sf.read(min(rem, 4 * 1024 * 1024))
                        assert buf, "Unexpected EOF reading store simg"
                        bf.write(buf)
                        h.update(buf)
                        rem -= len(buf)
                    mf.write(f"{in_blk} {out_blk} {nblks}\n")
                    in_blk += nblks
            batch_bytes = in_blk * BLK
            mac_sha = h.hexdigest()

            # Push batch to device
            run(["adb", "push", bin_path, "/data/local/tmp/batch.bin"], capture=True)
            run(["adb", "push", map_path, "/data/local/tmp/batch.map"], capture=True)

            # Verify SHA-256 on device before writing
            dev_sha = adb_shell("sha256sum /data/local/tmp/batch.bin").stdout.split()[0].strip()
            if dev_sha != mac_sha:
                raise RuntimeError(f"Batch {bi} SHA-256 mismatch! mac={mac_sha} dev={dev_sha}")

            # Write all chunks in this batch from local file to /dev/block/by-name/macos
            adb_shell(
                f"set -e; while read inb outb cnt; do "
                f"dd if=/data/local/tmp/batch.bin of={TARGET_DEV} bs=4096 skip=$inb seek=$outb count=$cnt conv=notrunc status=none; "
                f"done < /data/local/tmp/batch.map; rm -f /data/local/tmp/batch.bin /data/local/tmp/batch.map"
            )
            written_bytes += batch_bytes
            elapsed = time.time() - t_start
            pct = written_bytes * 100.0 / total_raw_bytes
            print(
                f"  [Batch {bi:2d}/{len(batches)}] {len(batch):4d} chunks, {batch_bytes/(1024**2):6.1f} MiB, "
                f"sha={mac_sha[:12]} OK | {pct:5.1f}% ({elapsed:.0f}s elapsed, batch {time.time()-bt0:.1f}s)",
                flush=True,
            )

    # Gate 3: Commit header block 0 LAST
    print("\n=== 检查点 3: 最后写入 macos-store-header.simg 块 0 ===", flush=True)
    hdr_chunks = parse_simg_chunks(HEADER_SIMG)
    assert len(hdr_chunks) == 1 and hdr_chunks[0][1] == 0 and hdr_chunks[0][2] == 1
    with open(HEADER_SIMG, "rb") as hf:
        hf.seek(hdr_chunks[0][3])
        block0 = hf.read(BLK)
    assert len(block0) == BLK and block0[:8] == b"SHNGDATA" and block0[64:72] == b"SHNGEXT1"
    block0_sha = hashlib.sha256(block0).hexdigest()
    with tempfile.TemporaryDirectory(prefix="zhiyu_hdr_") as td:
        b0_path = os.path.join(td, "block0.bin")
        with open(b0_path, "wb") as f:
            f.write(block0)
        run(["adb", "push", b0_path, "/data/local/tmp/block0.bin"], capture=True)
        adb_shell(
            f"set -e; dd if=/data/local/tmp/block0.bin of={TARGET_DEV} bs=4096 seek=0 count=1 conv=notrunc conv=fsync status=none; "
            f"sync; rm -f /data/local/tmp/block0.bin"
        )
    print(f"Committed block 0 (SHNGDATA+SHNGEXT1), expected sha256={block0_sha}", flush=True)

    # Gate 4: Read-back verification (block 0, first RAW bitmap, last RAW chunk, 8 random RAW chunks)
    print("\n=== 检查点 4: 读回校验 (块0 + 首块 + 尾块 + 8 个随机块) ===", flush=True)
    # 1) Block 0
    rb_b0 = adb_shell(f"dd if={TARGET_DEV} bs=4096 skip=0 count=1 status=none | sha256sum").stdout.split()[0].strip()
    print(f"  [block 0  ] expect={block0_sha} | readback={rb_b0} | {'OK' if rb_b0 == block0_sha else 'MISMATCH'}", flush=True)
    assert rb_b0 == block0_sha, "Block 0 readback SHA-256 mismatch!"

    # 2) First RAW chunk (skip block 0 which header just overwrote, check blocks 1..1024 bitmap)
    sample_specs = [("first_bitmap", 1, 1024, raw_chunks[0][3] + BLK)]
    # 3) Last RAW chunk
    last_c = raw_chunks[-1]
    sample_specs.append(("last_raw", last_c[1], last_c[2], last_c[3]))
    # 4) 8 deterministic-random middle RAW chunks
    rng = random.Random(20261229)
    mid_picks = sorted(rng.sample(raw_chunks[1:-1], 8), key=lambda x: x[1])
    for idx_i, (_, ob, nb, foff) in enumerate(mid_picks, 1):
        # verify up to 256 blocks (1 MiB) of each sampled chunk for fast thorough check
        chk_nb = min(nb, 256)
        sample_specs.append((f"rand_{idx_i}", ob, chk_nb, foff))

    with open(STORE_SIMG, "rb") as sf:
        for label, ob, nb, foff in sample_specs:
            sf.seek(foff)
            exp_sha = hashlib.sha256(sf.read(nb * BLK)).hexdigest()
            rb_sha = adb_shell(f"dd if={TARGET_DEV} bs=4096 skip={ob} count={nb} status=none | sha256sum").stdout.split()[0].strip()
            ok = (rb_sha == exp_sha)
            print(f"  [{label:12s}] blk={ob:8d} cnt={nb:4d} | expect={exp_sha[:16]} | readback={rb_sha[:16]} | {'OK' if ok else 'MISMATCH'}", flush=True)
            assert ok, f"Readback mismatch on {label} (blk={ob}, cnt={nb})!"

    print(f"\n=== 全部写入与 11 处读回校验 100% 通过! 总耗时 {time.time()-t_start:.1f}s ===", flush=True)
    print("ALL_WRITE_AND_VERIFY_OK=1", flush=True)


if __name__ == "__main__":
    main()
