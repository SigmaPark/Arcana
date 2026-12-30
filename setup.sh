#!/bin/sh
set -eu

export MSYS=winsymlinks:nativestrict

repo=$(cd "$(dirname "$0")" && pwd -P)
stamp=$(date +%Y%m%d-%H%M%S)
src=$repo/claude/skills/arcana
dst=$HOME/.claude/skills/arcana

usage() {
	cat <<USAGE
usage: sh setup.sh [build]    build arcana, then run its tests and check its own sources
       sh setup.sh claude     register the arcana skill with Claude Code
       sh setup.sh doctor     check only, change nothing

exit: 0 done, 1 failed or not set up, 2 usage
USAGE
}

do_build() {
	cd "$repo"
	cmake -B build
	cmake --build build --parallel 4

	echo
	echo "=== self-check: cases, and arcana on its own sources ==="
	ctest --test-dir build --output-on-failure --parallel 4
}

state() {
	if [ -L "$dst" ] && [ "$(readlink "$dst")" = "$src" ]; then
		echo linked
	elif [ -d "$dst" ] && ! [ -L "$dst" ] && diff -rq "$src" "$dst" >/dev/null 2>&1; then
		echo copy
	elif [ -e "$dst" ] || [ -L "$dst" ]; then
		echo other
	else
		echo missing
	fi
}

do_claude() {
	case "$(state)" in
		linked) echo "  ok      $dst"; return ;;
		copy) echo "  ok      $dst (copy, up to date)"; return ;;
		other)
			mv "$dst" "$dst.bak.$stamp"
			echo "  backup  $dst.bak.$stamp"
			;;
	esac
	mkdir -p "$(dirname "$dst")"
	if ln -s "$src" "$dst" 2>/dev/null && [ -L "$dst" ]; then
		echo "  linked  $dst -> $src"
	else
		rm -rf "$dst"
		cp -R "$src" "$dst"
		echo "  copied  $dst (symlinks unavailable; run setup.sh claude again after git pull)"
	fi
}

do_doctor() {
	res=0
	if [ -x "$repo/build/arcana" ] || [ -x "$repo/build/arcana.exe" ]; then
		echo "  ok      $repo/build/arcana"
	else
		echo "  FAIL    $repo/build/arcana is missing (run: sh setup.sh)"
		res=1
	fi
	case "$(state)" in
		linked) echo "  ok      $dst" ;;
		copy) echo "  ok      $dst (copy)" ;;
		other) echo "  FAIL    $dst is not this repository's skill (run: sh setup.sh claude)"; res=1 ;;
		missing) echo "  FAIL    $dst is missing (run: sh setup.sh claude)"; res=1 ;;
	esac
	return $res
}

[ $# -le 1 ] || { usage >&2; exit 2; }

case "${1:-build}" in
	build) do_build ;;
	claude) do_claude ;;
	doctor) do_doctor ;;
	-h|--help) usage ;;
	*) usage >&2; exit 2 ;;
esac
