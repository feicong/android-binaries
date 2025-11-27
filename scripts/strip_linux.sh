#!/bin/bash
# strip-wrapper to generate NEW stripped files out of INPUT
set -e

[ "$DEBUG" -eq 1 ] 2>/dev/null && exit 0 # target only rel builds

STANDALONE_STRIPPED=true
STRIP_FLAGS=""

$STANDALONE_STRIPPED && eval ${SH} ${MKDIR} ${SRP} # use our mkdir wrapper

while [ $# -gt 0 ]; do # last arg(s) are/is file(s)
    if [ -n "$FILE_NAME" ] && echo "$1" | grep -q "^-"; then
      echo "strip: invalid arguments"
      exit 1
    fi
    case "$1" in
        -o) shift;; # ignored, we will generate it conditionally.
        -V|--version);; # ignored, for production.
        -K|-N|-R) STRIP_FLAGS="${STRIP_FLAGS} $1 $2 "; shift;; # pass args accordingly
        -*|--*) STRIP_FLAGS="${STRIP_FLAGS} $1 ";;
        *) FILE_NAME="$(basename "$1")"; echo "  STRIP     $FILE_NAME"; $STANDALONE_STRIPPED && FILE_NAME="-o ${SRP}/${FILE_NAME%.*}-stripped.${FILE_NAME#*.} $1" || FILE_NAME="$1"; STRIP_FLAGS="${STRIP_FLAGS} $FILE_NAME ";;
    esac
    shift
done

eval ${STRIP_CMD} ${STRIP_FLAGS}

exit $?
