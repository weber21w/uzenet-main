#!/usr/bin/env python3
"""Optional legacy launcher for the earlier ROM without SPI receive staging.

The current 128 KiB SPI RAM ROM uses the ordinary desktop wormhole command.

Desktop send:    python3 tools/wormhole_uzebox.py send GAME.UZE
Desktop receive: python3 tools/wormhole_uzebox.py receive 17-a3-f4

Only the UZE is deployed to the Uzebox SD card. This launcher runs on the PC;
it does not change the installed package or move any Uzebox cryptography.
"""
import sys


def configure(args):
    from twisted.protocols.basic import FileSender
    # Magic Wormhole's Twisted sender maps each producer chunk to one encrypted
    # Transit record. Its usual 16 KiB records exceed the AVR's 512-byte buffer.
    FileSender.CHUNK_SIZE = 512
    args = list(args)
    # --no-listen omits direct interface addresses from the encrypted Transit
    # hint. The single relay hint fits the AVR's 320-byte mailbox body buffer.
    for index, value in enumerate(args):
        if value in ('send', 'receive', 'recv'):
            args.insert(index + 1, '--no-listen')
            break
    return args


def main():
    try:
        args = configure(sys.argv[1:])
        from wormhole.cli.cli import wormhole
    except ImportError as exc:
        raise SystemExit('This launcher needs a working magic-wormhole installation: '+str(exc))
    wormhole(args=args, prog_name='wormhole-uzebox')


if __name__ == '__main__':
    main()
