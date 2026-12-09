# UzeNet Server Ubuntu 26.04 ISO builder

This directory builds a bootable **Ubuntu Server 26.04 LTS AMD64** installation
ISO with the current UzeNet server source preloaded.

The remaster deliberately does **not** hard-code a disk layout, administrator
password, private TLS key, account credential, or Cloudflare Turnstile secret.
The UzeNet boot entry uses Subiquity Autoinstall with
`interactive-sections: ["*"]`, so the normal Ubuntu Server locale, keyboard,
network, storage, identity, SSH, and confirmation screens remain interactive.

After Ubuntu finishes installing, UzeNet is already staged in `/opt/uzenet` and
the login MOTD asks the administrator to run:

```sh
sudo uzenet-setup
```

That final step asks for the public FQDN and Let's Encrypt notification email,
then runs the normal supported `install-uzenet-core.sh`. By default Turnstile is
left for later (`sudo uzenet-configure-turnstile`); pass
`uzenet-setup --turnstile-prompt` to configure it during first setup.

HTTPS includes the primary hostname and `www.HOSTNAME` by default, with `www`
redirecting to the primary hostname. Point both DNS names at the server first.
Use `uzenet-setup --no-www` for a single hostname, such as a dynamic-DNS address.

## What the ISO contains

- Original Ubuntu Server installer and its original boot entry.
- A new **Install UzeNet Server 26.04 LTS** GRUB entry.
- NoCloud autoinstall data used only by the UzeNet entry.
- A deterministic archive of the UzeNet source tree used to build the ISO.
- By default, UzeNet's pinned/approved ESP-AT firmware cache, downloaded from
  Espressif while the ISO is built. Use `--no-firmware-cache` to omit it.
- Build metadata and SHA-256 hashes for every UzeNet payload file.

The approved ESP firmware is fetched during the local ISO build and is not
stored in the UzeNet source repository.

## Requirements on the build machine

Ubuntu/Debian example:

```sh
./make-all.sh --install-deps
```

The central UzeNet dependency set includes `xorriso`, `curl`, `python3`, and
`magic-wormhole`, so the normal build-all dependency pass also prepares the
machine to build this ISO.

For optional VM testing:

```sh
sudo apt install -y qemu-system-x86 qemu-utils ovmf
```

## Build

### Lightweight and development profiles

Use `--profile lightweight` for a smaller UzeNet payload:

```sh
./iso-builder/build-uzenet-server-iso.sh --profile lightweight
```

This includes every service installed by `install-uzenet-core.sh`, including
Radio, plus its build sources and regression tests. It omits unrelated service
and client development sources and defaults to no offline ESP-AT cache. Add
`--firmware-cache` if that recovery cache is wanted. The default `development`
profile includes additional service/client sources and the firmware cache.

Both profiles use `tools/build_core_source_bundle.py` to select source/assets,
exclude build/cache directories and credential/database file types, reject
embedded PEM private keys, normalize source line endings, and produce a
reproducible archive with a SHA-256 file manifest. This is not a general secret
scanner: review configuration/source files before distribution. Local firmware
SDKs, compiled clients, and generated installers are not part of either source
bundle. The optional approved firmware cache is packaged separately.

These profiles change the UzeNet payload, not Ubuntu's base installation or
runtime package selection. They do not promise reduced RAM/CPU use. Compilers
and development headers remain because first setup builds and tests the server;
removing them requires a separately validated binary-release workflow. The
installed media is retained for recovery in this version.

From the UzeNet repository root:

```sh
./iso-builder/build-uzenet-server-iso.sh
```

The builder downloads the UzeNet-approved Ubuntu 26.04 live-server AMD64 ISO if
it is not already cached. `ubuntu-approved.json` pins its SHA-256; the builder
also fetches Canonical's current `SHA256SUMS` and refuses to proceed if Canonical's
listed hash and the pinned UzeNet hash differ. It then prepares the UzeNet
payload, replays Ubuntu's original hybrid boot configuration with `xorriso`,
preserves Ubuntu's volume identity, updates `md5sum.txt` for the modified/added
files, and writes a checksum next to the result.

Use an already downloaded Ubuntu ISO:

```sh
./iso-builder/build-uzenet-server-iso.sh \
  --base-iso ~/Downloads/ubuntu-26.04-live-server-amd64.iso \
  --output ~/Downloads/uzenet-server-26.04-amd64.iso
```

Give the first-boot wizard harmless defaults without baking secrets into the
ISO:

```sh
./iso-builder/build-uzenet-server-iso.sh \
  --preset-domain uzenet.example.com \
  --preset-email admin@example.com
```

If the approved Espressif release ZIP is already present:

```sh
./iso-builder/build-uzenet-server-iso.sh \
  --firmware-archive ~/Downloads/ESP-WROOM-02-AT-V2.3.0.0.zip
```

## Host tests without downloading Ubuntu

```sh
./iso-builder/test.sh
```

This tests GRUB entry generation, shell syntax, the autoinstall payload, and the
deterministic UzeNet source archive. It deliberately skips the multi-gigabyte
Ubuntu ISO download and ESP firmware download.

## Verify a generated ISO

```sh
./iso-builder/verify-uzenet-server-iso.sh uzenet-server-26.04-amd64.iso
sha256sum -c uzenet-server-26.04-amd64.iso.sha256
```

## Installation behavior

The custom boot entry passes:

```text
autoinstall ds=nocloud;s=/cdrom/uzenet/nocloud/
```

Only that entry sees the UzeNet NoCloud seed. The unmodified Ubuntu entry remains
available if the custom installation path ever needs troubleshooting.

Subiquity runs the usual interactive installer screens, then its late command
copies `/cdrom/uzenet/payload` into the installed system and runs the staging
script in `/target`. The staging step itself needs no public hostname and does
not attempt Let's Encrypt issuance.

After reboot and login:

```sh
sudo uzenet-setup
```

Before running the final setup, ensure the chosen FQDN points to the server or
its router and that the router/firewall can forward the ports required by the
normal UzeNet installer. The UzeNet installer remains the authority for service
configuration and regression tests; the ISO builder does not duplicate that
logic.

## Canonical references

The builder targets Canonical's official Ubuntu 26.04 LTS live-server AMD64 ISO:

- https://releases.ubuntu.com/26.04/
- https://canonical-subiquity.readthedocs-hosted.com/en/latest/tutorial/providing-autoinstall.html
- https://canonical-subiquity.readthedocs-hosted.com/en/latest/reference/autoinstall-reference.html

The ISO uses the supported NoCloud/autoinstall delivery mechanism rather than
modifying Ubuntu's live filesystem or shipping a preinstalled root filesystem.
