#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Scan local JARs for embedded SMFs and test the board mixer offline."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile


def read_song(stream, offset):
    """Copy one complete SMF, leaving any surrounding game data behind."""
    if offset < 0:
        raise ValueError("negative MIDI offset")
    stream.seek(offset)
    song = bytearray(stream.read(14))
    if len(song) != 14 or song[:8] != b"MThd\x00\x00\x00\x06":
        raise ValueError("MIDI header missing at the selected offset")
    fmt, tracks, division = struct.unpack_from(">HHH", song, 8)
    if fmt not in (0, 1) or not 1 <= tracks <= 64 or (fmt == 0 and tracks != 1) or not 0 < division < 32768:
        raise ValueError("unsupported MIDI format, track count or time division")
    for _ in range(tracks):
        chunk = stream.read(8)
        if len(chunk) != 8 or chunk[:4] != b"MTrk":
            raise ValueError("missing MIDI track header")
        size = int.from_bytes(chunk[4:], "big")
        if not size or len(song) + 8 + size > 512 * 1024:
            raise ValueError("empty track or MIDI exceeds the board's 512 KiB limit")
        payload = stream.read(size)
        if len(payload) != size:
            raise ValueError("truncated MIDI track")
        song.extend(chunk)
        song.extend(payload)
    return bytes(song)


def scan(folder, tmp):
    songs, errors = {}, []
    jars = sorted(folder.glob("*.jar"))
    for jar in jars:
        try:
            with zipfile.ZipFile(jar) as archive:
                for info in archive.infolist():
                    if not 22 <= info.file_size <= 8 * 1024 * 1024:
                        continue
                    data = archive.read(info)
                    stream = io.BytesIO(data)
                    for match in re.finditer(b"MThd\x00\x00\x00\x06", data):
                        try:
                            song = read_song(stream, match.start())
                        except ValueError:
                            # False positives and incomplete containers are not playable SMFs.
                            continue
                        key = hashlib.sha256(song).hexdigest()
                        if key not in songs:
                            (tmp / key).write_bytes(song)
                            songs[key] = {"sources": [], "bytes": len(song), "tracks": song[11]}
                        songs[key]["sources"].append([jar.name, info.filename, match.start()])
        except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
            errors.append([jar.name, str(exc)])
    return {"jars": len(jars), "errors": errors, "songs": songs}


def render(player, path):
    try:
        result = subprocess.run([player, path], capture_output=True, text=True, timeout=30)
    except subprocess.TimeoutExpired:
        return {"status": "timeout"}
    if result.returncode == 3:
        return {"status": "invalid"}
    if result.returncode or not result.stdout.startswith("GM "):
        raise RuntimeError(f"{path.name} failed with {result.returncode}: {result.stderr[:600]}")
    stats = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", result.stdout)}
    return {"status": "ok", **stats}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="directory containing local JAR files")
    parser.add_argument("--player", type=Path, required=True, help="host korvo_gm_test executable")
    parser.add_argument("--output", type=Path, required=True, help="write a JSON report without audio")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    if not args.folder.is_dir() or not args.player.is_file() or args.jobs < 1:
        parser.error("provide a JAR directory, a host mixer binary and a positive job count")
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        report = scan(args.folder, tmp)
        songs = report["songs"]
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            results = pool.map(lambda key: render(args.player.resolve(), tmp / key), songs)
            for song, result in zip(songs.values(), results):
                song.update(result)
    ok = [s for s in songs.values() if s["status"] == "ok"]
    summary = {
        "unique": len(songs), "rendered": len(ok),
        "input_instances": sum(len(s["sources"]) for s in songs.values()),
        "invalid": sum(s["status"] == "invalid" for s in songs.values()),
        "timeouts": sum(s["status"] == "timeout" for s in songs.values()),
        "silent_with_notes": sum(s["notes"] > 0 and not s["nonzero"] for s in ok),
        "notes": sum(s["notes"] for s in ok), "stolen": sum(s["stolen"] for s in ok),
        "peak_layers": max((s["layers"] for s in ok), default=0),
        "seconds": round(sum(s["frames"] for s in ok) / 22050, 3),
    }
    report["summary"] = summary
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
