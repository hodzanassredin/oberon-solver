#!/bin/sh
# Пилот «уровень 2» на кодогенераторе amd64 (docs/findings/codegen_amd64_pilot.md): срезы tests/cp_real/codegen/*.cp
# компилируются BlackBox как обычные модули (Formal.check = FALSE) и исполняются на конкретных входах —
# подтверждение контрпримеров верификатора прогоном. В копию среза дописывается Demo* (tests/cp_real/codegen/run/*Demo.txt)
# и IMPORT Console, Strings; сам срез не меняется. Всё — в копии мира .work/bb.
#
#   scripts/codegen_pilot_run.sh      # нужен мир BlackBox (bin/obv setup)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${OBV_WORK:-$ROOT/.work/bb}"
[ -x "$WORK/blackboxInt" ] || { echo "codegen_pilot_run: нет $WORK/blackboxInt — bin/obv setup" >&2; exit 2; }
C="$ROOT/tests/cp_real/codegen"
mkdir -p "$WORK/Codegen/Mod" "$WORK/Codegen/Code" "$WORK/Codegen/Sym"
bb() { ( cd "$WORK" && printf '%s\nKernel.Quit(0)\n' "$1" | ./blackboxInt 2>&1 ); }
rc=0
cp "$ROOT/examples/formal/Formal.cp" "$WORK/System/Mod/Formal.cp"
bb "DevCompiler.CompileThis Formal" | grep -iE 'error|not found' && rc=1
# $1 — файл среза, $2 — вставка
prep() {
	stem="$(basename "$1" .cp)"
	perl -0pe 's/IMPORT Formal;/IMPORT Formal, Console, Strings;/' "$C/$1" \
		| perl -0pe 'BEGIN { local $/; open F, "<", "'"$C/run/$2"'"; $d = <F>; close F } s/(\nEND Codegen\w+\.\s*)$/\n$d$1/' \
		>"$WORK/Codegen/Mod/$stem.cp"
}
for p in "PtrInit.cp PtrInitDemo.txt CodegenPtrInit" "PtrInitFix.cp PtrInitDemo.txt CodegenPtrInitFix" \
		"Push.cp PushDemo.txt CodegenPush" "PushFix.cp PushDemo.txt CodegenPushFix"; do
	set -- $p
	prep "$1" "$2"
	out="$(bb "DevCompiler.CompileThis $3")"
	if printf '%s\n' "$out" | grep -qiE 'error|not found'; then printf '%s\n' "$out"; rc=1; continue; fi
	echo "== $3.Demo"
	bb "$3.Demo" | grep -v '^$'
done
exit $rc
