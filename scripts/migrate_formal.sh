#!/usr/bin/env bash
# Миграция контрактов (*@ *) -> Formal со сверкой вердиктов (TASK.md 17, этап 1).
#
#   scripts/migrate_formal.sh [--apply] FILE...
#   scripts/migrate_formal.sh --since REV FILE...   # ручная миграция (TASK.md 17, этап 3): FILE уже переписан на Formal,
#                                                  # «до» — его версия в git REV; сравнение то же (вердикты, OBNC)
#
# Для каждого FILE (.obn/.cp): bin/obv verify до миграции, bin/obv migrate-formal на месте, verify после;
# сравниваются код выхода и мультимножество (proc, status, label) обязательств (строки и столбцы не сравниваются:
# блок Formal стоит в другом месте, чем комментарий). Флаги verify — из tests/golden/manifest.tsv (первая строка
# verdict/safety/bitvec этого файла), иначе без флагов; метки «module invariant #k» и «global invariant #k» — одно
# (Formal.ModuleInv даёт global invariant, проверка та же). Для .obn, который OBNC собирал до миграции, OBNC должен
# собрать и переведённый (с examples/formal/Formal.obn). Перевод проверяется на копии рядом (.mig_ИМЯ, исходник не
# трогается); с --apply копия заменяет исходник, если всё совпало. Итог: строки
#   SAME FILE | DIFF FILE (причина) | SKIP FILE (причины непереводимости) | NONE FILE (нет аннотаций)
# Код выхода: 0 — нет DIFF, 1 — есть DIFF.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OBV="$ROOT/bin/obv"
OBNC="${OBNC:-$(command -v obnc || echo "$HOME/.local/bin/obnc")}"
if [ -f "$HOME/.local/include/gc.h" ]; then
	export CFLAGS="${CFLAGS:-} -I$HOME/.local/include" LDFLAGS="${LDFLAGS:-} -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"
fi
apply=0; [ "${1:-}" = --apply ] && { apply=1; shift; }
since=""; [ "${1:-}" = --since ] && { since="$2"; shift 2; }
T="$(mktemp -d "${TMPDIR:-/tmp}/obv-migr.XXXXXX")"; trap 'rm -rf "$T"' EXIT
fail=0

flags_of() {	# флаги verify из манифеста (пути --stubs/--annotations — от корня)
	local rel="${1#$ROOT/}" line out="" prev="" f
	line="$(awk -F'\t' -v p="$rel" '($1=="verdict"||$1=="safety"||$1=="bitvec") && $3==p {print $4; exit}' "$ROOT/tests/golden/manifest.tsv")"
	for f in $line; do
		case "$prev" in --stubs|--annotations) f="$ROOT/$f";; esac
		out="$out $f"; prev="$f"
	done
	case "$rel" in *.cp) out="$out --src-root $(dirname "$1")";; esac	# CP: как в gate (контракты исходника, заглушки импортов из каталога)
	printf '%s' "$out"
}
verdicts() {	# JSON verify -> отсортированные строки proc|status|label и exit
	sed -n 's/^ *"\(proc\|status\|label\|exit\)": \(.*\),\{0,1\}$/\1=\2/p' "$1" | sed 's/,$//' | awk '
		/^exit=/ {print; next}
		/^proc=/ {p=$0; next}
		/^status=/ {s=$0; next}
		/^label=/ {sub(/module invariant #/, "global invariant #"); print p "|" s "|" $0}' | sort
}
obnc_ok() {	# $1 — файл .obn: собирается ли OBNC (с Formal.obn рядом)
	local d="$T/obnc.$RANDOM" mod
	mod="$(grep -oE '^[[:space:]]*MODULE[[:space:]]+[A-Za-z][A-Za-z0-9]*' "$1" | head -1 | awk '{print $2}')"
	[ -n "$mod" ] || return 1
	mkdir -p "$d"; cp "$1" "$d/$mod.obn"; cp "$ROOT/examples/formal/Formal.obn" "$d/Formal.obn"
	(cd "$d" && "$OBNC" "$mod.obn" >/dev/null 2>&1); local rc=$?
	rm -rf "$d"; return $rc
}

for f in "$@"; do
	case "$f" in /*) ;; *) f="$(pwd)/$f";; esac
	rel="${f#$ROOT/}"
	m="$(dirname "$f")/.mig_$(basename "$f")"
	fl="$(flags_of "$f")"
	if [ -n "$since" ]; then	# до — версия REV рядом (те же каталог и --src-root), после — рабочая копия
		o="$(dirname "$f")/.orig_$(basename "$f")"
		git -C "$ROOT" show "$since:$rel" >"$o" 2>/dev/null || { echo "DIFF $rel (no $rel in $since)"; fail=1; rm -f "$o"; continue; }
		"$OBV" verify "$o" $fl --internal-format >"$T/before.json" 2>/dev/null; echo "exit=$?" >>"$T/before.json"
		ob=1; case "$f" in *.obn) obnc_ok "$o" && ob=0;; esac
		rm -f "$o"; cp "$f" "$m"; mrc=0; : >"$T/migr.log"
	else
	"$OBV" verify "$f" $fl --internal-format >"$T/before.json" 2>/dev/null; echo "exit=$?" >>"$T/before.json"
	ob=1; case "$f" in *.obn) obnc_ok "$f" && ob=0;; esac
	cp "$f" "$m"
	"$OBV" migrate-formal "$m" >"$T/migr.log" 2>&1; mrc=$?
	fi
	if [ $mrc -ne 0 ]; then
		if grep -q '^unchanged' "$T/migr.log"; then echo "NONE $rel"
		else echo "SKIP $rel ($(grep '^  ' "$T/migr.log" | sed 's/^ *//' | paste -sd ';' | cut -c1-400))"
		fi
		rm -f "$m"; continue
	fi
	if grep -q '^unchanged' "$T/migr.log"; then echo "NONE $rel"; rm -f "$m"; continue; fi
	"$OBV" verify "$m" $fl >"$T/after.json" 2>/dev/null; echo "exit=$?" >>"$T/after.json"
	why=""
	if ! diff <(verdicts "$T/before.json") <(verdicts "$T/after.json") >"$T/diff" 2>&1; then why="verdicts: $(head -6 "$T/diff" | paste -sd ' ')"; fi
	if [ -z "$why" ] && ! diff <(grep -c '"line"' "$T/before.json") <(grep -c '"line"' "$T/after.json") >/dev/null; then why="number of obligations/errors"; fi
	if [ -z "$why" ] && [ $ob -eq 0 ] && ! obnc_ok "$m"; then why="OBNC does not build the migrated module"; fi
	if [ -n "$why" ]; then echo "DIFF $rel ($why)"; fail=1
	else
		echo "SAME $rel$( [ $ob -eq 0 ] && echo ' (obnc)')"
		[ $apply -eq 1 ] && cp "$m" "$f"
	fi
	rm -f "$m"
done
exit $fail
