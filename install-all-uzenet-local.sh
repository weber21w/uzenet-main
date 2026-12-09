#!/usr/bin/env bash
set -euo pipefail

# Bootstrapping install-all for uzenet-master
# - If run inside a checkout, installs from current directory.
# - Otherwise, downloads + extracts a tar.gz or zip, then installs from that extracted tree.

DEFAULT_UZENET_URL="https://github.com/weber21w/uzenet-server"

UZENET_SRC_DIR="${UZENET_SRC_DIR:-}"
UZENET_TARBALL_URL="${UZENET_TARBALL_URL:-}"	# preferred (tar.gz)
UZENET_ZIP_URL="${UZENET_ZIP_URL:-}"		# fallback (zip)
UZENET_SKIP="${UZENET_SKIP:-}"			# space-separated dir names to skip
UZENET_ONLY="${UZENET_ONLY:-}"			# space-separated dir names to install only
UZENET_NO_SUDO="${UZENET_NO_SUDO:-0}"		# 1 disables sudo usage
UZENET_DRY_RUN="${UZENET_DRY_RUN:-0}"		# 1 prints actions only

die(){
	echo "ERROR: $*" >&2
	exit 1
}

have(){
	command -v "$1" >/dev/null 2>&1
}

need(){
	have "$1" || die "missing required command: $1"
}

is_repo_root(){
	# cheap marker that matches your tree
	[[ -f "./setup-uzenet.sh" && -d "./uzenet-room" ]]
}

in_list(){
	# $1 = name, $2 = space-separated list
	local name="$1"
	local list="$2"
	[[ -z "$list" ]] && return 1
	for x in $list; do
		[[ "$x" == "$name" ]] && return 0
	done
	return 1
}

run_cmd(){
	if [[ "$UZENET_DRY_RUN" == "1" ]]; then
		echo "DRYRUN: $*"
		return 0
	fi
	"$@"
}

pick_install_script(){
	# $1 = service dir (absolute or relative)
	local d="$1"
	local svc
	svc="$(basename "$d")"

	# Prefer install-$svc.sh if present
	if [[ -f "$d/install-$svc.sh" ]]; then
		echo "$d/install-$svc.sh"
		return 0
	fi

	# Otherwise, if exactly one install-*.sh exists, use it
	local cnt
	cnt="$(find "$d" -maxdepth 1 -type f -name 'install-*.sh' | wc -l | tr -d ' ')"
	if [[ "$cnt" == "1" ]]; then
		find "$d" -maxdepth 1 -type f -name 'install-*.sh' -print
		return 0
	fi

	# Otherwise, pick first but warn
	local inst
	inst="$(find "$d" -maxdepth 1 -type f -name 'install-*.sh' | sort | head -n1 || true)"
	if [[ -n "$inst" ]]; then
		echo "WARN: multiple install-*.sh in $d, using: $(basename "$inst")" >&2
		echo "$inst"
		return 0
	fi

	return 1
}

install_from_dir(){
	# $1 = source root that contains uzenet-* dirs
	local root="$1"

	[[ -d "$root" ]] || die "source root not found: $root"

	echo "Installing all uzenet services locally from: $root"

	# Iterate only immediate subdirs
	local d inst svc
	for d in "$root"/*/; do
		[[ -d "$d" ]] || continue
		svc="${d%/}"
		svc="${svc##*/}"

		# Skip non-service dirs if you want; currently accept anything with install-*.sh
		if in_list "$svc" "$UZENET_SKIP"; then
			echo "Skipping $svc (in UZENET_SKIP)"
			continue
		fi
		if [[ -n "$UZENET_ONLY" ]] && ! in_list "$svc" "$UZENET_ONLY"; then
			continue
		fi

		inst="$(pick_install_script "$d" || true)"
		if [[ -z "$inst" ]]; then
			continue
		fi

		echo
		echo "Installing $svc ..."
		if [[ "$UZENET_NO_SUDO" == "1" ]] || [[ "$(id -u)" == "0" ]]; then
			(
				cd "$d"
				run_cmd bash "$(basename "$inst")"
			)
		else
			(
				cd "$d"
				run_cmd sudo bash "$(basename "$inst")"
			)
		fi
		echo "Installed $svc"
	done

	echo
	echo "All local installations complete."
}

