#!/bin/sh
# Build the documentation and serve it on this machine.
# usage: scripts/docs.sh [--build-only] [--port N]
set -eu

port=8080
serve=1
while [ $# -gt 0 ]; do
	case $1 in
	--build-only) serve=0 ;;
	--port)
		[ $# -ge 2 ] || { echo "--port needs a number" >&2; exit 2; }
		port=$2
		shift
		;;
	*)
		echo "usage: $0 [--build-only] [--port N]" >&2
		exit 2
		;;
	esac
	shift
done

for tool in sphinx-build dot python3; do
	command -v "$tool" >/dev/null || { echo "$0: '$tool' not found" >&2; exit 1; }
done

docs=$(CDPATH= cd -- "$(dirname -- "$0")/../docs" && pwd)
out=$docs/_build/html

# -W: a broken link or diagram fails the build
sphinx-build -W --keep-going -b html "$docs" "$out"

if [ "$serve" = 1 ]; then
	echo "Serving http://127.0.0.1:$port (Ctrl+C to stop)"
	exec python3 -m http.server "$port" --bind 127.0.0.1 --directory "$out"
fi
