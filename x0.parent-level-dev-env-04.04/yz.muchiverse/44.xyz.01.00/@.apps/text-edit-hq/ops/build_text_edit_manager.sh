#!/bin/sh
# build_text_edit_manager.sh - compile text-edit-hq's own file/content
# manager, its Find/Replace op (text_find_op) and the Find bar's request
# writer (text_edit_req). Mirrors pdl-read/ops/build_pdl_read_manager.sh.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HERE/+x"
gcc -std=c11 -Wall -Wextra -Wno-format-truncation -O2 \
    -o "$HERE/+x/text_edit_manager.+x" "$HERE/text_edit_manager.c"
gcc -std=c11 -Wall -Wextra -Werror -O2 \
    -o "$HERE/+x/text_find_op.+x" "$HERE/text_find_op.c"
gcc -std=c11 -Wall -Wextra -Werror -O2 \
    -o "$HERE/+x/text_edit_req.+x" "$HERE/text_edit_req.c"
echo "OK $HERE/+x/text_edit_manager.+x"
