#!/usr/bin/env python3
"""Launch Radio with an existing uzenet.us development identity."""
import argparse
import os
from pathlib import Path
import re
import ssl
import subprocess
import tempfile


def main():
    home = Path.home()
    root = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config', type=Path,
                        default=Path(os.environ.get('RADIO_LIVE_CONFIG',
                            home / '.local/share/joust-dev/live-uzenet/player-4.cfg')),
                        help='existing CUzebox config containing the developer certificate paths')
    parser.add_argument('--emulator', type=Path,
                        default=Path(os.environ.get('RADIO_EMULATOR',
                            root / 'build/cuex-radio-pcm/cuzebox')),
                        help='TLS-capable emulator executable')
    parser.add_argument('--rom', type=Path, default=root / 'default/UN_RADIO.UZE')
    parser.add_argument('--check', action='store_true', help='validate setup without opening the emulator')
    parser.add_argument('emulator_args', nargs=argparse.REMAINDER,
                        help='extra emulator arguments after --')
    args = parser.parse_args()
    template, emulator, rom = (p.expanduser().resolve() for p in
                               (args.config, args.emulator, args.rom))
    for path in (template, emulator, rom):
        if not path.is_file():
            parser.error(f'Missing file: {path}')
    if not os.access(emulator, os.X_OK):
        parser.error(f'Emulator is not executable: {emulator}')

    settings = template.read_text()
    values = {}
    for line in settings.splitlines():
        if '=' in line and not line.lstrip().startswith(('#', ';')):
            key, value = line.split('=', 1)
            values[key.strip()] = value.strip().strip('"')
    try:
        pki = values['SslPkiNum0']
        ca = values['SslCaNum0']
        identity_paths = {}
        for key in (f'SslPkiCertPath{pki}', f'SslPkiKeyPath{pki}', f'SslCaPath{ca}'):
            path = Path(values[key]).expanduser()
            if not path.is_absolute():
                path = template.parent / path
            path = path.resolve()
            if not path.is_file():
                parser.error(f'Missing certificate file: {path}')
            identity_paths[key] = str(path)
        # OpenSSL loads the key directly; its contents never enter output.
        context = ssl.create_default_context(cafile=identity_paths[f'SslCaPath{ca}'])
        context.load_cert_chain(identity_paths[f'SslPkiCertPath{pki}'],
                                identity_paths[f'SslPkiKeyPath{pki}'])
    except KeyError as exc:
        parser.error(f'Identity config is missing {exc.args[0]}')
    except (OSError, ssl.SSLError):
        parser.error('Could not load the developer certificate, matching private key, or server CA')

    # Copy the provisioned identity settings; Radio always boots at 9600 baud.
    # Application settings are unquoted; the separate ESP parser requires quotes.
    overrides = dict(ResidentBootloader=0, RenderPath=3, SpiRamPagesMode=3,
                     SerialRoute=1, EspEmulationModel=1, EspAtFirmwareProfile=2,
                     Baud=9600, UartProfile=1, WifiMode=1,
                     EspAtTranslinkEnabled=1, EspAtTranslinkKind=3,
                     EspAtTranslinkHost='uzenet.us', EspAtTranslinkPort=34567,
                     SslAuthMode0=3, SslSni0='uzenet.us', **identity_paths)
    for key, value in overrides.items():
        value = str(value) if key in ('ResidentBootloader', 'RenderPath', 'SpiRamPagesMode') else f'"{value}"'
        replacement = f'{key}={value}'
        pattern = r'^\s*' + re.escape(key) + r'=.*$'
        if re.search(pattern, settings, re.M):
            settings = re.sub(pattern, lambda _: replacement, settings, flags=re.M)
        else:
            settings += '\n' + replacement + '\n'

    if args.check:
        print('Ready: developer certificate/key and server CA load successfully.')
        print(f'Emulator: {emulator}')
        print(f'ROM: {rom}')
        print('Server: uzenet.us:34567; TLS verification enabled; boot baud 9600.')
        return 0
    extra = args.emulator_args
    if extra[:1] == ['--']:
        extra = extra[1:]
    # Keep emulator writes and the copied config away from the original identity.
    # TemporaryDirectory is private (0700); no private key is copied into it.
    with tempfile.TemporaryDirectory(prefix='uzenet-radio-') as directory:
        config = Path(directory) / 'radio.cfg'
        config.touch(mode=0o600)
        config.write_text(settings)
        print('Starting UzeNet Radio with your developer identity (verified TLS).', flush=True)
        try:
            return subprocess.call([str(emulator), '--config', str(config), *extra, str(rom)],
                                   cwd=directory)
        except KeyboardInterrupt:
            return 130


if __name__ == '__main__':
    raise SystemExit(main())
