#!/bin/sh
# Пилот внутреннего DSL контрактов Formal (docs/discussion/formal-module.md): компилятор BlackBox принимает
# examples/formal/*.cp как обычные модули; при Formal.check = FALSE блоки IF Formal.check — мёртвый код;
# при check = TRUE контракты проверяются во время выполнения.
#
#   scripts/formal_compile.sh      # нужен мир BlackBox (bin/obv setup); всё — в копии .work/bb, BB64LIN не меняется
#
# Шаги: (1) компиляция Formal и примеров с check = FALSE, запуск FormalRun.Do; (2) размер кода FormalSortPerm
# совпадает с копией, из которой блоки IF Formal.check вырезаны (код не порождается); (3) check = TRUE —
# перекомпиляция и запуск FormalRun.Do (контракты проверяются, трапа нет).
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${OBV_WORK:-$ROOT/.work/bb}"
[ -x "$WORK/blackboxInt" ] || { echo "formal_compile: нет $WORK/blackboxInt — bin/obv setup" >&2; exit 2; }
E="$ROOT/examples/formal"
mkdir -p "$WORK/Formal/Mod" "$WORK/Formal/Code" "$WORK/Formal/Sym" "$WORK/Fstrip/Mod" "$WORK/Fstrip/Code" "$WORK/Fstrip/Sym"
rc=0
bb() { ( cd "$WORK" && printf '%s\nKernel.Quit(0)\n' "$1" | ./blackboxInt 2>&1 ); }
compile() {
	out="$(bb "DevCompiler.CompileThis $1")"
	printf '%s\n' "$out" | grep -E '^compiling|error|not found|detected' | sed 's/^/  /'
	if printf '%s\n' "$out" | grep -qiE ': error|errors? detected|not found|incompatible'; then rc=1; fi
}
setup() {	# $1 = FALSE | TRUE
	sed "s/check\* = FALSE;/check* = $1;/" "$E/Formal.cp" >"$WORK/System/Mod/Formal.cp"
	cp "$E/SortPerm.cp" "$WORK/Formal/Mod/SortPerm.cp"; cp "$E/SortPermBad.cp" "$WORK/Formal/Mod/SortPermBad.cp"
	cp "$E/Constructs.cp" "$WORK/Formal/Mod/Constructs.cp"; cp "$E/GhostBad.cp" "$WORK/Formal/Mod/GhostBad.cp"
	cp "$E/Run.cp" "$WORK/Formal/Mod/Run.cp"
	# межмодульный пример (TASK.md п. 12): FormalLib -> Formal/Mod/Lib.cp и т. д.
	cp "$E/srcroot/FormalLib.cp" "$WORK/Formal/Mod/Lib.cp"; cp "$E/srcroot/FormalUse.cp" "$WORK/Formal/Mod/Use.cp"
	cp "$E/srcroot/FormalUseBad.cp" "$WORK/Formal/Mod/UseBad.cp"
	cp "$E/Adler32Long.cp" "$WORK/Formal/Mod/Adler32Long.cp"; cp "$E/Adler32LongBad.cp" "$WORK/Formal/Mod/Adler32LongBad.cp"
	# контракты процедурных типов и методов (formal-module.md, раздел 11)
	cp "$E/Shapes.cp" "$WORK/Formal/Mod/Shapes.cp"
	# инварианты записей pack/unpack (formal-module.md, раздел 13)
	cp "$E/PackRec.cp" "$WORK/Formal/Mod/PackRec.cp"; cp "$E/PackRecBad.cp" "$WORK/Formal/Mod/PackRecBad.cp"
	# завершаемость взаимной рекурсии (formal-module.md, раздел 14)
	cp "$E/MutualRec.cp" "$WORK/Formal/Mod/MutualRec.cp"; cp "$E/MutualRecBad.cp" "$WORK/Formal/Mod/MutualRecBad.cp"
	cp "$E/srcroot/FormalSortCmp.cp" "$WORK/Formal/Mod/SortCmp.cp"; cp "$E/srcroot/FormalSortCmpUse.cp" "$WORK/Formal/Mod/SortCmpUse.cp"
	# владение в духе Rust (formal-module.md, раздел 15)
	cp "$E/Bag.cp" "$WORK/Formal/Mod/Bag.cp"; cp "$E/BagBad.cp" "$WORK/Formal/Mod/BagBad.cp"; cp "$E/BagRun.cp" "$WORK/Formal/Mod/BagRun.cp"
	# диапазоны (formal-module.md, раздел 16)
	cp "$E/Pixels.cp" "$WORK/Formal/Mod/Pixels.cp"; cp "$E/PixelsBad.cp" "$WORK/Formal/Mod/PixelsBad.cp"; cp "$E/PixelsRun.cp" "$WORK/Formal/Mod/PixelsRun.cp"
}
MODS="Formal FormalSortPerm FormalSortPermBad FormalConstructs FormalGhostBad FormalLib FormalUse FormalUseBad FormalAdler32Long FormalAdler32LongBad FormalShapes FormalPackRec FormalPackRecBad FormalMutualRec FormalMutualRecBad FormalSortCmp FormalSortCmpUse FormalBag FormalBagBad FormalBagRun FormalPixels FormalPixelsBad FormalPixelsRun FormalRun"

