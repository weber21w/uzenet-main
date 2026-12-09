#!/usr/bin/env python3
"""Queue a flash or complete-file SD installation for a device's next bootloader L.

Runs on the server, using the same root as UZENET_BOOT_ROOT. This does not
contact a console or deploy firmware. Completed/interrupted jobs remain in
active/; --replace explicitly archives one before publishing a new request.
"""
import argparse
import fcntl
import os
from pathlib import Path
import re
import shutil
import tempfile
import time
import zlib
import sys

_modules = Path(__file__).resolve().parent / "boot"
sys.path.insert(0, str(_modules if _modules.is_dir() else Path("/usr/local/lib/uzenet-boot")))
from unfs_fat import short_name, validate_rom


def validate(data):
    if len(data) < 512 or data[:6] != b'UZEBOX' or data[7]:
        raise ValueError('expected an ATmega644 .uze')
    size = int.from_bytes(data[8:12], 'little')
    if not 1 <= size <= 61440 or len(data) < 512 + size:
        raise ValueError('invalid or truncated executable')
    if len(data) > 61952 or int.from_bytes(data[0x195:0x199], 'little'):
        raise ValueError('appended assets require the complete-file SD installer; this direct-flash job cannot accept them')
    if zlib.crc32(data[512:512+size]) != int.from_bytes(data[0x14e:0x152], 'little'):
        raise ValueError('executable CRC32 mismatch')


def queue(root, user, certificate, source, replace=False, mode=None, *,
          filename=None, request=None, archive_completed=False, activate=False):
    if not 1 <= user < 65535 or not re.fullmatch(r'[0-9a-fA-F]{64}', certificate):
        raise ValueError('requires user ID 1..65534 and the device public-key SHA256 (64 hex digits)')
    maximum = int(os.environ.get('UZENET_BOOT_MAX_BYTES', 256 * 1024 * 1024))
    with source.open('rb') as incoming:
        if not 1 <= os.fstat(incoming.fileno()).st_size <= maximum:
            raise ValueError(f'file size must be 1..{maximum} bytes')
        data = incoming.read(maximum + 1)
    if not data or len(data) > maximum:
        raise ValueError('file changed or exceeded the size limit')
    filename = source.name if filename is None else filename
    is_rom = Path(filename).suffix.lower() == '.uze'
    if mode is None:
        validate_rom(data)
        mode = 'p' if len(data) > 61952 or int.from_bytes(data[0x195:0x199], 'little') else 'f'
    if mode not in ('f', 's', 'p'):
        raise ValueError('unknown job mode')
    if mode == 'f':
        validate(data)
    else:
        short_name(filename)
        if is_rom or mode == 'p':
            validate_rom(data)
        if mode == 'p' and not is_rom:
            raise ValueError('install-and-flash requires an original .uze filename')
    root.mkdir(parents=True, exist_ok=True, mode=0o700)
    device = root / str(user) / certificate.lower()
    for directory in (root / str(user), device):
        if directory.is_symlink():
            raise ValueError('job directories must not be symlinks')
        directory.mkdir(exist_ok=True, mode=0o700)
    lock = os.open(device / 'lock', os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        for name in ('pending', 'active'):
            previous = device / name
            if previous.exists() or previous.is_symlink():
                if request is not None and not previous.is_symlink():
                    marker = previous / 'request'
                    same = marker.is_file() and marker.read_bytes() == request
                    if name == 'pending' and same and not activate:
                        return previous  # Lost queue ACK: do not create a second job.
                    result = previous / 'result'
                    completed = result.is_file() and result.read_text() in (
                        'programmed', 'installed', 'installed-program-accepted')
                    if name == 'active' and archive_completed and completed and not same:
                        previous.rename(device / f'archive-{time.time_ns()}-{name}')
                        continue
                if not replace:
                    raise ValueError(f'{name} job already exists; inspect its result, then use --replace for an explicit new attempt')
                previous.rename(device / f'archive-{time.time_ns()}-{name}')
        temporary = Path(tempfile.mkdtemp(prefix='.pending-', dir=device))
        try:
            files = [('rom.uze', data), ('filename', filename.encode('utf-8')), ('mode', mode.encode())]
            if request is not None:
                files.append(('request', request))
            for name, content in files:
                fd = os.open(temporary / name, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
                with os.fdopen(fd, 'wb') as output:
                    output.write(content)
                    output.flush()
                    os.fsync(output.fileno())
            directory_fd = os.open(temporary, os.O_RDONLY | os.O_DIRECTORY)
            try:
                os.fsync(directory_fd)
            finally:
                os.close(directory_fd)
            # Interactive boot requests are claimed immediately. They must
            # never become a pending job consumed by a later discovery probe.
            destination = device / ('active' if activate else 'pending')
            temporary.rename(destination)
            directory_fd = os.open(device, os.O_RDONLY | os.O_DIRECTORY)
            try:
                os.fsync(directory_fd)
            finally:
                os.close(directory_fd)
        finally:
            if temporary.exists():
                shutil.rmtree(temporary)
    finally:
        os.close(lock)
    return destination


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('file', type=Path)
    parser.add_argument('--user', type=int, required=True)
    parser.add_argument('--certificate-sha256', required=True, help='SHA256 of the device public key, as recorded by Identity')
    parser.add_argument('--root', type=Path, default=Path(os.environ.get('UZENET_BOOT_ROOT', '/var/lib/uzenet/boot')))
    parser.add_argument('--replace', action='store_true', help='archive an old job and explicitly authorize a new attempt')
    action = parser.add_mutually_exclusive_group()
    action.add_argument('--install', action='store_true', help='save the complete original ROM to SD, then flash it')
    action.add_argument('--sd-only', action='store_true', help='save an 8.3 file to SD and return to the menu without flashing')
    args = parser.parse_args()
    try:
        job = queue(args.root, args.user, args.certificate_sha256, args.file, args.replace, mode='s' if args.sd_only else ('p' if args.install else None))
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
    print(f'Queued: {job}\nEnter the bootloader with this device connected to Uzenet.')


if __name__ == '__main__':
    main()
