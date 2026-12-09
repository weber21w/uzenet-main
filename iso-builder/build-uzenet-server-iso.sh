#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"
UBUNTU_MANIFEST="$SCRIPT_DIR/ubuntu-approved.json"
readarray -t ubuntu_meta < <(python3 - "$UBUNTU_MANIFEST" <<'PYMETA'
import json,sys
d=json.load(open(sys.argv[1],encoding='utf-8'))
for key in ('version','iso_name','url','sha256_url','sha256'):
    print(d[key])
PYMETA
)
UBUNTU_VERSION="${ubuntu_meta[0]}"
UBUNTU_ISO_NAME="${ubuntu_meta[1]}"
UBUNTU_ISO_URL="${ubuntu_meta[2]}"
UBUNTU_SHA256_URL="${ubuntu_meta[3]}"
UBUNTU_APPROVED_SHA256="${ubuntu_meta[4]}"
BASE_ISO=""
OUTPUT="$PWD/uzenet-server-${UBUNTU_VERSION}-amd64.iso"
CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/uzenet-iso-builder"
UZENET_SOURCE="$REPO_ROOT"
FIRMWARE_ARCHIVE=""
INCLUDE_FIRMWARE=""
PROFILE=development
PRESET_DOMAIN=""
PRESET_EMAIL=""
KEEP_STAGE=0
PREPARE_ONLY=0

usage(){
    cat <<EOF2
Usage: $0 [options]

Build a bootable Ubuntu Server ${UBUNTU_VERSION} AMD64 ISO with a UzeNet install entry.

Options:
  --base-iso PATH          Use an already-downloaded Ubuntu Server ISO
  --output PATH            Output ISO (default: $OUTPUT)
  --cache-dir PATH         Download/build cache
  --uzenet-source PATH     UzeNet source directory (default: repository root)
  --firmware-archive PATH  Use a local official ESP-AT release ZIP
  --profile NAME           development (default) or lightweight
  --firmware-cache         Embed firmware cache (development default)
  --no-firmware-cache      Omit firmware cache (lightweight default)
  --preset-domain FQDN     First-boot default only; not an account credential
  --preset-email ADDRESS   First-boot Let's Encrypt email default
  --prepare-only           Build/validate payload staging but do not remaster ISO
  --keep-stage             Keep temporary staging directory for inspection
  -h, --help               Show this help

The UzeNet boot entry keeps Ubuntu's normal interactive installer screens. UzeNet
is preloaded into /opt/uzenet and completed after reboot with 'sudo uzenet-setup'.
The stock Ubuntu Server boot entry remains unchanged.
EOF2
}