echo "== check = FALSE"
setup FALSE; compile "$MODS"
bb "FormalRun.Do" | grep -v '^$' | sed 's/^/  run: /'
bb "FormalBagRun.Do" | grep -v '^$' | sed 's/^/  run: /'
bb "FormalPixelsRun.Do" | grep -v '^$' | sed 's/^/  run: /'

echo "== dead code: FormalSortPerm vs copy without IF Formal.check blocks and without IMPORT Formal"
# блок без вложенных END: IF Formal.check THEN ... END[;] (perl: многострочно, нежадно)
perl -0pe 's/IF Formal\.check THEN.*?END;?//gs; s/IMPORT Formal;//; s/: Formal\.GInt/: INTEGER/g; s/FormalSortPerm/FstripSortPerm/g' \
	"$E/SortPerm.cp" >"$WORK/Fstrip/Mod/SortPerm.cp"
if grep -qE 'Formal\.(Requires|Ensures|Invariant|Decreases|AnyInt)\(|Formal\.(Pure|Lemma);' "$WORK/Fstrip/Mod/SortPerm.cp"; then echo "  strip failed"; rc=1; fi
compile FstripSortPerm
size() { bb "DevCompiler.CompileThis $1" | sed -n "s/^compiling \"$1\" *\([0-9]*\) *\([0-9]*\).*/\1 \2/p"; }
a="$(size FormalSortPerm)"; b="$(size FstripSortPerm)"
echo "  code/data bytes: FormalSortPerm $a, without blocks $b"
[ -n "$a" ] && [ "$a" = "$b" ] && echo "  same code size: IF Formal.check generates no code" || { echo "  DIFFERENT"; rc=1; }

echo "== check = TRUE (run-time contracts)"
setup TRUE; compile "$MODS"
out="$(bb "FormalRun.Do")"; printf '%s\n' "$out" | grep -v '^$' | sed 's/^/  run: /'
printf '%s\n' "$out" | grep -q 'TRAP' && rc=1
out="$(bb "FormalBagRun.Do")"; printf '%s\n' "$out" | grep -v '^$' | sed 's/^/  run: /'
printf '%s\n' "$out" | grep -q 'TRAP' && rc=1
# Take возвращает объект владельцу (Formal.Fresh): повторная передача взятого обратно — без трапа
out="$(bb "FormalBagRun.Recycle")"; printf '%s\n' "$out" | grep -v '^$' | sed 's/^/  run: /'
printf '%s\n' "$out" | grep -q 'TRAP' && { echo "  recycle: trap (Take did not clear the give mark)"; rc=1; }
# двойная передача: трап 120 из побочной таблицы Formal.Give
out="$(bb "FormalBagRun.DoubleGive")"
if printf '%s\n' "$out" | grep -q 'TRAP' && printf '%s\n' "$out" | grep -q '120'; then echo "  double give: trap 120 (ownership side table)"
else printf '%s\n' "$out" | head -20; echo "  double give: no trap 120"; rc=1
fi
out="$(bb "FormalPixelsRun.Do")"; printf '%s\n' "$out" | grep -v '^$' | sed 's/^/  run: /'
printf '%s\n' "$out" | grep -q 'TRAP' && rc=1
# аргумент вне диапазона: трап 122 из Formal.InRange (таблица Formal.Range)
out="$(bb "FormalPixelsRun.Out")"
if printf '%s\n' "$out" | grep -q 'TRAP' && printf '%s\n' "$out" | grep -q '122'; then echo "  out of range: trap 122 (Formal.InRange)"
else printf '%s\n' "$out" | head -20; echo "  out of range: no trap 122"; rc=1
fi
setup FALSE; compile "$MODS" >/dev/null
exit $rc