download_and_extract(){
	need mktemp
	local tmp
	tmp="$(mktemp -d)"
	trap 'rm -rf "$tmp"' EXIT

	local url="" kind=""

	# Env overrides first
	if [[ -n "$UZENET_TARBALL_URL" ]]; then
		url="$UZENET_TARBALL_URL"
		kind="tar"
	elif [[ -n "$UZENET_ZIP_URL" ]]; then
		url="$UZENET_ZIP_URL"
		kind="zip"
	fi

	# Prompt if still empty; default to weber21w/uzenet-server
	if [[ -z "$url" ]]; then
		echo "Not running from a uzenet checkout."
		echo "Press Enter to use the default:"
		read -r -p "URL [$DEFAULT_UZENET_URL]: " url
		url="${url:-$DEFAULT_UZENET_URL}"
	fi

	# Decide what we were given
	if [[ "$url" =~ \.zip($|\?) ]]; then
		kind="zip"
	elif [[ "$url" =~ \.(tar\.gz|tgz)($|\?) ]]; then
		kind="tar"
	else
		kind="git"
	fi

	# If it's a repo URL, prefer git clone (no branch guessing)
	if [[ "$kind" == "git" ]]; then
		if have git; then
			echo "Cloning: $url"
			run_cmd git clone --depth 1 "$url" "$tmp/extract"
			trap - EXIT
			echo "$tmp/extract"
			return 0
		fi

		# Fallback: try zip main then master if git isn't installed
		echo "git not found; falling back to zip download."
		local base="${url%.git}"
		local try1="$base/archive/refs/heads/main.zip"
		local try2="$base/archive/refs/heads/master.zip"

		local out="$tmp/src.zip"
		if have curl; then
			if run_cmd curl -fsSL "$try1" -o "$out"; then :; \
			elif run_cmd curl -fsSL "$try2" -o "$out"; then :; \
			else die "failed to download $try1 or $try2"; fi
		elif have wget; then
			if run_cmd wget -qO "$out" "$try1"; then :; \
			elif run_cmd wget -qO "$out" "$try2"; then :; \
			else die "failed to download $try1 or $try2"; fi
		else
			die "need curl or wget"
		fi

		kind="zip"
		url="$out"
	fi

	echo "Extracting..."
	local extract_dir="$tmp/extract"
	run_cmd mkdir -p "$extract_dir"

	if [[ "$kind" == "tar" ]]; then
		need tar
		local out="$tmp/src.tgz"
		echo "Downloading tar: $url"
		if have curl; then
			run_cmd curl -fsSL "$url" -o "$out"
		else
			need wget
			run_cmd wget -qO "$out" "$url"
		fi
		run_cmd tar -xzf "$out" -C "$extract_dir"
	else
		# zip
		local out="$tmp/src.zip"
		if [[ -f "$url" ]]; then
			out="$url"
		else
			echo "Downloading zip: $url"
			if have curl; then
				run_cmd curl -fsSL "$url" -o "$out"
			else
				need wget
				run_cmd wget -qO "$out" "$url"
			fi
		fi

		if have python3; then
			run_cmd python3 - <<PY
import zipfile
z=zipfile.ZipFile("$out")
z.extractall("$extract_dir")
print("ok")
PY
		else
			need unzip
			run_cmd unzip -q "$out" -d "$extract_dir"
		fi
	fi

	# Find top-level extracted directory
	local top
	top="$(find "$extract_dir" -mindepth 1 -maxdepth 1 -type d | head -n1 || true)"
	[[ -n "$top" ]] || die "failed to find extracted root directory"

	trap - EXIT
	echo "$top"
}

main(){
	# If caller specified a source dir, use it
	if [[ -n "$UZENET_SRC_DIR" ]]; then
		install_from_dir "$UZENET_SRC_DIR"
		return 0
	fi

	# If current directory is a checkout root, use it
	if is_repo_root; then
		install_from_dir "$(pwd)"
		return 0
	fi

	# Otherwise download/extract and install from extracted tree
	local root
	root="$(download_and_extract)"
	install_from_dir "$root"
}

main "$@"