die(){ echo "ERROR: $*" >&2; exit 1; }
have(){ command -v "$1" >/dev/null 2>&1; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --base-iso) [[ $# -ge 2 ]] || die "--base-iso needs a value"; BASE_ISO="$2"; shift 2;;
        --output) [[ $# -ge 2 ]] || die "--output needs a value"; OUTPUT="$2"; shift 2;;
        --cache-dir) [[ $# -ge 2 ]] || die "--cache-dir needs a value"; CACHE_DIR="$2"; shift 2;;
        --uzenet-source) [[ $# -ge 2 ]] || die "--uzenet-source needs a value"; UZENET_SOURCE="$2"; shift 2;;
        --firmware-archive) [[ $# -ge 2 ]] || die "--firmware-archive needs a value"; FIRMWARE_ARCHIVE="$2"; shift 2;;
        --profile) [[ $# -ge 2 ]] || die "--profile needs a value"; PROFILE="$2"; shift 2;;
        --firmware-cache) INCLUDE_FIRMWARE=1; shift;;
        --no-firmware-cache) INCLUDE_FIRMWARE=0; shift;;
        --preset-domain) [[ $# -ge 2 ]] || die "--preset-domain needs a value"; PRESET_DOMAIN="$2"; shift 2;;
        --preset-email) [[ $# -ge 2 ]] || die "--preset-email needs a value"; PRESET_EMAIL="$2"; shift 2;;
        --prepare-only) PREPARE_ONLY=1; shift;;
        --keep-stage) KEEP_STAGE=1; shift;;
        -h|--help) usage; exit 0;;
        *) die "unknown option: $1";;
    esac
done

[[ "$PROFILE" == development || "$PROFILE" == lightweight ]] || die "unknown profile: $PROFILE"
if [[ -z "$INCLUDE_FIRMWARE" ]]; then
    if [[ "$PROFILE" == lightweight ]]; then INCLUDE_FIRMWARE=0; else INCLUDE_FIRMWARE=1; fi
fi
[[ -z "$FIRMWARE_ARCHIVE" || "$INCLUDE_FIRMWARE" == 1 ]] || die "--firmware-archive requires --firmware-cache"

UZENET_SOURCE="$(cd -- "$UZENET_SOURCE" && pwd)"
[[ -f "$UZENET_SOURCE/install-uzenet-core.sh" && -d "$UZENET_SOURCE/uzenet-room" ]] \
    || die "--uzenet-source is not a UzeNet server source tree"
mkdir -p "$CACHE_DIR"
CACHE_DIR="$(cd -- "$CACHE_DIR" && pwd)"
OUTPUT="$(realpath -m "$OUTPUT")"

stage="$(mktemp -d "${TMPDIR:-/tmp}/uzenet-iso.XXXXXX")"
cleanup(){
    if [[ "$KEEP_STAGE" == 1 ]]; then
        echo "Staging directory retained: $stage"
    else
        rm -rf "$stage"
    fi
}
trap cleanup EXIT

mkdir -p "$stage/uzenet/payload" "$stage/uzenet/nocloud"
cp "$SCRIPT_DIR/templates/user-data" "$stage/uzenet/nocloud/user-data"
cp "$SCRIPT_DIR/templates/meta-data" "$stage/uzenet/nocloud/meta-data"
cp "$SCRIPT_DIR/templates/install-stage.sh" "$stage/uzenet/payload/install-stage.sh"
cp "$SCRIPT_DIR/templates/uzenet-setup" "$stage/uzenet/payload/uzenet-setup"
cp "$SCRIPT_DIR/templates/uzenet-iso-info" "$stage/uzenet/payload/uzenet-iso-info"
chmod 0755 "$stage/uzenet/payload/"{install-stage.sh,uzenet-setup,uzenet-iso-info}

# Produce a deterministic source archive. Generated caches/build outputs are excluded.
SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-0}"
export SOURCE_DATE_EPOCH
python3 "$REPO_ROOT/tools/build_core_source_bundle.py" \
    "$stage/uzenet/payload/uzenet-master.tar.gz" \
    --source "$UZENET_SOURCE" --prefix uzenet-master --profile "$PROFILE"

# Optional offline recovery cache. Nothing from Espressif is stored in this source
# repository; the builder fetches the pinned approved archive into the user's ISO.
if [[ "$INCLUDE_FIRMWARE" == 1 ]]; then
    fw_root="$stage/uzenet/payload/firmware-cache"
    mkdir -p "$fw_root"
    fw_args=(--manifest "$UZENET_SOURCE/uzenet-firmware/approved.json" --root "$fw_root" sync)
    if [[ -n "$FIRMWARE_ARCHIVE" ]]; then
        [[ -f "$FIRMWARE_ARCHIVE" ]] || die "firmware archive does not exist: $FIRMWARE_ARCHIVE"
        fw_args+=(--archive "$FIRMWARE_ARCHIVE")
    fi
    echo "Preparing approved ESP-AT firmware cache..."
    python3 "$UZENET_SOURCE/uzenet-firmware/uzenet-firmware.py" "${fw_args[@]}" >/dev/null
fi

shell_quote(){ printf '%q' "$1"; }
{
    printf 'UZENET_PRESET_DOMAIN=%s\n' "$(shell_quote "$PRESET_DOMAIN")"
    printf 'UZENET_PRESET_CERT_EMAIL=%s\n' "$(shell_quote "$PRESET_EMAIL")"
    printf 'UZENET_INSTALL_MEDIA_VERSION=%s\n' "$(shell_quote "26.04-v1")"
} > "$stage/uzenet/payload/install-media.env"

python3 - "$stage/uzenet/payload" "$UBUNTU_VERSION" "$INCLUDE_FIRMWARE" "$PROFILE" <<'PY'
import hashlib, json, sys
from pathlib import Path
root=Path(sys.argv[1])
files={}
for p in sorted(root.rglob('*')):
    if p.is_file() and p.name != 'build-manifest.json':
        h=hashlib.sha256(p.read_bytes()).hexdigest()
        files[p.relative_to(root).as_posix()]={'bytes':p.stat().st_size,'sha256':h}
data={
 'schema':1,
 'profile':sys.argv[4],
 'product':'UzeNet Server Install Media',
 'ubuntu_version':sys.argv[2],
 'architecture':'amd64',
 'firmware_cache_embedded':bool(int(sys.argv[3])),
 'files':files,
}
(root/'build-manifest.json').write_text(json.dumps(data,indent=2,sort_keys=True)+'\n')
PY

# Basic validation that does not require Subiquity itself.
python3 "$SCRIPT_DIR/tests/test_builder_static.py" "$SCRIPT_DIR" "$stage/uzenet"

if [[ "$PREPARE_ONLY" == 1 ]]; then
    echo "Prepared UzeNet ISO payload successfully."
    echo "Payload bytes: $(du -sb "$stage/uzenet" | awk '{print $1}')"
    exit 0
fi

have curl || die "curl is required to download/verify Ubuntu ISO"
have sha256sum || die "sha256sum is required"
have xorriso || die "xorriso is required (sudo apt install xorriso)"

if [[ -z "$BASE_ISO" ]]; then
    BASE_ISO="$CACHE_DIR/$UBUNTU_ISO_NAME"
    if [[ ! -f "$BASE_ISO" ]]; then
        echo "Downloading Ubuntu Server $UBUNTU_VERSION AMD64 ISO..."
        curl -fL --retry 3 "$UBUNTU_ISO_URL" -o "$BASE_ISO.part"
        mv "$BASE_ISO.part" "$BASE_ISO"
    fi
fi
[[ -f "$BASE_ISO" ]] || die "base ISO does not exist: $BASE_ISO"
BASE_ISO="$(realpath "$BASE_ISO")"
[[ "$OUTPUT" != "$BASE_ISO" ]] || die "output ISO must not overwrite the base Ubuntu ISO"

sums="$CACHE_DIR/SHA256SUMS-${UBUNTU_VERSION}"
curl -fsSL "$UBUNTU_SHA256_URL" -o "$sums.tmp"
mv "$sums.tmp" "$sums"
remote_expected="$(awk -v n="$UBUNTU_ISO_NAME" '$2==n || $2=="*"n {print $1; exit}' "$sums")"
[[ "$remote_expected" =~ ^[0-9a-fA-F]{64}$ ]] || die "could not find $UBUNTU_ISO_NAME in Canonical SHA256SUMS"
[[ "${remote_expected,,}" == "${UBUNTU_APPROVED_SHA256,,}" ]] \
    || die "Canonical's current hash differs from the UzeNet-approved Ubuntu ISO; review/update ubuntu-approved.json explicitly"
actual="$(sha256sum "$BASE_ISO" | awk '{print $1}')"
[[ "${actual,,}" == "${UBUNTU_APPROVED_SHA256,,}" ]] || die "Ubuntu ISO SHA-256 mismatch"

# Extract and patch only the GRUB menu; xorriso replays the original hybrid BIOS/UEFI boot setup.
mkdir -p "$stage/boot/grub"
xorriso -osirrox on -indev "$BASE_ISO" -extract /boot/grub/grub.cfg "$stage/grub.original.cfg" >/dev/null 2>&1
python3 "$SCRIPT_DIR/patch-grub.py" "$stage/grub.original.cfg" "$stage/boot/grub/grub.cfg"
if xorriso -osirrox on -indev "$BASE_ISO" -extract /md5sum.txt "$stage/md5sum.original.txt" >/dev/null 2>&1; then
    python3 "$SCRIPT_DIR/update-md5.py" "$stage/md5sum.original.txt" "$stage/md5sum.txt" \
        --grub "$stage/boot/grub/grub.cfg" --uzenet-root "$stage/uzenet"
else
    : > "$stage/md5sum.original.txt"
    python3 "$SCRIPT_DIR/update-md5.py" "$stage/md5sum.original.txt" "$stage/md5sum.txt" \
        --grub "$stage/boot/grub/grub.cfg" --uzenet-root "$stage/uzenet"
fi

rm -f "$OUTPUT"
mkdir -p "$(dirname "$OUTPUT")"
echo "Remastering ISO..."
xorriso \
    -indev "$BASE_ISO" \
    -outdev "$OUTPUT" \
    -map "$stage/boot/grub/grub.cfg" /boot/grub/grub.cfg \
    -map "$stage/md5sum.txt" /md5sum.txt \
    -map "$stage/uzenet" /uzenet \
    -boot_image any replay \
    -commit >/dev/null

sha256sum "$OUTPUT" > "$OUTPUT.sha256"
"$SCRIPT_DIR/verify-uzenet-server-iso.sh" "$OUTPUT"

echo
echo "Built: $OUTPUT"
echo "SHA256: $OUTPUT.sha256"
echo "Write it to USB with your normal image writer, then select 'Install UzeNet Server 26.04 LTS'."
