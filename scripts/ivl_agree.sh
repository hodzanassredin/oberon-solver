#!/usr/bin/env bash
# Сверка пути IVL (TASK.md 13.6, docs/discussion/ivl.md) с прежним путём допущений (--no-ivl):
#   1) запросы SMT (--smt) байт в байт — по случаям манифеста эталонов (smt, verdict, bitvec, safety, bbcase)
#      и по всем CP-модулям examples/cp, tests/cp_real, tests/*/ (--dialect cp, заглушки tests/cp_real/stubs);
#   2) число доказанных/опровергнутых/неизвестных обязательств — verify (z3) по случаям verdict, safety
#      и по CP-модулям examples/cp.
#   scripts/ivl_agree.sh        # код 0 — пути согласны, 1 — расхождения
#   IVL_AGREE_FAST=1 ...        # только часть 1 (без решателя)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
OBV="$ROOT/bin/obv"
G="$ROOT/tests/golden"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
T="$(mktemp -d "${TMPDIR:-/tmp}/obv-ivl.XXXXXX")"
trap 'rm -rf "$T"' EXIT
fail=0; n=0; d=0
absflags() {
	local out="" prev=""
	for f in $1; do
		case "$prev" in --stubs|--annotations) f="$ROOT/$f";; esac
		out="$out $f"; prev="$f"
	done
	printf '%s' "$out"
}
counts() {	# число proved/failed/unknown в JSON verify или PASS/FAIL/UNKNOWN в отчёте --safety
	printf '%s %s %s\n' "$(grep -c '"status": "proved"\|^    PASS' "$1")" "$(grep -c '"status": "failed"\|^    FAIL' "$1")" \
		"$(grep -c '"status": "unknown"\|^    UNKNOWN' "$1")"
}
declare -a A B SOLVE
k=0
while IFS=$'\t' read -r kind key path flags; do
	case "$kind" in smt|verdict|bitvec|safety|bbcase) ;; *) continue;; esac
	case " $flags " in *" --safety "*) continue;; esac	# --smt не сочетается с --safety: только часть 2
	src="$ROOT/$path"; af="$(absflags "$flags")"; k=$((k + 1))
	A+=("ObvCli.Verify $src $T/a$k.smt2 $path$af --smt")
	B+=("ObvCli.Verify $src $T/b$k.smt2 $path$af --smt --no-ivl")
done <"$G/manifest.tsv"
"$OBV" run "${A[@]}" >"$T/a.log" 2>&1
"$OBV" run "${B[@]}" >"$T/b.log" 2>&1
for i in $(seq 1 $k); do
	n=$((n + 1)); cmp -s "$T/a$i.smt2" "$T/b$i.smt2" || { d=$((d + 1)); echo "FAIL smt differs: ${A[$((i - 1))]}"; fail=1; }
done
for f in examples/cp/*.cp tests/cp_real/*.cp tests/cp_real/slice/*.cp tests/cp_imeth/*.cp tests/formal_*/*.cp tests/frames/*.cp; do
	[ -f "$f" ] || continue
	n=$((n + 1))
	"$OBV" verify "$f" --stubs tests/cp_real/stubs --smt >"$T/ca.smt2" 2>/dev/null
	"$OBV" verify "$f" --stubs tests/cp_real/stubs --smt --no-ivl >"$T/cb.smt2" 2>/dev/null
	cmp -s "$T/ca.smt2" "$T/cb.smt2" || { d=$((d + 1)); echo "FAIL smt differs: $f"; fail=1; }
done
echo "ivl_agree: smt: $n cases, $d differ"
[ -n "${IVL_AGREE_FAST:-}" ] && exit $fail

n=0; d=0
while IFS=$'\t' read -r kind key path flags; do
	case "$kind" in verdict|safety) ;; *) continue;; esac
	n=$((n + 1)); af="$(absflags "$flags")"
	"$OBV" run "ObvCli.Verify $ROOT/$path $T/va.out $path$af" >/dev/null 2>&1
	"$OBV" run "ObvCli.Verify $ROOT/$path $T/vb.out $path$af --no-ivl" >/dev/null 2>&1
	ca="$(counts "$T/va.out")"; cb="$(counts "$T/vb.out")"
	[ "$ca" = "$cb" ] || { d=$((d + 1)); echo "FAIL counts differ ($ca / $cb): $path$af"; fail=1; }
done <"$G/manifest.tsv"
for f in examples/cp/*.cp; do
	n=$((n + 1))
	"$OBV" verify "$f" --stubs tests/cp_real/stubs >"$T/va.out" 2>/dev/null
	"$OBV" verify "$f" --stubs tests/cp_real/stubs --no-ivl >"$T/vb.out" 2>/dev/null
	ca="$(counts "$T/va.out")"; cb="$(counts "$T/vb.out")"
	[ "$ca" = "$cb" ] || { d=$((d + 1)); echo "FAIL counts differ ($ca / $cb): $f"; fail=1; }
done
echo "ivl_agree: verdict counts: $n cases, $d differ"
exit $fail
