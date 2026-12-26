#!/usr/bin/env bash
# Ворота CP без Python (M9, docs/adr/0011-m8-m9-cp-dialect-retire-python.md).
#
#   scripts/gate.sh            # всё: setup, Unit, эталоны, команды CLI, M8 (--dialect cp), OBNC
#   OBV_GATE_SKIP_OBNC=1 scripts/gate.sh   # без scripts/check_obnc.sh (нет obnc)
#   GATE_SLOW=1 scripts/gate.sh              # плюс медленная цель: весь CasHash --safety со слоем (минуты)
#
# Эталоны — только файлы в tests/golden (заморожены scripts/freeze_goldens.py
# из Python; список случаев — tests/golden/manifest.tsv). Сверка:
#   print/sema/instrument/smt/bbcase-smt — байт в байт (cmp);
#   verdict/bitvec/bbcase/proof/safety/cp — Obv_devGolden.Match (правило golden_matches);
#   prove — stdout, код выхода и файл кэша байт в байт (tests/golden/prove/steps.sh);
#   certify — строка "certify" (нужен cvc5, иначе SKIP).
# Нужны: bash, coreutils, sed, grep, cmp, BlackBox (bin/obv setup), z3 (vendor/z3-root —
# версия z3 входит в файлы кэша), для OBNC — obnc и cc. Python не нужен.
# Код выхода: 0 — всё зелёное, 1 — есть расхождения.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
OBV="$ROOT/bin/obv"
G="$ROOT/tests/golden"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
T="$(mktemp -d "${TMPDIR:-/tmp}/obv-gate.XXXXXX")"
trap 'rm -rf "$T"' EXIT
fail=0
# бюджет медленной цели (GATE_SLOW): запросов на процедуру, мера работы на процедуру и модуль (с), страховка по часам
SLOW_BUDGET="--query-budget 4000 --work-budget 900 --module-work-budget 3000 --deadline 7200"
section() { printf '\n== %s\n' "$*"; }
bad() { echo "FAIL $*"; fail=1; }

if command -v python3 >/dev/null 2>&1 || command -v python >/dev/null 2>&1; then
	echo "gate: note: python is on PATH (not used by the gate)"
else
	echo "gate: python is not on PATH"
fi

section "setup"
"$OBV" setup || { bad setup; exit 1; }

section "Unit (bin/obv test)"
"$OBV" test >"$T/unit.log" 2>&1; rc=$?
grep '^== Unit:' "$T/unit.log" || true
[ $rc -eq 0 ] || { tail -30 "$T/unit.log"; bad "unit tests (rc $rc)"; }

# --- эталоны по манифесту ---------------------------------------------------
absflags() {
	# --stubs/--annotations X -> абсолютный путь
	local out="" prev=""
	for f in $1; do
		case "$prev" in --stubs|--annotations) f="$ROOT/$f";; esac
		out="$out $f"; prev="$f"
	done
	printf '%s' "$out"
}

declare -A CMDS
declare -a MATCH
declare -a CMPS
add() { CMDS[$1]+="$2"$'\n'; }
while IFS=$'\t' read -r kind key path flags; do
	case "$kind" in ''|'#'*) continue;; esac
	src="$ROOT/$path"; af="$(absflags "$flags")"
	case "$kind" in
		print) mkdir -p "$T/print"
			add print "ObvCli.Print $src $T/print/$key.txt"
			CMPS+=("$G/print/$key.txt $T/print/$key.txt");;
		sema) mkdir -p "$T/sema"
			add sema "ObvCli.Check $src $T/sema/$key.txt$af"
			CMPS+=("$G/semantics/$key.txt $T/sema/$key.txt");;
		instrument) mkdir -p "$T/instr"
			add instrument "ObvInstrument.Run $src $T/instr/$key.txt"
			CMPS+=("$G/instrument/$key.txt $T/instr/$key.txt");;
		smt) mkdir -p "$T/smt"
			add smt "ObvCli.Verify $src $T/smt/$key.smt2 $path$af --smt"
			CMPS+=("$G/smt/$key.smt2 $T/smt/$key.smt2");;
		verdict) mkdir -p "$T/verdict"
			add verdict "ObvCli.Verify $src $T/verdict/$key.json $path$af"
			MATCH+=("json verdict:$key $G/$key.json $T/verdict/$key.json");;
		safety) mkdir -p "$T/safety"
			add safety "ObvCli.Verify $src $T/safety/$key.txt $path$af"
			MATCH+=("safety safety:$key $G/safety/$key.json $T/safety/$key.txt");;
		bitvec) mkdir -p "$T/bitvec"
			add bitvec "ObvCli.Verify $src $T/bitvec/$key.json $path$af"
			MATCH+=("json bitvec:$key $G/bitvec/$key.json $T/bitvec/$key.json");;
		proof) mkdir -p "$T/proof"
			add proof "ObvCli.Verify $src $T/proof/$key.json x$af --reasons"
			MATCH+=("proof proof:$key $G/proof/$key.json $T/proof/$key.json");;
		bbcase) mkdir -p "$T/bbcase"
			add bbcase "ObvCli.Verify $src $T/bbcase/$key.json $path$af"
			add bbcase "ObvCli.Verify $src $T/bbcase/$key.smt2 $path$af --smt"
			CMPS+=("$G/bb_cases/$key.smt2 $T/bbcase/$key.smt2")
			MATCH+=("bbcase bbcase:$key $G/bb_cases/$key.json $T/bbcase/$key.json");;
		certify) printf '%s\t%s\t%s\n' "$key" "$path" "$flags" >>"$T/certify.tsv";;
		*) bad "manifest: unknown kind $kind";;
	esac
done <"$G/manifest.tsv"

for kind in print sema instrument smt verdict safety bitvec proof bbcase; do
	[ -n "${CMDS[$kind]:-}" ] || continue
	section "golden: $kind"
	mapfile -t lines < <(printf '%s' "${CMDS[$kind]}")
	"$OBV" run "${lines[@]}" >"$T/$kind.log" 2>&1; rc=$?
	if [ $rc -ne 0 ] && [ $rc -ne 1 ] && [ $rc -ne 2 ]; then tail -20 "$T/$kind.log"; bad "$kind: bin/obv run rc $rc"; fi
	echo "${#lines[@]} commands, rc $rc"
done

section "golden: byte-identical files"
n=0; d=0
for pair in "${CMPS[@]}"; do
	set -- $pair; n=$((n + 1))
	if ! cmp -s "$1" "$2"; then d=$((d + 1)); bad "differs: ${1#$ROOT/}"; fi
done
echo "$n files, $d differ"

# --- M8: --dialect cp (эталоны CP, tests/golden/cp) ---------------------------
section "M8: --dialect cp"
mkdir -p "$T/cp"
for f in examples/cp/*.cp tests/cp_real/*.cp; do
	stem="$(basename "$f" .cp)"
	st=(); case "$f" in tests/cp_real/*) st=(--stubs tests/cp_real/stubs);; esac
	"$OBV" verify "$f" "${st[@]}" >"$T/cp/$stem.json" 2>/dev/null
	echo "$?" >"$T/cp/$stem.rc"
	"$OBV" check "$f" "${st[@]}" >"$T/cp/$stem.check.txt" 2>&1
	MATCH+=("json cp:$stem $G/cp/$stem.json $T/cp/$stem.json")
	cmp -s "$G/cp/$stem.rc" "$T/cp/$stem.rc" || bad "cp: exit code of $f: $(cat "$T/cp/$stem.rc") != $(cat "$G/cp/$stem.rc")"
	cmp -s "$G/cp/$stem.check.txt" "$T/cp/$stem.check.txt" || bad "cp: bin/obv check $f differs"
done
# режим безопасности на CP (ADR 0012): вердикты без входов контрпримеров (они зависят от z3)
# LoopInv — вывод инвариантов цикла (ADR 0012 п. 7): хорошие процедуры доказаны целиком, Bad* не доказаны
# CasStore — POINTER TO ARRAY, методы (ADR 0012 п. 11–12); CasHashRound — срез CasHash (раунд SHA-256, начало Of): скорость int2bv и ложная тревога MIN(LONGINT)
for f in examples/cp/Dialect.cp examples/cp/Narrow.cp examples/cp/Hooks.cp tests/cp_real/CryptoBase64.cp tests/cp_real/CryptoARC4.cp tests/cp_real/CasStore.cp tests/cp_real/CommV24__Lin.cp examples/cp/AnyPtr.cp tests/cp_real/slice/CasHashRound.cp examples/cp/SysArgs.cp examples/cp/MethodBind.cp examples/cp/SysOwn.cp examples/cp/OpenOpen.cp examples/cp/Unblock.cp examples/cp/UnblockLast.cp tests/cp_real/ComUnblock.cp examples/cp/LoopInv.cp examples/cp/StrCopy.cp examples/cp/SysValRec.cp; do
	stem="$(basename "$f" .cp)"
	"$OBV" verify "$f" --stubs tests/cp_real/stubs --safety --keep-going 2>&1 | grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.safety.txt"
	cmp -s "$G/cp/$stem.safety.txt" "$T/cp/$stem.safety.txt" || bad "cp: bin/obv verify --safety $f differs"
done
# слияние заглушек одного модуля из двух каталогов --stubs (ADR 0012 п. 40): ручная приоритетнее, недостающее — из второй
"$OBV" verify tests/cp_merge/Merge.cp --stubs tests/cp_real/stubs --stubs tests/cp_merge/stubs2 --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/Merge.safety.txt"
cmp -s "$G/cp/Merge.safety.txt" "$T/cp/Merge.safety.txt" || bad "cp: stub merge (tests/cp_merge) differs"
# совместимость параметров CP (Appendix A, docs/findings/sweep_2026-12-25.md «argument type»): строка GUID -> COM.GUID,
# строка -> ARRAY n OF CHAR, неявное разыменование (8.1), массив/строка -> POINTER TO ARRAY (неявный адрес), равные
# POINTER TO ARRAY OF E; *Bad не доказаны (AdrBad/AdrGlobBad: массив неизвестен после вызова), Skip* — точная причина
"$OBV" verify tests/cp_argcompat/ArgCompat.cp --stubs tests/cp_real/stubs --stubs tests/cp_argcompat/stubs --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/ArgCompat.safety.txt"
cmp -s "$G/cp/ArgCompat.safety.txt" "$T/cp/ArgCompat.safety.txt" || bad "cp: parameter compatibility (tests/cp_argcompat) differs"
grep -q 'SKIPPED \(GuidOk\|PadOk\|DerefOk\|AdrOk\|PtrEqOk\)' "$T/cp/ArgCompat.safety.txt" && bad "cp: compatible argument skipped (tests/cp_argcompat)"
# SYSTEM.THISARRAY(a, n) на месте VAR-параметра: открытый массив длины n, n >= 0 — обязательство (sweep_2026-12-26.md)
"$OBV" verify tests/cp_thisarray/ThisArr.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/ThisArr.safety.txt"
cmp -s "$G/cp/ThisArr.safety.txt" "$T/cp/ThisArr.safety.txt" || bad "cp: SYSTEM.THISARRAY VAR argument (tests/cp_thisarray) differs"
# выводимый инвариант x # NIL из тела модуля (ObvVc.InitOnce, sweep_2026-12-26.md, исправления)
"$OBV" verify tests/cp_initonce/InitOnce.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/InitOnce.safety.txt"
cmp -s "$G/cp/InitOnce.safety.txt" "$T/cp/InitOnce.safety.txt" || bad "cp: inferred module invariant (tests/cp_initonce) differs"
# p^ на месте VAR-параметра метода: длина массива не хавочится вызовом (ObvVc.LenKey), настоящее копирование — FAIL
"$OBV" verify tests/cp_initonce/VarDeref.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/VarDeref.safety.txt"
cmp -s "$G/cp/VarDeref.safety.txt" "$T/cp/VarDeref.safety.txt" || bad "cp: p^ as a VAR argument of a method (tests/cp_initonce/VarDeref.cp) differs"
# выводимые инварианты модуля: x # NIL, lo <= x <= hi по всем записям (ObvModInv, sweep_2026-12-26.md, раздел 6)
"$OBV" verify tests/cp_modinv/ModInv.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/ModInv.safety.txt"
cmp -s "$G/cp/ModInv.safety.txt" "$T/cp/ModInv.safety.txt" || bad "cp: inferred module invariants (tests/cp_modinv) differ"
# выводимый инвариант переменной x- в заглушке (ObvStubGen.InferredInvariants, раздел 7): клиент предполагает его
"$OBV" verify tests/cp_modinv/src/InvUse.cp --src-root tests/cp_modinv/src --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/InvUse.safety.txt"
cmp -s "$G/cp/InvUse.safety.txt" "$T/cp/InvUse.safety.txt" || bad "cp: inferred invariant of x- through the stub (tests/cp_modinv/src) differs"
# глобал на месте VAR-параметра, обращение вызываемой только через обратный вызов (ObvVc.ParamCbSafe)
"$OBV" verify tests/cp_varglobal/VarGlob.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/VarGlob.safety.txt"
cmp -s "$G/cp/VarGlob.safety.txt" "$T/cp/VarGlob.safety.txt" || bad "cp: VAR argument vs global via callback (tests/cp_varglobal) differs"
# классы вариантов динамического типа (ObvVc.DynTests): один вариант на класс, вложенная проверка, вызов метода
"$OBV" verify tests/cp_variants/DynClass.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/DynClass.safety.txt"
cmp -s "$G/cp/DynClass.safety.txt" "$T/cp/DynClass.safety.txt" || bad "cp: dynamic type variant classes (tests/cp_variants) differs"
# слои аннотаций (ADR 0012 п. 52): FORALL в объектном инварианте, кандидаты «поиск»/«заполнение» под постусловие,
# ацикличность списков CasStore (завершение Find/FindRef при CasHash.Equal с контрактом заглушки)
for pair in examples/cp/ObjInvForall.cp:examples/cp/ObjInvForall.ann examples/cp/ScanFill.cp:examples/cp/ScanFill.ann \
	tests/cp_real/CasStore.cp:tests/cp_real/ann/CasStore.ann examples/cp/CallsContract.cp:examples/cp/CallsContract.ann; do
	f="${pair%%:*}"; a="${pair#*:}"; stem="$(basename "$f" .cp)"
	"$OBV" verify "$f" --stubs tests/cp_real/stubs --annotations "$a" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.ann.safety.txt"
	cmp -s "$G/cp/$stem.ann.safety.txt" "$T/cp/$stem.ann.safety.txt" || bad "cp: bin/obv verify --safety --annotations $a differs"
done
# контракты только в исходнике (ADR 0012 п. 58): заглушка ContractLib.def из исходника с (*@ *) и ASSERT; verify --src-root
# генерирует её на лету; ContractLib сам проверен (--safety проверяет его (*@ ensures *)); ContractUseBad нарушает предусловие Div
SR=examples/cp/srcroot
rm -rf "$T/cp/srcstubs"; mkdir -p "$T/cp/srcstubs"
"$OBV" stubgen "$SR" "$T/cp/srcstubs" ContractLib 2>"$T/cp/stubgen.err"
cmp -s "$G/cp/srcroot/ContractLib.def" "$T/cp/srcstubs/ContractLib.def" || bad "cp: stubgen with source contracts ($SR/ContractLib.cp) differs"
for stem in ContractLib ContractUse ContractUseBad; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.src.safety.txt"
	cmp -s "$G/cp/srcroot/$stem.safety.txt" "$T/cp/$stem.src.safety.txt" || bad "cp: verify --src-root --safety $SR/$stem.cp differs"
done
for stem in ContractUse ContractUseBad; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" >"$T/cp/$stem.src.json" 2>/dev/null; echo "$?" >>"$T/cp/$stem.src.json"
	cmp -s "$G/cp/srcroot/$stem.json" "$T/cp/$stem.src.json" || bad "cp: verify --src-root $SR/$stem.cp differs"
done
grep -q '^    FAIL .*ContractUseBad.cp:10:8  precondition of callee' "$T/cp/ContractUseBad.src.safety.txt" || bad "cp: --src-root: violated precondition of ContractLib.Div not FAIL"
# регрессия 64a2ec7: перенесённые предложения с константой другого модуля (B.lim) — процедура не пропадает из заглушки,
# предложение сводится к константе импорта; непринимаемое загрузчиком предложение (IS B.T) опускается одно, с заметкой
"$OBV" stubgen "$SR" "$T/cp/srcstubs" ContractQual ContractTyped 2>>"$T/cp/stubgen.err"
for stem in ContractQual ContractTyped; do
	cmp -s "$G/cp/srcroot/$stem.def" "$T/cp/srcstubs/$stem.def" || bad "cp: stubgen with qualified constants ($SR/$stem.cp) differs"
done
for stem in ContractQual ContractQualUse ContractQualBad ContractTypedUse; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.src.safety.txt"
	cmp -s "$G/cp/srcroot/$stem.safety.txt" "$T/cp/$stem.src.safety.txt" || bad "cp: verify --src-root --safety $SR/$stem.cp differs"
done
for stem in ContractQualUse ContractQualBad; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" >"$T/cp/$stem.src.json" 2>/dev/null; echo "$?" >>"$T/cp/$stem.src.json"
	cmp -s "$G/cp/srcroot/$stem.json" "$T/cp/$stem.src.json" || bad "cp: verify --src-root $SR/$stem.cp differs"
done
grep -q '^    FAIL .*ContractQualBad.cp:9:8  precondition of callee' "$T/cp/ContractQualBad.src.safety.txt" || bad "cp: qualified constant in carried requires not checked"
grep -q 'stub ContractTyped: Typed clause 2 (warning: requires not usable' "$T/cp/ContractTypedUse.src.safety.txt" || bad "cp: dropped stub requires without warning"
# регрессия 64a2ec7, вторая грань: условия о закрытых полях записей (f.state) не переносятся (заметка «private field»),
# процедуры клиента не пропускаются, прочие предложения действуют; старая заглушка с такими условиями (stalestubs) —
# загрузчик опускает предложение, а не процедуру клиента
"$OBV" stubgen "$SR" "$T/cp/srcstubs" ContractPriv 2>>"$T/cp/stubgen.err"
cmp -s "$G/cp/srcroot/ContractPriv.def" "$T/cp/srcstubs/ContractPriv.def" || bad "cp: stubgen with private fields ($SR/ContractPriv.cp) differs"
for stem in ContractPrivUse ContractPrivBad; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.src.safety.txt"
	cmp -s "$G/cp/srcroot/$stem.safety.txt" "$T/cp/$stem.src.safety.txt" || bad "cp: verify --src-root --safety $SR/$stem.cp differs"
	"$OBV" verify "$SR/$stem.cp" --stubs examples/cp/stalestubs --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.stale.safety.txt"
	cmp -s "$G/cp/srcroot/$stem.stale.safety.txt" "$T/cp/$stem.stale.safety.txt" || bad "cp: verify --stubs stalestubs --safety $SR/$stem.cp differs"
done
grep -q 'not carried: private field state' "$T/cp/srcstubs/ContractPriv.def" || bad "cp: private field clause carried"
grep -q 'SKIPPED' "$T/cp/ContractPrivUse.stale.safety.txt" "$T/cp/ContractPrivUse.src.safety.txt" && bad "cp: client skipped on private field clause"
grep -q '^    FAIL .*ContractPrivBad.cp:8:19  precondition of callee' "$T/cp/ContractPrivBad.stale.safety.txt" || bad "cp: stale stub: other requires not enforced"
# пропущенные процедуры не теряются (код выхода 4, README «Коды выхода»): JSON "skipped" — эталон cp/SkipProc.json
# выше; --safety --keep-going — SKIPPED и код 4; --allow-skipped — 0
"$OBV" verify examples/cp/SkipProc.cp --safety --keep-going >"$T/cp/SkipProc.safety.out" 2>&1; rc=$?
[ $rc -eq 4 ] && grep -q '^  SKIPPED Nested: open arrays of open arrays' "$T/cp/SkipProc.safety.out" || bad "cp: --safety --keep-going: skipped procedure not reported with exit 4 (rc $rc)"
"$OBV" verify examples/cp/SkipProc.cp --allow-skipped >/dev/null 2>&1; rc=$?
[ $rc -eq 0 ] || bad "cp: verify --allow-skipped: exit $rc != 0"
"$OBV" verify examples/cp/SkipProc.cp --safety --keep-going --allow-skipped >/dev/null 2>&1; rc=$?
[ $rc -eq 0 ] || bad "cp: verify --safety --keep-going --allow-skipped: exit $rc != 0"
# проверки типа в перенесённых предложениях (p IS Leaf своего типа, p IS B.T импорта): загрузчик разрешает имя типа в
# контексте заглушки (A.TypeRef), клиент без импорта ContractBase проверяется против них
"$OBV" stubgen "$SR" "$T/cp/srcstubs" ContractIs 2>>"$T/cp/stubgen.err"
cmp -s "$G/cp/srcroot/ContractIs.def" "$T/cp/srcstubs/ContractIs.def" || bad "cp: stubgen with IS ($SR/ContractIs.cp) differs"
for stem in ContractIsUse ContractIsBad; do
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.src.safety.txt"
	cmp -s "$G/cp/srcroot/$stem.safety.txt" "$T/cp/$stem.src.safety.txt" || bad "cp: verify --src-root --safety $SR/$stem.cp differs"
	"$OBV" verify "$SR/$stem.cp" --src-root "$SR" >"$T/cp/$stem.src.json" 2>/dev/null; echo "$?" >>"$T/cp/$stem.src.json"
	cmp -s "$G/cp/srcroot/$stem.json" "$T/cp/$stem.src.json" || bad "cp: verify --src-root $SR/$stem.cp differs"
done
grep -q '^Total: 7 proved, 0 failed' "$T/cp/ContractIsUse.src.safety.txt" || bad "cp: IS preconditions of stub not proved"
[ "$(grep -c '^    FAIL .*precondition of callee' "$T/cp/ContractIsBad.src.safety.txt")" = 4 ] || bad "cp: IS preconditions of stub not checked"
grep -q '^    FAIL .*ContractTypedUse.cp:9:3  precondition of callee' "$T/cp/ContractTypedUse.src.safety.txt" || bad "cp: imported IS in stub requires not checked"
# пилот распределителя ядра BlackBox (ADR 0012 п. 57, docs/findings/kernel_allocator_pilot.md): срез Kernel.NewBlock до
# и после исправления «sliver» со слоем требований; до — ASSERT 22 FAIL (tsize = 262096), после — PASS. Бюджет запросов
# детерминированный: тело GetOldFreeBlock (нужны инварианты кучи) — SKIPPED, вызовы его — по контракту
for f in tests/cp_real/kernel/KernelAlloc.cp tests/cp_real/kernel/KernelAllocFix.cp; do
	stem="$(basename "$f" .cp)"
	"$OBV" verify "$f" --stubs tests/cp_real/kernel/stubs --annotations tests/cp_real/kernel/KernelAlloc.ann --safety --keep-going \
		--query-budget 40 2>&1 | grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/$stem.ann.safety.txt"
	cmp -s "$G/cp/$stem.ann.safety.txt" "$T/cp/$stem.ann.safety.txt" || bad "cp: kernel allocator pilot $f differs"
done
grep -q '^    FAIL .*KernelAlloc.cp:275:4  ASSERT may fail' "$T/cp/KernelAlloc.ann.safety.txt" || bad "cp: kernel pilot: NewBlock ASSERT 22 not FAIL before the fix"
grep -q 'KernelAllocFix.cp:277:4 ' "$T/cp/KernelAllocFix.ann.safety.txt" && bad "cp: kernel pilot: NewBlock ASSERT 22 not proved after the fix"
# тот же пилот с инвариантом объекта кластера по методике pack/unpack (TASK.md 16): выравнивание каждого кластера списка
# даёт DISJOINT(c, new) — постусловие MakeFreeMulticluster и переполнения строки 250 доказаны; цена — обязательства
# непересечения записей FreeDesc/IntArr с упакованными кластерами в Insert/Erase (нужны инварианты кучи)
"$OBV" verify tests/cp_real/kernel/KernelAllocPack.cp --stubs tests/cp_real/kernel/stubs --annotations tests/cp_real/kernel/KernelAllocPack.ann \
	--safety --keep-going --query-budget 80 2>&1 | grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/cp/KernelAllocPack.ann.safety.txt"
cmp -s "$G/cp/KernelAllocPack.ann.safety.txt" "$T/cp/KernelAllocPack.ann.safety.txt" || bad "cp: kernel allocator pack pilot differs"
grep -qE 'KernelAllocPack.cp:(36:37|250:[0-9]+) ' "$T/cp/KernelAllocPack.ann.safety.txt" && bad "cp: kernel pack pilot: MakeFreeMulticluster postcondition/overflow not proved"
grep -q 'KernelAllocPack.cp:289:4 ' "$T/cp/KernelAllocPack.ann.safety.txt" && bad "cp: kernel pack pilot: NewBlock ASSERT 22 not proved"
# пилот «уровень 2» на кодогенераторе amd64 (docs/findings/codegen_amd64_pilot.md): срез DevCPLamd64.GenPush до и после
# А9 с контрактами Formal; до — FAIL «не читать за конец значения», после — доказано; «прочитать целиком» после — UNKNOWN
# (Real64 через mov r11d — 4 байта из 8, подтверждено прогоном). AllocAndInitPtrs1 (А1) — минуты: только GATE_SLOW
for stem in Push PushFix; do
	"$OBV" verify "tests/cp_real/codegen/$stem.cp" --dialect cp >"$T/cp/codegen-$stem.json" 2>/dev/null; echo "$?" >>"$T/cp/codegen-$stem.json"
	cmp -s "$G/cp/codegen/$stem.json" "$T/cp/codegen-$stem.json" || bad "cp: codegen pilot tests/cp_real/codegen/$stem.cp differs"
done
if [ -n "${GATE_SLOW:-}" ]; then
	for stem in PtrInit PtrInitFix; do
		"$OBV" verify "tests/cp_real/codegen/$stem.cp" --dialect cp >"$T/cp/codegen-$stem.json" 2>/dev/null; echo "$?" >>"$T/cp/codegen-$stem.json"
		cmp -s "$G/cp/codegen/$stem.json" "$T/cp/codegen-$stem.json" || bad "cp: codegen pilot tests/cp_real/codegen/$stem.cp differs"
	done
fi
"$ROOT/scripts/codegen_pilot_run.sh" >"$T/codegen-run.log" 2>&1 || { cat "$T/codegen-run.log"; bad "cp: scripts/codegen_pilot_run.sh"; }
grep -q 'zeroed slot \[FP-12, FP-4), rsp = FP-12 (expected FP-8): FAILED' "$T/codegen-run.log" \
	&& grep -q 'zeroed slot \[FP-8, FP0), rsp = FP-8 (expected FP-8): ok' "$T/codegen-run.log" \
	&& grep -q 'bytes FF 30; reads 8 of 4' "$T/codegen-run.log" && grep -q 'over-read 0, truncated 320' "$T/codegen-run.log" \
	|| { cat "$T/codegen-run.log"; bad "cp: codegen pilot run: expected A1/A9 counterexamples"; }
# GATE_SLOW=1 (ADR 0012 п. 54): весь CasHash в режиме безопасности со слоем tests/cp_real/ann/CasHash.ann — долго
# (минуты); бюджеты детерминированные (запросы и мера работы), срок по часам — страховка: строка «Budget:» эталона
# (запросы, 0 срабатываний страховок) подтверждает, что итог не зависит от загрузки машины
if [ -n "${GATE_SLOW:-}" ]; then
	"$OBV" verify tests/cp_real/CasHash.cp --stubs tests/cp_real/stubs --annotations tests/cp_real/ann/CasHash.ann --safety --keep-going \
		$SLOW_BUDGET 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total|^Budget' | sed 's/, work .* Mlist = [0-9]* s,/,/' >"$T/cp/CasHash.ann.slow.txt"
	cmp -s "$G/cp/CasHash.ann.slow.txt" "$T/cp/CasHash.ann.slow.txt" || bad "cp (GATE_SLOW): CasHash --safety --annotations differs"
	grep -q ' 0 emergency caps$' "$T/cp/CasHash.ann.slow.txt" || bad "cp (GATE_SLOW): CasHash: wall-clock emergency cap fired"
	echo "GATE_SLOW: CasHash $(grep '^Total' "$T/cp/CasHash.ann.slow.txt")"
fi
# O7-режим не принимает ASSERT с кодом
"$OBV" check examples/cp/Counter.cp --dialect o7 >/dev/null 2>"$T/cp/o7.err"
grep -q "Oberon-07 ASSERT takes exactly one argument" "$T/cp/o7.err" || bad "cp: --dialect o7 accepts ASSERT(c, n)"

section "golden: JSON (Obv_devGolden.Match)"
mcmds=()
for m in "${MATCH[@]}"; do mcmds+=("Obv_devGolden.Match $m"); done
"$OBV" run "${mcmds[@]}" >"$T/match.log" 2>&1
grep -c '^ok ' "$T/match.log" | sed 's/$/ match/'
if grep '^DIFF ' "$T/match.log"; then fail=1; fi
nm="$(grep -c '^ok \|^DIFF ' "$T/match.log")"
[ "$nm" -eq "${#MATCH[@]}" ] || bad "Obv_devGolden.Match: $nm results for ${#MATCH[@]} cases"

# --- prove (M7): замороженные выводы proof_cli ---------------------------------
section "prove (tests/golden/prove)"
P="$G/prove"
declare -A PK=([goal114]=examples/binary_search_goal114.json)
for p in "$P"/packets/*.json; do PK[$(basename "$p" .json)]="${p#$ROOT/}"; done
cache="$T/prove-cache.json"
np=0
step() {
	local sid="$1" packet="$2" cin="$3" need="$4"; shift 5
	local args=("${PK[$packet]}" "$@")
	case "$cin" in
		-) ;;
		new) rm -f "$cache"; args+=(--cache "$cache");;
		*) cp "$P/$cin" "$cache"; args+=(--cache "$cache");;
	esac
	"$OBV" prove "${args[@]}" >"$T/$sid.out" 2>"$T/$sid.err"; echo "$?" >"$T/$sid.rc"
	np=$((np + 1))
	cmp -s "$P/$sid.out" "$T/$sid.out" || bad "prove $sid: stdout differs"
	cmp -s "$P/$sid.rc" "$T/$sid.rc" || bad "prove $sid: exit $(cat "$T/$sid.rc") != $(cat "$P/$sid.rc")"
	if [ "$cin" != - ]; then cmp -s "$P/$sid.cache-out.json" "$cache" || bad "prove $sid: cache file differs"; fi
	if [ -n "$need" ]; then grep -qF "$need" "$T/$sid.err" || bad "prove $sid: no '$need' on stderr"; fi
}
. "$P/steps.sh"
echo "$np steps"
# агент в своей группе процессов: по тайм-ауту умирает вся группа
marker="$T/grandchild.txt"
"$OBV" prove "${PK[closed]}" --json --agent-cmd "(sleep 2; echo alive > $marker) & sleep 5" --agent-timeout-ms 300 >"$T/kill.out" 2>&1
grep -q "agent timed out" "$T/kill.out" || bad "prove: agent timeout message"
sleep 2.5
[ ! -e "$marker" ] || bad "prove: agent process group survived the timeout"

# --- prove --lean (TASK.md 10.1, открытая задача 10): пакеты FOL -> теорема Lean 4 ----------------
section "prove lean (tests/golden/prove_lean)"
PL="$G/prove_lean"; mkdir -p "$T/prove_lean"
# перевод (--lean-out) и вердикт без Lean — всегда; divvar: деление на переменную не переводится (причина в сообщении)
for stem in translation mono divvar; do
	OBV_LEAN=none "$OBV" prove "$PL/$stem.json" --lean --lean-out "$T/prove_lean/$stem.lean" >"$T/prove_lean/$stem.out" 2>"$T/prove_lean/$stem.err"
	echo "$?" >"$T/prove_lean/$stem.rc"
	cmp -s "$PL/$stem.nolean.out" "$T/prove_lean/$stem.out" || bad "prove lean $stem: stdout without Lean differs"
	cmp -s "$PL/$stem.nolean.rc" "$T/prove_lean/$stem.rc" || bad "prove lean $stem: exit without Lean differs"
	if [ -e "$PL/$stem.lean" ]; then cmp -s "$PL/$stem.lean" "$T/prove_lean/$stem.lean" || bad "prove lean $stem: Lean theorem differs"; fi
done
grep -q "lean is not available" "$T/prove_lean/mono.err" || bad "prove lean: no warning without Lean"
echo "translation: ok"
PLEAN="${OBV_LEAN:-}"
if [ -z "$PLEAN" ]; then
	if command -v lean >/dev/null 2>&1; then PLEAN="$(command -v lean)"; elif [ -x "$HOME/.elan/bin/lean" ]; then PLEAN="$HOME/.elan/bin/lean"; fi
fi
[ "$PLEAN" = none ] && PLEAN=""
if [ -n "$PLEAN" ]; then
	# тактики из файла: Z3/ядро не доказали (индукция), Lean доказал; затем кэш без тактик; агент; ложный пакет — нет
	"$OBV" prove "$PL/mono.json" --lean --lean-tactics "$PL/mono.tactics" --lean-cache "$T/prove_lean/cache.json" >"$T/prove_lean/mono.tactics.out" 2>/dev/null
	echo "$?" >"$T/prove_lean/mono.tactics.rc"
	cmp -s "$PL/mono.tactics.out" "$T/prove_lean/mono.tactics.out" || bad "prove lean: mono with tactics: stdout differs"
	cmp -s "$PL/mono.tactics.rc" "$T/prove_lean/mono.tactics.rc" || bad "prove lean: mono with tactics: exit differs"
	grep -q '"lean": "Lean' "$T/prove_lean/cache.json" || bad "prove lean: cache without Lean version"
	"$OBV" prove "$PL/mono.json" --lean --lean-cache "$T/prove_lean/cache.json" --json >"$T/prove_lean/mono.cache.json" 2>/dev/null; rc=$?
	[ $rc -eq 0 ] && grep -q 'tactics: lemma cache' "$T/prove_lean/mono.cache.json" && grep -q '"prover": "lean"' "$T/prove_lean/mono.cache.json" \
		|| bad "prove lean: cached tactics not reused (rc $rc)"
	cat >"$T/prove_lean/agent.sh" <<AGENT
#!/bin/sh
cat >/dev/null
printf '{"lean": "%s"}\n' "\$(sed 's/\\\\/\\\\\\\\/g; s/"/\\\\"/g' '$PL/mono.tactics' | awk '{printf "%s\\\\n", \$0}')"
AGENT
	chmod +x "$T/prove_lean/agent.sh"
	"$OBV" prove "$PL/mono.json" --lean --lean-agent-cmd "$T/prove_lean/agent.sh" --json >"$T/prove_lean/mono.agent.json" 2>/dev/null; rc=$?
	[ $rc -eq 0 ] && grep -q 'tactics: agent' "$T/prove_lean/mono.agent.json" || bad "prove lean: agent tactics not accepted (rc $rc)"
	"$OBV" prove "${PK[false]}" --lean --json >"$T/prove_lean/false.json" 2>/dev/null; rc=$?
	[ $rc -eq 1 ] && ! grep -q '"prover": "lean"' "$T/prove_lean/false.json" || bad "prove lean: false packet proved by Lean (rc $rc)"
	echo "lean: tactics file, cache, agent, false packet: ok"
else
	echo "SKIP prove lean: lean is not installed"
fi

# --- certify (нужен cvc5) -------------------------------------------------------
section "certify"
if command -v cvc5 >/dev/null 2>&1 || [ -x "$HOME/.local/bin/cvc5" ] || [ -n "${CVC5:-}" ]; then
	while IFS=$'\t' read -r key path flags; do
		want="$(sed -n 's/^ *"summary": \(.*\)$/\1/p' "$G/certify/$key.json" | sed 's/,$//')"
		# shellcheck disable=SC2086
		got="$("$OBV" verify "$path" $flags --certify 2>/dev/null | sed -n 's/^ *"certify": \(.*\),\{0,1\}$/\1/p' | sed 's/,$//')"
		[ "$got" = "$want" ] && echo "ok   certify:$key" || bad "certify:$key: $got != $want"
	done <"$T/certify.tsv"
	# TASK.md 14.2: доказательства проверяет CP; с carcara — таблица согласия (golden "agreement")
	if command -v carcara >/dev/null 2>&1 || [ -x "$HOME/.local/bin/carcara" ] || [ -n "${CARCARA:-}" ]; then
		while IFS=$'\t' read -r key path flags; do
			want="$(sed -n 's/^ *"agreement": \(.*\)$/\1/p' "$G/certify/$key.json")"
			[ -n "$want" ] || continue
			# shellcheck disable=SC2086
			got="$("$OBV" verify "$path" $flags --certify --certify-checker=both 2>/dev/null | sed -n 's/^ *"certify_agreement": \(.*\)$/\1/p')"
			[ "$got" = "$want" ] && echo "ok   certify-agreement:$key" || bad "certify-agreement:$key: $got != $want"
		done <"$T/certify.tsv"
	else
		echo "SKIP certify-agreement: carcara is not installed"
	fi
	want="$(sed -n 's/^ *"summary": \(.*\)$/\1/p' "$G/certify/examples__loop.json" | sed 's/,$//')"
	got="$("$OBV" verify examples/loop.obn --certify --certify-checker=cp 2>/dev/null | sed -n 's/^ *"certify": \(.*\),\{0,1\}$/\1/p' | sed 's/,$//')"
	[ "$got" = "$want" ] && echo "ok   certify: --certify-checker=cp" || bad "certify: --certify-checker=cp: $got != $want"
else
	echo "SKIP certify: cvc5 is not installed"
fi

# --- TASK.md 14.2: проверка Alethe на CP на сохранённых доказательствах (cvc5 не нужен) ---
section "alethe"
( cd "$G/alethe" && args=""; for a in *.alethe; do args="$args ${a%.alethe}.smt2 $a"; done
  # shellcheck disable=SC2086
  "$OBV" alethe $args | sed "s|$PWD/||" | LC_ALL=C sort ) >"$T/alethe.txt"
cmp -s "$G/alethe/expected.txt" "$T/alethe.txt" && echo "ok   alethe: saved proofs (valid, holey, forged)" || bad "alethe: bin/obv alethe tests/golden/alethe differs"

# --- lean (TASK.md 10.1, ADR 0013): леммы ядром Lean 4 ------------------------------
section "lean"
# без lean: лемма и всё, что на неё опирается, — не PROVED (проверяется всегда)
# (и без ядра CP для лемм, TASK.md 14.4: оно доказало бы CountRange без Lean — раздел "lemma kernel-cp")
"$OBV" verify examples/lean/count_lemma.obn --no-lean --no-kernel-cp >"$T/nolean.json" 2>/dev/null; rc=$?
[ $rc -eq 1 ] || bad "lean: --no-lean --no-kernel-cp exit $rc != 1"
grep -q '"prover"' "$T/nolean.json" && bad "lean: --no-lean reports a Lean verdict"
LEANBIN="${OBV_LEAN:-}"
if [ -z "$LEANBIN" ]; then
	if command -v lean >/dev/null 2>&1; then LEANBIN="$(command -v lean)"; elif [ -x "$HOME/.elan/bin/lean" ]; then LEANBIN="$HOME/.elan/bin/lean"; fi
fi
[ "$LEANBIN" = none ] && LEANBIN=""
if [ -n "$LEANBIN" ]; then
	echo "$("$LEANBIN" --version 2>/dev/null | head -1)"
	mkdir -p "$T/lean"; lcmds=()
	for f in examples/lean/*.obn; do
		stem="$(basename "$f" .obn)"
		"$OBV" verify "$f" --no-kernel-cp >"$T/lean/$stem.json" 2>/dev/null	# ядро Lean, не ядро CP (14.4)
		lcmds+=("Obv_devGolden.Match json lean:$stem $G/lean/$stem.json $T/lean/$stem.json")
	done
	# сортировки книги Вирта с леммами на Lean (TASK.md 10.11): HeapSort — Heap0Max (вершина кучи — максимум),
	# QuickSort/Find — CntSelf, CntPos (COUNT: элемент в отрезке посчитан; посчитанное значение встречается)
	for f in tests/wirth_ads/HeapSpec.obn tests/wirth_ads/QuickSpec.obn; do
		stem="wirth_ads__$(basename "$f" .obn)"
		"$OBV" verify "$f" --no-kernel-cp >"$T/lean/$stem.json" 2>/dev/null
		lcmds+=("Obv_devGolden.Match json lean:$stem $G/lean/$stem.json $T/lean/$stem.json")
	done
	"$OBV" run "${lcmds[@]}" >"$T/lean-match.log" 2>&1
	grep -c '^ok ' "$T/lean-match.log" | sed 's/$/ match/'
	if grep '^DIFF ' "$T/lean-match.log"; then fail=1; fi
	[ "$(grep -c '^ok \|^DIFF ' "$T/lean-match.log")" -eq "${#lcmds[@]}" ] || bad "lean: Obv_devGolden.Match results"
	# агент предлагает тактики (лемма без клаузы lean:), кэш лемм их сохраняет; второй запуск — из кэша, без агента
	sed '/^    Formal.Lean("/d; s/^\(    Formal.Ensures(.*)\);$/\1/' examples/lean/count_lemma.obn >"$T/agent.obn"
	tac="$(sed -n 's/^    Formal.Lean("\(.*\)")$/\1/p' examples/lean/count_lemma.obn)"
	printf '%s' "$tac" >"$T/tac.txt"
	cat >"$T/agent.sh" <<AGENT
#!/bin/sh
cat >/dev/null
printf '{"lean": "%s"}\n' "\$(cat '$T/tac.txt')"
AGENT
	chmod +x "$T/agent.sh"
	"$OBV" verify "$T/agent.obn" --reasons --no-kernel-cp --agent-cmd "$T/agent.sh" --lean-cache "$T/lean-cache.json" >"$T/agent1.json" 2>/dev/null
	grep -q '"reason": "lean: agent"' "$T/agent1.json" || bad "lean: agent proposal not accepted"
	grep -q '"versions"' "$T/lean-cache.json" 2>/dev/null && grep -q '"lean": "Lean' "$T/lean-cache.json" || bad "lean: cache without Lean version"
	"$OBV" verify "$T/agent.obn" --reasons --no-kernel-cp --lean-cache "$T/lean-cache.json" >"$T/agent2.json" 2>/dev/null; rc=$?
	grep -q '"reason": "lean: lemma cache"' "$T/agent2.json" && [ $rc -eq 0 ] || bad "lean: cached lemma not reused (rc $rc)"
	echo "agent + cache: ok"
else
	echo "SKIP lean: lean is not installed (elan: ~/.elan/bin/lean)"
fi

# --- леммы ядром CP без доверия к Lean (TASK.md 14.4): ObvLemmaKernel + ObvLemmaProve ----------
section "lemma kernel-cp"
# корпус лемм без Lean (OBV_LEAN=none): вердикты и "prover": "kernel-cp" — эталоны tests/golden/lemma_cp
mkdir -p "$T/lemma_cp"; kcmds=(); kcp=0; klem=0
for f in examples/lean/*.obn tests/wirth_ads/SearchSpec.obn examples/formal/FormalPure.obn examples/formal/SortPerm.cp tests/formal_lemma/AdjFrom.obn; do
	stem="$(basename "$f")"; stem="${stem%.*}"
	OBV_LEAN=none "$OBV" verify "$f" >"$T/lemma_cp/$stem.json" 2>/dev/null
	kcmds+=("Obv_devGolden.Match json lemma_cp:$stem $G/lemma_cp/$stem.json $T/lemma_cp/$stem.json")
	kcp=$((kcp + $(grep -c '"prover": "kernel-cp"' "$T/lemma_cp/$stem.json")))
	klem=$((klem + $(grep -c '"label": "lemma"' "$T/lemma_cp/$stem.json")))
done
"$OBV" run "${kcmds[@]}" >"$T/lemma-cp-match.log" 2>&1
grep -c '^ok ' "$T/lemma-cp-match.log" | sed 's/$/ match/'
if grep '^DIFF ' "$T/lemma-cp-match.log"; then fail=1; fi
[ "$(grep -c '^ok \|^DIFF ' "$T/lemma-cp-match.log")" -eq "${#kcmds[@]}" ] || bad "lemma kernel-cp: Obv_devGolden.Match results"
echo "kernel-cp: $kcp of $klem corpus lemma obligations"
[ "$kcp" -ge 8 ] || bad "lemma kernel-cp: only $kcp lemmas closed by the CP kernel (expected >= 8)"
# обобщение (TASK.md open task 9): CountUpd — индукция с леммой о хвосте (Cut, Weaken в ObvLemmaKernel); NextS — развёртка второго уровня
grep -q '"prover": "kernel-cp"' "$T/lemma_cp/SortPerm.json" || bad "lemma kernel-cp: CountUpd (generalization) not closed by the CP kernel"
OBV_LEAN=none "$OBV" verify examples/formal/SortPerm.cp --reasons 2>/dev/null | grep -q '"reason": "kernel-cp: induction on the measure of sf_Count with generalization"' \
	|| bad "lemma kernel-cp: CountUpd reason"
# общие экземпляры лемм с несколькими параметрами (10.10): AdjFrom(a, lo) — постусловие Tail
grep -B3 '"label": "postcondition #1"' "$T/lemma_cp/AdjFrom.json" | grep -q '"status": "proved"' || bad "lemma instances: AdjFrom postcondition of Tail"
# ложная лемма не доказывается ядром CP (контрпример Z3 — FAIL); без ядра CP и Lean — не PROVED
grep -q '"prover": "kernel-cp"' "$T/lemma_cp/count_lemma_bad.json" && bad "lemma kernel-cp: false lemma proved"
OBV_LEAN=none "$OBV" verify examples/lean/count_lemma.obn --reasons >"$T/kcp-reasons.json" 2>/dev/null; rc=$?
[ $rc -eq 0 ] && grep -q '"reason": "kernel-cp: induction on the measure of sf_CountR"' "$T/kcp-reasons.json" \
	|| bad "lemma kernel-cp: count_lemma without Lean (rc $rc)"

# --- конец FOR (TASK.md 10.9): o7 (отчёт 9.8, ORP) вычисляет его на каждой итерации, CP (отчёт 9.8, DevCPP) — один раз;
# модель — один раз, поэтому в o7 тело не должно менять конец (иначе отказ); в CP изменение допустимо
section "for bound"
mkdir -p "$T/for_bound"
for stem in ModifyBound ModifyBoundElem StableBound; do
	{ "$OBV" verify "tests/for_bound/$stem.obn" 2>&1 | grep -E 'error:|"status"|"exit"'; echo "rc=${PIPESTATUS[0]}"; } >"$T/for_bound/$stem.txt"
	"$OBV" verify "tests/for_bound/$stem.obn" --safety 2>&1 | grep -E 'error:|^Total' >>"$T/for_bound/$stem.txt"
	cmp -s "$G/for_bound/$stem.txt" "$T/for_bound/$stem.txt" && echo "ok $stem" || { diff "$G/for_bound/$stem.txt" "$T/for_bound/$stem.txt"; bad "for bound: $stem"; }
done
"$OBV" verify tests/for_bound/ModifyBoundCp.cp --safety --keep-going 2>&1 | grep -E 'error:|^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^Total' >"$T/for_bound/ModifyBoundCp.txt"
cmp -s "$G/for_bound/ModifyBoundCp.txt" "$T/for_bound/ModifyBoundCp.txt" && echo "ok ModifyBoundCp" || { diff "$G/for_bound/ModifyBoundCp.txt" "$T/for_bound/ModifyBoundCp.txt"; bad "for bound: ModifyBoundCp"; }

# --- контракт oberonc Files.ReadAsciiStr (TASK.md открытая задача 21): заглушка corpus_layer/stubs/oberonc/Files.def
section "corpus files"
mkdir -p "$T/corpus_files"
"$OBV" verify tests/corpus_files/ReadStr.obn --safety --keep-going --no-confirm --stubs corpus_layer/stubs/oberonc 2>&1 \
	| grep -E 'error:|^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^Total' >"$T/corpus_files/ReadStr.txt"
cmp -s "$G/corpus_files/ReadStr.txt" "$T/corpus_files/ReadStr.txt" && echo "ok ReadStr" \
	|| { diff "$G/corpus_files/ReadStr.txt" "$T/corpus_files/ReadStr.txt"; bad "corpus files: ReadStr"; }

# --- аксиомы COUNT (Smt.CountPreamble) доказаны в Lean: lean/CountAxioms.lean -------
section "count axioms"
"$OBV" verify tests/wirth_ads/PermSpec.obn --smt 2>/dev/null \
	| grep -E '^\((declare-fun cnt_arr |assert \(forall \(\(a \(Array Int Int\)\).*cnt_arr)' \
	| sed -E 's/ :qid ax\.cnt_arr\/[0-9]+\)/)/' | LC_ALL=C sort -u >"$T/count_preamble.smt2"	# :qid (TASK.md 13.7) — только имя
if cmp -s lean/count_preamble.smt2 "$T/count_preamble.smt2"; then echo "preamble: ok"
else diff lean/count_preamble.smt2 "$T/count_preamble.smt2" | head; bad "count axioms: emitted preamble != lean/count_preamble.smt2"; fi
while IFS= read -r line; do
	grep -qxF -- "$line" lean/CountAxioms.lean || bad "count axioms: preamble line not quoted in lean/CountAxioms.lean"
done <lean/count_preamble.smt2
if [ -n "$LEANBIN" ]; then
	"$LEANBIN" lean/CountAxioms.lean >"$T/count-lean.log" 2>&1; rc=$?
	if [ $rc -eq 0 ] && ! grep -q 'sorryAx\|error' "$T/count-lean.log" \
		&& [ "$(grep -c "depends on axioms: \[propext, Classical.choice, Quot.sound\]" "$T/count-lean.log")" -eq 2 ]; then
		echo "lean: A1, A2 proved"
	else cat "$T/count-lean.log"; bad "count axioms: lean check (rc $rc)"; fi
else
	echo "SKIP count axioms lean: lean is not installed"
fi

# --- Formal (пилот внутреннего DSL контрактов, docs/discussion/formal-module.md) -------
section "formal"
# сортировка вставками: упорядоченность и перестановка (лемма CountUpd — Lean или ядро CP, открытая задача 9);
# без lean и без ядра CP — ничего не PROVED от леммы (с ядром CP — раздел "lemma kernel-cp")
"$OBV" verify examples/formal/SortPerm.cp --no-lean --no-kernel-cp >"$T/formal-nolean.json" 2>/dev/null; rc=$?
[ $rc -eq 1 ] || bad "formal: SortPerm --no-lean exit $rc != 1"
grep -q '"prover"' "$T/formal-nolean.json" && bad "formal: --no-lean reports a Lean verdict"
if [ -n "$LEANBIN" ]; then
	mkdir -p "$T/formal"; fcmds=()
	for stem in SortPerm SortPermBad; do
		"$OBV" verify "examples/formal/$stem.cp" >"$T/formal/$stem.json" 2>/dev/null; echo "$?" >"$T/formal/$stem.rc"
		fcmds+=("Obv_devGolden.Match json formal:$stem $G/formal/$stem.json $T/formal/$stem.json")
	done
	[ "$(cat "$T/formal/SortPerm.rc")" = 0 ] || bad "formal: SortPerm not fully proved"
	[ "$(cat "$T/formal/SortPermBad.rc")" = 1 ] || bad "formal: SortPermBad passes"
	"$OBV" run "${fcmds[@]}" >"$T/formal-match.log" 2>&1
	grep -c '^ok ' "$T/formal-match.log" | sed 's/$/ match/'
	if grep '^DIFF ' "$T/formal-match.log"; then fail=1; fi
	[ "$(grep -c '^ok \|^DIFF ' "$T/formal-match.log")" -eq "${#fcmds[@]}" ] || bad "formal: Obv_devGolden.Match results"
else
	echo "SKIP formal verdicts: lean is not installed"
fi
# контракты Formal через границу модуля (TASK.md п. 12): stubgen переводит блоки IF Formal.check модуля FormalLib в
# аннотации заглушки вместе с функциями Formal.Pure (InRange, рекурсивная Sum) под именами FormalLib_*; контракт о
# закрытом состоянии (Bump) не переносится; FormalUse доказан по заглушке, FormalUseBad — FAIL в точках вызова
FSR=examples/formal/srcroot
rm -rf "$T/formal-srcstubs"; mkdir -p "$T/formal-srcstubs"
"$OBV" stubgen "$FSR" "$T/formal-srcstubs" FormalLib 2>"$T/formal-stubgen.err"
cmp -s "$G/formal/srcroot/FormalLib.def" "$T/formal-srcstubs/FormalLib.def" || bad "formal: stubgen with Formal contracts ($FSR/FormalLib.cp) differs"
for stem in FormalLib FormalUse FormalUseBad; do
	"$OBV" verify "$FSR/$stem.cp" --src-root "$FSR" >"$T/formal-$stem.src.json" 2>/dev/null; echo "$?" >>"$T/formal-$stem.src.json"
	cmp -s "$G/formal/srcroot/$stem.json" "$T/formal-$stem.src.json" || bad "formal: verify --src-root $FSR/$stem.cp differs"
done
grep -q '"label": "precondition #1 of L.Get"' "$T/formal-FormalUseBad.src.json" || bad "formal: --src-root: violated Formal.Requires of FormalLib.Get not FAIL"
# контракты процедурных типов и методов (formal-module.md, раздел 11): процедура-контракт X_Contract (Formal.Contract).
# FormalSortCmp: сортировка с процедурой сравнения типа Greater; stubgen переносит контракт типа в заглушку;
# FormalSortCmpUse: Gt уточняет контракт типа, Lt и Raw — FAIL в точке передачи. Shapes: Shape.Area (ABSTRACT) —
# Square уточняет спецификацию, Rect — FAIL; Shape.Sides (EXTENSIBLE) — собственный контракт как спецификация
"$OBV" stubgen "$FSR" "$T/formal-srcstubs" FormalSortCmp 2>>"$T/formal-stubgen.err"
cmp -s "$G/formal/srcroot/FormalSortCmp.def" "$T/formal-srcstubs/FormalSortCmp.def" || bad "formal: stubgen of procedure-type contract ($FSR/FormalSortCmp.cp) differs"
for stem in FormalSortCmp FormalSortCmpUse; do
	"$OBV" verify "$FSR/$stem.cp" --src-root "$FSR" >"$T/formal-$stem.src.json" 2>/dev/null; echo "$?" >>"$T/formal-$stem.src.json"
	cmp -s "$G/formal/srcroot/$stem.json" "$T/formal-$stem.src.json" || bad "formal: verify --src-root $FSR/$stem.cp differs"
done
"$OBV" verify examples/formal/Shapes.cp >"$T/formal-Shapes.json" 2>/dev/null; echo "$?" >>"$T/formal-Shapes.json"
cmp -s "$G/formal/Shapes.json" "$T/formal-Shapes.json" || bad "formal: verify examples/formal/Shapes.cp differs"
fstatus() { grep -B4 "\"label\": \"$2\"" "$1" | grep -o '"status": "[a-z]*"' | head -1; }
[ "$(fstatus "$T/formal-FormalSortCmp.src.json" "postcondition #1")" = '"status": "proved"' ] || bad "formal: FormalSortCmp.Sort not proved"
[ "$(tail -1 "$T/formal-FormalSortCmp.src.json")" = 0 ] || bad "formal: FormalSortCmp not fully proved"
for f in Lt Raw; do
	[ "$(fstatus "$T/formal-FormalSortCmpUse.src.json" "postcondition #1 of FormalSortCmp.Greater follows from the contract of $f")" = '"status": "failed"' ] \
		|| bad "formal: passing $f as FormalSortCmp.Greater not FAIL"
done
[ "$(fstatus "$T/formal-FormalSortCmpUse.src.json" "postcondition #1 of FormalSortCmp.Greater follows from the contract of Gt")" = '"status": "proved"' ] \
	|| bad "formal: passing Gt as FormalSortCmp.Greater not PROVED"
[ "$(fstatus "$T/formal-Shapes.json" "postcondition #1 of Shape_Area_Contract follows from the contract of Rect_Area")" = '"status": "failed"' ] \
	|| bad "formal: Shapes: Rect.Area violating Shape.Area not FAIL"
[ "$(fstatus "$T/formal-Shapes.json" "postcondition #1 of Shape_Area_Contract follows from the contract of Square_Area")" = '"status": "proved"' ] \
	|| bad "formal: Shapes: Square.Area not PROVED"
# компилятор BlackBox принимает модули; IF Formal.check при check = FALSE кода не даёт; check = TRUE — без трапа
"$ROOT/scripts/formal_compile.sh" >"$T/formal-compile.log" 2>&1 || { cat "$T/formal-compile.log"; bad "formal: scripts/formal_compile.sh"; }
grep -E 'same code size|contracts checked' "$T/formal-compile.log" | sed 's/^ *//'

# --- Formal в o7 (TASK.md 15) ------------------------------------------------------
section "formal-o7"
# модуль examples/formal/Formal.obn (Oberon-07): те же блоки IF Formal.check, что в CP, в .obn — общий ObvFormal;
# политика модуля (ModuleInv, Range, DefaultModifies), Modifies, NoCallback, Pure, Lemma, AnyInt, ResultInt, Linear
mkdir -p "$T/formal-o7"
for stem in FormalPolicy FormalPure; do
	"$OBV" verify "examples/formal/$stem.obn" --no-lean >"$T/formal-o7/$stem.json" 2>/dev/null; echo "$?" >>"$T/formal-o7/$stem.json"
	cmp -s "$G/formal/o7/$stem.json" "$T/formal-o7/$stem.json" || bad "formal-o7: verify examples/formal/$stem.obn differs"
done
grep -q '"label": "modifies clause covers n"' "$T/formal-o7/FormalPolicy.json" || bad "formal-o7: Formal.Modifies(\"\") of Lin not checked"
grep -B4 '"label": "ownership: a linear reference is stored outside an owner' "$T/formal-o7/FormalPure.json" | grep -q '"proc": "Take"' \
	|| bad "formal-o7: Formal.Linear: store of a linear reference in a global not FAIL"
echo "$(grep -c '"status": "proved"' "$T/formal-o7/FormalPolicy.json") + $(grep -c '"status": "proved"' "$T/formal-o7/FormalPure.json") proved, $(cat "$T"/formal-o7/*.json | grep -c '"status": "failed"') failed (expected)"

# --- миграция (*@ *) -> Formal (TASK.md 17) -------------------------------------------
section "migrate-formal"
# bin/obv migrate-formal (ObvMigrate): входы tests/migrate/*.obn (контракты в (*@ *): module invariant, old, result,
# nocallback, FORALL -> Formal.AnyInt, цикл, FOR, modifies; Spec.obn — function/definition/measure -> Formal.Pure,
# ITE -> IteInt, lemma -> Formal.Lemma, EXISTS и FORALL в отрицательной позиции -> ExistsInt/AllInt) -> эталоны
# tests/golden/migrate; вердикты до и после совпадают (scripts/migrate_formal.sh, OBNC собирает переведённые);
# непереводимый tests/instrument/array_eq.obn (old массива/записи) — код 3
rm -rf "$T/migrate"; "$OBV" migrate-formal -o "$T/migrate" tests/migrate/*.obn >"$T/migrate.log" 2>&1 || bad "migrate-formal: tests/migrate (rc $?)"
for f in tests/migrate/*.obn; do
	cmp -s "$G/migrate/$(basename "$f")" "$T/migrate/$(basename "$f")" || bad "migrate-formal: $f differs from $G/migrate"
done
"$OBV" migrate-formal -o "$T/migrate-arr" tests/instrument/array_eq.obn >"$T/migrate-arr.log" 2>&1; rc=$?
[ $rc -eq 3 ] && grep -q 'old(e) of an expression' "$T/migrate-arr.log" || bad "migrate-formal: tests/instrument/array_eq.obn not refused (rc $rc)"
"$ROOT/scripts/migrate_formal.sh" tests/migrate/*.obn >"$T/migrate-check.log" 2>&1 || { cat "$T/migrate-check.log"; bad "migrate-formal: verdicts before/after differ"; }
echo "$(grep -c '^SAME' "$T/migrate-check.log") same verdicts"
# этап 3: (*@ *) в исходнике .obn/.cp — ошибка (код 2) у verify и check; --internal-format — входы тестов внутреннего формата
"$OBV" verify tests/migrate/Counter.obn >/dev/null 2>"$T/srcerr.log"; rc=$?
[ $rc -eq 2 ] && grep -q '^tests/migrate/Counter.obn:[0-9]*:[0-9]*: error: .*(\*@ \.\.\. \*) in a source file.*migrate-formal' "$T/srcerr.log" \
	|| { cat "$T/srcerr.log"; bad "migrate-formal: no error for (*@ *) in tests/migrate/Counter.obn (verify, rc $rc)"; }
"$OBV" check tests/migrate/Counter.obn >"$T/srcerr2.log" 2>&1; rc=$?
[ $rc -eq 2 ] && grep -q 'error: .*in a source file' "$T/srcerr2.log" || bad "migrate-formal: no error for (*@ *) in tests/migrate/Counter.obn (check, rc $rc)"
"$OBV" verify tests/migrate/Counter.obn --internal-format >/dev/null 2>&1; [ $? -ne 2 ] || bad "migrate-formal: --internal-format does not accept (*@ *)"
"$OBV" verify examples/loop.obn 2>&1 >/dev/null | grep -q 'error:' && bad "migrate-formal: error for a module without (*@ *)"
# ни один исходник .obn/.cp вне входов тестов внутреннего формата не содержит (*@
left="$(grep -rl --include='*.obn' --include='*.cp' '(\*@' examples tests | grep -v '^tests/\(parse_bad\|sema_bad\|migrate\)/\|^tests/instrument/\(array_eq\|bad_old_type\|old_result\|open_array\|record_old\)\.obn$' || true)"
[ -z "$left" ] || bad "migrate-formal: (*@ in sources: $left"

# --- рамки (modifies, Formal.Modifies) -------------------------------------------
section "frames"
# заглушка с modifies: вызов хавочит только заявленное (FrUse — рукописная заглушка; FrSrc — stubgen переносит
# (*@ modifies *) из исходника, клиент FrSrcUse через --src-root); без рамки — как раньше
"$OBV" verify tests/frames/FrUse.cp --dialect=cp --stubs tests/frames/stubs >"$T/frames-FrUse.json" 2>/dev/null; echo "$?" >>"$T/frames-FrUse.json"
cmp -s "$G/frames/FrUse.json" "$T/frames-FrUse.json" || bad "frames: verify tests/frames/FrUse.cp with stub frames differs"
rm -rf "$T/frames-stubs"; mkdir -p "$T/frames-stubs"
"$OBV" stubgen tests/frames/src "$T/frames-stubs" FrSrc 2>"$T/frames-stubgen.err"
cmp -s "$G/frames/FrSrc.def" "$T/frames-stubs/FrSrc.def" || bad "frames: stubgen does not carry modifies (tests/frames/src/FrSrc.cp)"
"$OBV" verify tests/frames/src/FrSrcUse.cp --src-root tests/frames/src >"$T/frames-FrSrcUse.json" 2>/dev/null; echo "$?" >>"$T/frames-FrSrcUse.json"
cmp -s "$G/frames/FrSrcUse.json" "$T/frames-FrSrcUse.json" || bad "frames: verify --src-root tests/frames/src/FrSrcUse.cp differs"
echo "done"

# --- рамка по умолчанию: Formal.DefaultModifies в политике модуля (formal-module.md раздел 12) ---------
section "spec-frames"
# Modifies в спецификации метода (TASK.md 18): вызов по спецификации хавочит только её рамку, переопределения — против неё
for stem in SpecFrame SpecFrameBad; do
	"$OBV" verify "tests/frames/spec/$stem.cp" --safety --keep-going 2>&1 \
		| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/sf-$stem.txt"
	cmp -s "$G/frames/$stem.safety.txt" "$T/sf-$stem.txt" || bad "spec-frames: verify tests/frames/spec/$stem.cp --safety differs"
done

section "var-alias"
# VAR-VAR алиасинг обязательством вместо отказа (TASK.md 18)
"$OBV" verify tests/frames/alias/VarAlias.cp --safety --keep-going 2>&1 \
	| grep -E '^  [A-Za-z]|^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total' >"$T/va.txt"
cmp -s "$G/frames/VarAlias.safety.txt" "$T/va.txt" || bad "var-alias: verify tests/frames/alias/VarAlias.cp --safety differs"

section "default-modifies"
for stem in DmLib DmLibBad; do
	"$OBV" verify "tests/frames/defmod/$stem.cp" >"$T/dm-$stem.json" 2>/dev/null; echo "$?" >>"$T/dm-$stem.json"
	cmp -s "$G/frames/$stem.json" "$T/dm-$stem.json" || bad "default-modifies: verify $stem.cp differs"
done
[ "$(tail -n1 "$T/dm-DmLib.json")" = 0 ] || bad "default-modifies: DmLib not proved"
grep -A4 '"proc": "Other"' "$T/dm-DmLibBad.json" | grep -q '"status": "failed"' || bad "default-modifies: DmLibBad.Other not FAIL"
grep -q '"label": "modifies clause covers other"' "$T/dm-DmLibBad.json" || bad "default-modifies: DmLibBad: no 'modifies clause covers other'"
[ "$(grep -c '"status": "failed"' "$T/dm-DmLibBad.json")" = 1 ] || bad "default-modifies: DmLibBad: FAIL count != 1"
rm -rf "$T/dm-stubs"; mkdir -p "$T/dm-stubs"
"$OBV" stubgen tests/frames/defmod "$T/dm-stubs" DmLib DmLibBad 2>/dev/null
for d in DmLib DmLibBad; do cmp -s "$G/frames/$d.def" "$T/dm-stubs/$d.def" || bad "default-modifies: stubgen $d.def differs"; done
"$OBV" verify tests/frames/defmod/DmUse.cp --stubs "$T/dm-stubs" >"$T/dm-DmUse.json" 2>/dev/null; echo "$?" >>"$T/dm-DmUse.json"
cmp -s "$G/frames/DmUse.json" "$T/dm-DmUse.json" || bad "default-modifies: verify DmUse.cp --stubs differs"
[ "$(tail -n1 "$T/dm-DmUse.json")" = 0 ] || bad "default-modifies: DmUse not proved"
mkdir -p "$T/dm-noframe"; grep -v modifies "$T/dm-stubs/DmLib.def" >"$T/dm-noframe/DmLib.def"
"$OBV" verify tests/frames/defmod/DmUse.cp --stubs "$T/dm-noframe" >/dev/null 2>&1 && bad "default-modifies: DmUse proved without the default frame"
"$OBV" verify tests/frames/defmod/DmPolicyBad.cp >/dev/null 2>"$T/dm-PolicyBad.err"; rc=$?
[ $rc -eq 2 ] || bad "default-modifies: DefaultModifies outside the policy: rc $rc != 2"
grep -q "Formal.DefaultModifies are allowed only in the first IF Formal.check block" "$T/dm-PolicyBad.err" || bad "default-modifies: DefaultModifies outside the policy not rejected"
echo "done"

# --- инварианты записей: pack/unpack (TASK.md 13.5, formal-module.md раздел 13) -----------
section "pack/unpack"
for stem in PackRec PackRecBad; do
	"$OBV" verify "examples/formal/$stem.cp" >"$T/pack-$stem.json" 2>/dev/null; echo "$?" >>"$T/pack-$stem.json"
	cmp -s "$G/formal_pack/$stem.json" "$T/pack-$stem.json" || bad "pack: verify examples/formal/$stem.cp differs"
done
[ "$(tail -1 "$T/pack-PackRec.json")" = 0 ] || bad "pack: PackRec not fully proved"
[ "$(grep -c '"status": "failed"' "$T/pack-PackRecBad.json")" -ge 5 ] || bad "pack: PackRecBad: fewer than 5 FAIL"
for f in NoPack NoUnpack Nested NotInv; do
	"$OBV" verify "tests/formal_pack/$f.cp" >"$T/pack-$f.json" 2>/dev/null; echo "$?" >>"$T/pack-$f.json"
	cmp -s "$G/formal_pack/$f.json" "$T/pack-$f.json" || bad "pack: verify tests/formal_pack/$f.cp differs"
	[ "$(tail -1 "$T/pack-$f.json")" = 1 ] || bad "pack: window violation in tests/formal_pack/$f.cp not FAIL"
done
for f in InvGlobal InvDeref InvHeap; do
	"$OBV" verify "tests/formal_pack/$f.cp" >/dev/null 2>"$T/pack-$f.err"; rc=$?
	[ $rc -eq 2 ] || bad "pack: inadmissible invariant tests/formal_pack/$f.cp: rc $rc != 2"
	grep -q "a record invariant may read only its own record" "$T/pack-$f.err" || bad "pack: tests/formal_pack/$f.cp: no admissibility error"
done
echo "done"

# --- инварианты объектов в куче: pack/unpack (TASK.md 16, formal-module.md 13.1) ---------------------
section "object pack/unpack"
for stem in ObjPack ObjPackBad; do
	"$OBV" verify "tests/formal_objpack/$stem.cp" >"$T/opk-$stem.json" 2>/dev/null; echo "$?" >>"$T/opk-$stem.json"
	cmp -s "$G/formal_objpack/$stem.json" "$T/opk-$stem.json" || bad "object pack: verify tests/formal_objpack/$stem.cp differs"
done
[ "$(tail -1 "$T/opk-ObjPack.json")" = 0 ] || bad "object pack: ObjPack not fully proved"
[ "$(grep -c '"status": "failed"' "$T/opk-ObjPackBad.json")" -ge 8 ] || bad "object pack: ObjPackBad: fewer than 8 FAIL"
grep -q 'field lo is written only in an unpacked object' "$T/opk-ObjPackBad.json" || bad "object pack: write to a packed object not FAIL"
grep -q 'packed object invariant of Node (Formal.Pack(n^))' "$T/opk-ObjPackBad.json" || bad "object pack: Pack with a broken invariant not FAIL"
for f in InvOther InvNeg; do
	"$OBV" verify "tests/formal_objpack/$f.cp" >/dev/null 2>"$T/opk-$f.err"; rc=$?
	[ $rc -eq 2 ] || bad "object pack: inadmissible invariant tests/formal_objpack/$f.cp: rc $rc != 2"
	grep -q "packed object invariant of Node:" "$T/opk-$f.err" || bad "object pack: tests/formal_objpack/$f.cp: no admissibility error"
done
echo "done"

# --- завершаемость взаимной рекурсии процедур (TASK.md 13.9, formal-module.md раздел 14) ---------
section "recursion"
for f in examples/formal/MutualRec examples/formal/MutualRecBad tests/formal_rec/OneSided tests/formal_rec/Arity tests/formal_rec/NoMeasure; do
	stem="$(basename "$f")"
	"$OBV" verify "$f.cp" >"$T/rec-$stem.json" 2>/dev/null; echo "$?" >>"$T/rec-$stem.json"
	cmp -s "$G/formal_rec/$stem.json" "$T/rec-$stem.json" || bad "recursion: verify $f.cp differs"
done
"$OBV" verify tests/formal_rec/even_odd.obn >"$T/rec-even_odd.json" 2>/dev/null; echo "$?" >>"$T/rec-even_odd.json"
cmp -s "$G/formal_rec/even_odd.json" "$T/rec-even_odd.json" || bad "recursion: verify tests/formal_rec/even_odd.obn differs"
for stem in MutualRec NoMeasure even_odd; do [ "$(tail -1 "$T/rec-$stem.json")" = 0 ] || bad "recursion: $stem not fully proved"; done
for stem in MutualRecBad OneSided Arity; do [ "$(tail -1 "$T/rec-$stem.json")" = 1 ] || bad "recursion: $stem not FAIL"; done
[ "$(grep -c '"status": "failed"' "$T/rec-MutualRecBad.json")" -ge 3 ] || bad "recursion: MutualRecBad: fewer than 3 FAIL"
"$OBV" verify tests/formal_rec/NoMeasure.cp --safety >"$T/rec-safety.txt" 2>&1
[ "$(grep -c 'UNKNOWN .*recursion termination$' "$T/rec-safety.txt")" = 2 ] || bad "recursion: NoMeasure --safety: recursion is not UNKNOWN"
grep -q ' PASS .*recursion\| PROVED .*recursion' "$T/rec-safety.txt" && bad "recursion: NoMeasure --safety: recursion PROVED"
# взаимная рекурсия функций спецификаций Formal.Pure с мерами (открытая задача 4): цикл — одна define-funs-rec, у каждого
# вызова цикла мера вызываемой на аргументах меньше меры вызывающей; мера не у всех функций цикла — отказ (код 2)
for stem in PureMutual PureMutualBad; do
	"$OBV" verify "tests/formal_rec/$stem.cp" >"$T/rec-$stem.json" 2>/dev/null; echo "$?" >>"$T/rec-$stem.json"
	cmp -s "$G/formal_rec/$stem.json" "$T/rec-$stem.json" || bad "recursion: verify tests/formal_rec/$stem.cp differs"
done
[ "$(tail -1 "$T/rec-PureMutual.json")" = 0 ] || bad "recursion: mutual Formal.Pure not fully proved"
[ "$(grep -c '"status": "failed"' "$T/rec-PureMutualBad.json")" = 2 ] || bad "recursion: PureMutualBad: not 2 FAIL"
grep -B4 '"label": "postcondition #2"' "$T/rec-PureMutualBad.json" | grep -q '"status": "unknown"' || bad "recursion: PureMutualBad: postcondition over an unchecked definition not UNKNOWN"
"$OBV" verify tests/formal_rec/PureMutual.cp --smt 2>/dev/null | grep -q '^(define-funs-rec ((sf_Odd' || bad "recursion: mutual Formal.Pure: no define-funs-rec"
"$OBV" verify tests/formal_rec/PureMutualHalf.cp >/dev/null 2>"$T/rec-pure.err"; rc=$?
[ $rc -eq 2 ] || bad "recursion: mutual Formal.Pure with one measure: rc $rc != 2"
grep -q "recursive specification function 'Even' is not supported (recursion needs 'measure:' on every function of its cycle)" "$T/rec-pure.err" || bad "recursion: mutual Formal.Pure with one measure not rejected"
# через заглушку: stubgen переносит цикл с мерами, клиент доказан по нему
RX=tests/formal_rec/xmod
rm -rf "$T/rec-stubs"; mkdir -p "$T/rec-stubs"
"$OBV" stubgen "$RX" "$T/rec-stubs" RecLib 2>/dev/null
cmp -s "$G/formal_rec/RecLib.def" "$T/rec-stubs/RecLib.def" || bad "recursion: stubgen of mutual Formal.Pure ($RX/RecLib.cp) differs"
for stem in RecLib RecUse; do
	"$OBV" verify "$RX/$stem.cp" --src-root "$RX" >/dev/null 2>&1 || bad "recursion: $RX/$stem.cp not proved"
done
# --safety с рекурсивными функциями спецификаций (открытая задача 6): меры — отчёты функций, обязательства над ними
"$OBV" verify tests/formal_rec/PureMutual.cp --safety --show-proved >"$T/rec-safety-pure.txt" 2>&1; rc=$?
[ $rc -eq 0 ] || bad "recursion: PureMutual --safety rc $rc != 0"
[ "$(grep -c 'PASS .*definition measure' "$T/rec-safety-pure.txt")" = 4 ] || bad "recursion: PureMutual --safety: measures not PROVED"
"$OBV" verify tests/formal_rec/PureMutualBad.cp --safety >"$T/rec-safety-bad.txt" 2>&1; rc=$?
[ $rc -eq 1 ] || bad "recursion: PureMutualBad --safety rc $rc != 1"
grep -q 'FAIL .*definition measure decreases' "$T/rec-safety-bad.txt" || bad "recursion: PureMutualBad --safety: measure not FAIL"
"$OBV" verify "$RX/RecUse.cp" --src-root "$RX" --safety >/dev/null 2>&1 || bad "recursion: $RX/RecUse.cp --safety not proved"
"$OBV" verify examples/formal/srcroot/FormalLib.cp --safety >"$T/rec-safety-lib.txt" 2>&1
grep -q '^unsupported' "$T/rec-safety-lib.txt" && bad "recursion: FormalLib --safety (recursive Sum) unsupported"
echo "done"

# --- владение в духе Rust (TASK.md 13.10, formal-module.md раздел 15) ------------------------------------
section "ownership"
for f in examples/formal/Bag examples/formal/BagBad tests/formal_own/Loops tests/formal_own/Take; do
	stem="$(basename "$f")"
	"$OBV" verify "$f.cp" >"$T/own-$stem.json" 2>/dev/null; echo "$?" >>"$T/own-$stem.json"
	cmp -s "$G/formal_own/$stem.json" "$T/own-$stem.json" || bad "ownership: verify $f.cp differs"
done
[ "$(tail -1 "$T/own-Bag.json")" = 0 ] || bad "ownership: Bag not fully proved"
[ "$(tail -1 "$T/own-BagBad.json")" = 1 ] || bad "ownership: BagBad passes"
for p in UseAfterGive DoubleGive AliasGive Keep Dup MaybeGive Steal; do
	grep -A4 "\"proc\": \"$p\"" "$T/own-BagBad.json" | grep -q '"status": "failed"' || bad "ownership: BagBad.$p not FAIL"
done
[ "$(grep -c '"label": "ownership:' "$T/own-BagBad.json")" -ge 7 ] || bad "ownership: BagBad: fewer than 7 ownership obligations"
grep -q '"label": "ownership: ' "$T/own-Bag.json" && grep -B4 '"label": "ownership: ' "$T/own-Bag.json" | grep -q '"status": "failed"' && bad "ownership: Bag has a failed ownership obligation"
for f in PolicyBad PolicyPlace; do
	"$OBV" verify "tests/formal_own/$f.cp" >/dev/null 2>"$T/own-$f.err"; rc=$?
	[ $rc -eq 2 ] || bad "ownership: module policy error tests/formal_own/$f.cp: rc $rc != 2"
done
grep -q "is not a pointer type" "$T/own-PolicyBad.err" || bad "ownership: Formal.Linear of a record type not rejected"
rm -rf "$T/own-root" "$T/own-stubs"; mkdir -p "$T/own-root" "$T/own-stubs"; cp examples/formal/Bag.cp "$T/own-root/FormalBag.cp"
"$OBV" stubgen "$T/own-root" "$T/own-stubs" FormalBag 2>/dev/null
cmp -s "$G/formal_own/FormalBag.def" "$T/own-stubs/FormalBag.def" || bad "ownership: stubgen does not carry the module policy (FormalBag.def differs)"
# извлечение из контейнера: Good* доказаны, Bad* — FAIL по обязательству ownership:
[ "$(tail -1 "$T/own-Take.json")" = 1 ] || bad "ownership: Take.cp passes"
for p in GoodClear GoodSwap GoodMove GoodBranch; do
	grep -A4 "\"proc\": \"$p\"" "$T/own-Take.json" | grep -q '"status": "failed"' && bad "ownership: Take.$p FAIL"
done
for p in BadNoClear BadTwice BadOther BadCall BadAgain BadBranch BadLoop; do
	grep -A4 "\"proc\": \"$p\"" "$T/own-Take.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ownership:' || bad "ownership: Take.$p not FAIL (ownership)"
done
# клиенты другого модуля по аннотациям (*@ ownership: ... *) в .def (stubgen)
"$OBV" stubgen tests/formal_own/xmod "$T/own-stubs" OwnLib 2>/dev/null
cmp -s "$G/formal_own/OwnLib.def" "$T/own-stubs/OwnLib.def" || bad "ownership: stubgen OwnLib.def differs"
"$OBV" verify tests/formal_own/xmod/OwnLib.cp >/dev/null 2>&1 || bad "ownership: OwnLib not proved"
for c in OwnClient OwnClientBad; do
	"$OBV" verify "tests/formal_own/xmod/$c.cp" --stubs "$T/own-stubs" >"$T/own-$c.json" 2>/dev/null; echo "$?" >>"$T/own-$c.json"
	cmp -s "$G/formal_own/$c.json" "$T/own-$c.json" || bad "ownership: verify $c.cp --stubs differs"
done
[ "$(tail -1 "$T/own-OwnClient.json")" = 0 ] || bad "ownership: OwnClient not proved"
for p in UseAfterPut DoublePut AliasPut Keep PutTwice; do
	grep -A4 "\"proc\": \"$p\"" "$T/own-OwnClientBad.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ownership:' || bad "ownership: OwnClientBad.$p not FAIL (ownership)"
done
[ "$(grep -c '"status": "failed"' "$T/own-OwnClientBad.json")" = 5 ] || bad "ownership: OwnClientBad: FAIL count != 5"
# то же через методы импортного типа (TASK.md 13.10): takes Bag_Put.x #1, приёмник — #0
"$OBV" stubgen tests/formal_own/xmod "$T/own-stubs" OwnMLib 2>/dev/null
cmp -s "$G/formal_own/OwnMLib.def" "$T/own-stubs/OwnMLib.def" || bad "ownership: stubgen OwnMLib.def differs"
"$OBV" verify tests/formal_own/xmod/OwnMLib.cp >/dev/null 2>&1 || bad "ownership: OwnMLib not proved"
for c in OwnMClient OwnMClientBad; do
	"$OBV" verify "tests/formal_own/xmod/$c.cp" --stubs "$T/own-stubs" >"$T/own-$c.json" 2>/dev/null; echo "$?" >>"$T/own-$c.json"
	cmp -s "$G/formal_own/$c.json" "$T/own-$c.json" || bad "ownership: verify $c.cp --stubs differs"
done
[ "$(tail -1 "$T/own-OwnMClient.json")" = 0 ] || bad "ownership: OwnMClient not proved"
for p in UseAfterPut DoublePut ShowAfterPut; do
	grep -A4 "\"proc\": \"$p\"" "$T/own-OwnMClientBad.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ownership:' || bad "ownership: OwnMClientBad.$p not FAIL (ownership)"
done
[ "$(grep -c '"status": "failed"' "$T/own-OwnMClientBad.json")" = 3 ] || bad "ownership: OwnMClientBad: FAIL count != 3"
echo "done"

# --- займы (TASK.md 13.10): исключительный по умолчанию, Formal.Shared — разделяемый (&T); .def borrows/shared;
# модуль без аннотаций ownership: в .def — линейный аргумент забирается
section "borrows"
"$OBV" verify tests/formal_own/Shared.cp >"$T/bor-Shared.json" 2>/dev/null; echo "$?" >>"$T/bor-Shared.json"
cmp -s "$G/formal_own/Shared.json" "$T/bor-Shared.json" || bad "borrows: verify tests/formal_own/Shared.cp differs"
for p in GoodCaller GoodShared GoodAliasSlot Peek Sum Bump Copy; do
	grep -A4 "\"proc\": \"$p\"" "$T/bor-Shared.json" | grep -q '"status": "\(failed\|unknown\)"' && bad "borrows: Shared.$p not proved"
done
for p in BadWrite BadWriteAlias BadKeep BadGive BadReturn BadMut BadEscape BadTwice BadAliasSlot; do
	grep -A4 "\"proc\": \"$p\"" "$T/bor-Shared.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ownership:' || bad "borrows: Shared.$p not FAIL (ownership)"
done
[ "$(grep -c '"status": "failed"' "$T/bor-Shared.json")" = 9 ] || bad "borrows: Shared.cp: FAIL count != 9"
rm -rf "$T/bor-stubs"; mkdir -p "$T/bor-stubs"
"$OBV" stubgen tests/formal_own/xmod "$T/bor-stubs" ShLib ShPlain 2>/dev/null
for d in ShLib ShPlain; do
	cmp -s "$G/formal_own/$d.def" "$T/bor-stubs/$d.def" || bad "borrows: stubgen $d.def differs"
done
"$OBV" verify tests/formal_own/xmod/ShLib.cp >/dev/null 2>&1 || bad "borrows: ShLib not proved"
for c in ShClient ShClientBad; do
	"$OBV" verify "tests/formal_own/xmod/$c.cp" --stubs "$T/bor-stubs" >"$T/bor-$c.json" 2>/dev/null; echo "$?" >>"$T/bor-$c.json"
	cmp -s "$G/formal_own/$c.json" "$T/bor-$c.json" || bad "borrows: verify $c.cp --stubs differs"
done
[ "$(tail -1 "$T/bor-ShClient.json")" = 0 ] || bad "borrows: ShClient not proved"
for p in CopySelf SwapSelf DoubleKeep; do
	grep -A4 "\"proc\": \"$p\"" "$T/bor-ShClientBad.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ownership:' || bad "borrows: ShClientBad.$p not FAIL (ownership)"
done
[ "$(grep -c '"status": "failed"' "$T/bor-ShClientBad.json")" = 3 ] || bad "borrows: ShClientBad: FAIL count != 3"
echo "done"

# --- вызовы методов импортных типов (TASK.md 13.10): L.T_M заглушки, open — по спецификации с полной рамкой
section "own-overrides"
# поведенческая подтипизация переопределений методов своего модуля (открытая задача 5, formal-module.md 11): со своим
# контрактом — против ближайшей спецификации выше (многоуровнево), без своего — наследует контракт базы
for stem in OwnOverride OwnOverrideBad; do
	"$OBV" verify "tests/formal_ovr/$stem.cp" >"$T/ovr-$stem.json" 2>/dev/null; echo "$?" >>"$T/ovr-$stem.json"
	cmp -s "$G/formal_ovr/$stem.json" "$T/ovr-$stem.json" || bad "own-overrides: verify tests/formal_ovr/$stem.cp differs"
done
[ "$(tail -1 "$T/ovr-OwnOverride.json")" = 0 ] || bad "own-overrides: OwnOverride not fully proved"
[ "$(grep -c '"status": "failed"' "$T/ovr-OwnOverrideBad.json")" = 4 ] || bad "own-overrides: OwnOverrideBad: not 4 FAIL"
for l in "precondition #1 of U_Get follows from the contract of T_Get_Contract" "postcondition #1 of U_Get_Contract follows from the contract of V_Get"; do
	grep -B4 "\"label\": \"$l\"" "$T/ovr-OwnOverrideBad.json" | grep -q '"status": "failed"' || bad "own-overrides: $l not FAIL"
done
grep -A4 '"proc": "W_Get"' "$T/ovr-OwnOverrideBad.json" | grep -q '"status": "failed"' || bad "own-overrides: W_Get violating the inherited postcondition not FAIL"
"$OBV" verify tests/formal_ovr/OwnOverrideBad.cp --safety >"$T/ovr-safety.txt" 2>&1
grep -q 'note: W_Get: contract inherited from T_Get_Contract' "$T/ovr-safety.txt" || bad "own-overrides: no inheritance note"
[ "$(grep -c 'FAIL .*does not refine the contract' "$T/ovr-safety.txt")" = 2 ] || bad "own-overrides: --safety: not 2 refinement FAIL"

section "lemma-stubs"
# леммы в заглушках (открытая задача 6): stubgen переносит экспортные Formal.Lemma (lemma: TriLib_*) с функциями Pure;
# клиент предполагает их (своих отчётов нет) и зовёт экземпляр L.P(args) в IF Formal.check; не лемма — ошибка Formal
LX=tests/formal_lemma/xmod
rm -rf "$T/lem-stubs"; mkdir -p "$T/lem-stubs"
"$OBV" stubgen "$LX" "$T/lem-stubs" TriLib 2>/dev/null
cmp -s "$G/formal_lemma/TriLib.def" "$T/lem-stubs/TriLib.def" || bad "lemma-stubs: stubgen of Formal.Lemma ($LX/TriLib.cp) differs"
grep -q 'Hidden' "$T/lem-stubs/TriLib.def" && bad "lemma-stubs: non-exported lemma carried"
for stem in TriLib TriUse TriUseBad; do
	"$OBV" verify "$LX/$stem.cp" --src-root "$LX" >"$T/lem-$stem.json" 2>/dev/null; echo "$?" >>"$T/lem-$stem.json"
	cmp -s "$G/formal_lemma/$stem.json" "$T/lem-$stem.json" || bad "lemma-stubs: verify --src-root $LX/$stem.cp differs"
done
[ "$(tail -1 "$T/lem-TriUse.json")" = 0 ] || bad "lemma-stubs: TriUse not fully proved"
grep -q '"label": "lemma"' "$T/lem-TriUse.json" && bad "lemma-stubs: TriUse reports an imported lemma"
[ "$(tail -1 "$T/lem-TriUseBad.json")" = 1 ] || bad "lemma-stubs: TriUseBad not FAIL"
"$OBV" verify "$LX/TriUse.cp" --src-root "$LX" --smt 2>/dev/null | grep -q 'lm_TriLib_TriStep_n' || bad "lemma-stubs: imported lemma not assumed"
"$OBV" verify "$LX/TriNotLemma.cp" --src-root "$LX" >/dev/null 2>"$T/lem-not.err"; rc=$?
[ $rc -eq 2 ] || bad "lemma-stubs: TriNotLemma rc $rc != 2"
"$OBV" verify "$LX/TriUse.cp" --src-root "$LX" --safety >/dev/null 2>&1 || bad "lemma-stubs: TriUse --safety not proved"

section "imported-methods"
rm -rf "$T/im-stubs"; mkdir -p "$T/im-stubs"
"$OBV" stubgen tests/cp_imeth/xmod "$T/im-stubs" MethLib MethHold 2>/dev/null
for d in MethLib MethHold; do
	cmp -s "$G/cp_imeth/$d.def" "$T/im-stubs/$d.def" || bad "imported-methods: stubgen $d.def differs"
done
"$OBV" verify tests/cp_imeth/xmod/MethLib.cp >/dev/null 2>&1 || bad "imported-methods: MethLib not proved"
for c in MethClient MethClientBad MethHoldClient; do
	"$OBV" verify "tests/cp_imeth/xmod/$c.cp" --stubs "$T/im-stubs" >"$T/im-$c.json" 2>/dev/null; echo "$?" >>"$T/im-$c.json"
	cmp -s "$G/cp_imeth/$c.json" "$T/im-$c.json" || bad "imported-methods: verify $c.cp --stubs differs"
done
[ "$(tail -1 "$T/im-MethClient.json")" = 0 ] || bad "imported-methods: MethClient not proved"
grep -q '"skipped"' "$T/im-MethClient.json" && bad "imported-methods: MethClient has skipped procedures"
for p in BadInc BadArea BadReset OpenFrame NilRecv; do
	grep -A4 "\"proc\": \"$p\"" "$T/im-MethClientBad.json" | grep -q '"status": "failed"' || bad "imported-methods: MethClientBad.$p not FAIL"
done
# тип модуля, который клиент не импортирует (поле MethHold.Holder.c: MethLib.Counter)
[ "$(grep -c '"status": "failed"' "$T/im-MethHoldClient.json")" = 1 ] || bad "imported-methods: MethHoldClient: FAIL count != 1"
grep -A4 '"proc": "Bad"' "$T/im-MethHoldClient.json" | grep -q '"status": "failed"' || bad "imported-methods: MethHoldClient.Bad not FAIL"
# цепочка f().M на импортном типе (TASK.md 13.10, этап 6): не пропуск, FAIL приёмника на результате без контракта
"$OBV" stubgen tests/cp_imeth/xmod "$T/im-stubs" ChainLib 2>/dev/null
cmp -s "$G/cp_imeth/ChainLib.def" "$T/im-stubs/ChainLib.def" || bad "imported-methods: stubgen ChainLib.def differs"
"$OBV" verify tests/cp_imeth/xmod/ChainClient.cp --stubs "$T/im-stubs" >"$T/im-ChainClient.json" 2>/dev/null; echo "$?" >>"$T/im-ChainClient.json"
cmp -s "$G/cp_imeth/ChainClient.json" "$T/im-ChainClient.json" || bad "imported-methods: verify ChainClient.cp --stubs differs"
grep -q '"skipped"' "$T/im-ChainClient.json" && bad "imported-methods: ChainClient has skipped procedures"
grep -B4 '"label": "precondition #1 of L.Node_Val"' "$T/im-ChainClient.json" | grep -A2 '"proc": "Second"' | grep -q '"status": "failed"' \
	|| bad "imported-methods: ChainClient.Second (n.Next().Val()) not FAIL"
# открытые методы своего модуля без контракта: неизвестный вызов, не пропуск
"$OBV" verify tests/cp_imeth/OwnOpen.cp >"$T/im-OwnOpen.json" 2>/dev/null; echo "$?" >>"$T/im-OwnOpen.json"
cmp -s "$G/cp_imeth/OwnOpen.json" "$T/im-OwnOpen.json" || bad "imported-methods: verify OwnOpen.cp differs"
grep -q '"skipped"' "$T/im-OwnOpen.json" && bad "imported-methods: OwnOpen has skipped procedures"
for p in FrameBad NilBad InvBad; do
	grep -A4 "\"proc\": \"$p\"" "$T/im-OwnOpen.json" | grep -q '"status": "failed"' || bad "imported-methods: OwnOpen.$p not FAIL"
done
[ "$(grep -c '"status": "failed"' "$T/im-OwnOpen.json")" = 3 ] || bad "imported-methods: OwnOpen: FAIL count != 3"
"$OBV" verify tests/cp_imeth/OwnOpen.cp --safety 2>&1 | grep -q "^Total: .* 3 failed, 0 unknown" || bad "imported-methods: OwnOpen --safety FAIL count != 3"
echo "done"

# --- диапазоны через Formal (TASK.md 13.11, formal-module.md раздел 16) ------------------------------------
section "ranges"
for f in examples/formal/Pixels examples/formal/PixelsBad tests/formal_rng/Loops tests/formal_rng/Month; do
	stem="$(basename "$f")"
	"$OBV" verify "$f.cp" >"$T/rng-$stem.json" 2>/dev/null; echo "$?" >>"$T/rng-$stem.json"
	cmp -s "$G/formal_rng/$stem.json" "$T/rng-$stem.json" || bad "ranges: verify $f.cp differs"
done
[ "$(tail -1 "$T/rng-Pixels.json")" = 0 ] || bad "ranges: Pixels not fully proved"
"$OBV" verify examples/formal/Pixels.cp --check-overflow >"$T/rng-Pixels-ovf.json" 2>/dev/null || bad "ranges: Pixels --check-overflow not proved (v * v)"
"$OBV" verify examples/formal/Pixels.cp --safety >"$T/rng-Pixels-safety.txt" 2>&1 || bad "ranges: Pixels --safety not proved"
[ "$(tail -1 "$T/rng-PixelsBad.json")" = 1 ] || bad "ranges: PixelsBad passes"
for p in BadArg BadInc BadIndex BadResult BadField BadVar BadIncStd BadInRange; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-PixelsBad.json" | grep -q '"status": "failed"' || bad "ranges: PixelsBad.$p not FAIL"
done
grep -A4 '"proc": "OkInc"' "$T/rng-PixelsBad.json" | grep -q '"status": "failed"' && bad "ranges: PixelsBad.OkInc FAIL"
for p in GoodWhile GoodRepeat GoodFor GoodFresh GoodGlobal; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-Loops.json" | grep -q '"status": "failed"' && bad "ranges: Loops.$p FAIL"
done
for p in BadFor BadWhile; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-Loops.json" | grep -A3 '"status": "failed"' | grep -q '"label": "range: ' || bad "ranges: Loops.$p not FAIL (range)"
done
"$OBV" verify tests/formal_rng/PolicyBad.cp >/dev/null 2>"$T/rng-PolicyBad.err"; rc=$?
[ $rc -eq 2 ] || bad "ranges: Formal.Range of a record type: rc $rc != 2"
grep -q "is not a synonym of an integer type" "$T/rng-PolicyBad.err" || bad "ranges: Formal.Range of a record type not rejected"
# начальные значения: диапазон без 0 — нельзя обнуляемую память (глобальная, поле, элемент); локальный массив — нельзя
[ "$(tail -1 "$T/rng-Month.json")" = 0 ] || bad "ranges: Month not fully proved"
for f in MonthBadGlobal MonthBadField MonthBadElement MonthBadLocal; do
	"$OBV" verify "tests/formal_rng/$f.cp" >/dev/null 2>"$T/rng-$f.err"; rc=$?
	[ $rc -eq 2 ] || bad "ranges: $f: rc $rc != 2"
done
for f in MonthBadGlobal MonthBadField MonthBadElement; do
	grep -q "excludes 0, but .* is zero-initialized storage" "$T/rng-$f.err" || bad "ranges: $f not rejected (zero storage)"
done
grep -q "locals are not initialized" "$T/rng-MonthBadLocal.err" || bad "ranges: MonthBadLocal not rejected"
# клиенты другого модуля: (*@ range: T lo hi *) и контракты параметров/результатов в .def (stubgen)
rm -rf "$T/rng-stubs"; mkdir -p "$T/rng-stubs"
"$OBV" stubgen tests/formal_rng/xmod "$T/rng-stubs" RngLib 2>/dev/null
cmp -s "$G/formal_rng/RngLib.def" "$T/rng-stubs/RngLib.def" || bad "ranges: stubgen RngLib.def differs"
"$OBV" verify tests/formal_rng/xmod/RngLib.cp >/dev/null 2>&1 || bad "ranges: RngLib not proved"
for c in RngClient RngClientBad; do
	"$OBV" verify "tests/formal_rng/xmod/$c.cp" --stubs "$T/rng-stubs" >"$T/rng-$c.json" 2>/dev/null; echo "$?" >>"$T/rng-$c.json"
	cmp -s "$G/formal_rng/$c.json" "$T/rng-$c.json" || bad "ranges: verify $c.cp --stubs differs"
done
[ "$(tail -1 "$T/rng-RngClient.json")" = 0 ] || bad "ranges: RngClient not proved"
[ "$(grep -c '"status": "failed"' "$T/rng-RngClientBad.json")" = 4 ] || bad "ranges: RngClientBad: FAIL count != 4"
# начальные значения импортных структурных типов: stubgen — (*@ range-struct: R [nozero] *), клиент — то же правило
"$OBV" stubgen tests/formal_rng/xmod "$T/rng-stubs" RecLib 2>/dev/null
cmp -s "$G/formal_rng/RecLib.def" "$T/rng-stubs/RecLib.def" || bad "ranges: stubgen RecLib.def differs"
"$OBV" verify tests/formal_rng/xmod/RecClient.cp --stubs "$T/rng-stubs" >"$T/rng-RecClient.json" 2>/dev/null; echo "$?" >>"$T/rng-RecClient.json"
cmp -s "$G/formal_rng/RecClient.json" "$T/rng-RecClient.json" || bad "ranges: verify RecClient.cp --stubs differs"
[ "$(tail -n1 "$T/rng-RecClient.json")" = 0 ] || bad "ranges: RecClient not proved"
# поля/элементы импортных типов с диапазонным типом ((*@ range-field *) в .def): факт при чтении, проверка при записи
grep -q "range-field: Date.day Day" "$T/rng-stubs/RecLib.def" || bad "ranges: RecLib.def without range-field"
grep -q '"label": "range: today.day in L.Day' "$T/rng-RecClient.json" || bad "ranges: RecClient: write of today.day not checked"
mkdir -p "$T/rng-norf"; grep -v "range-field" "$T/rng-stubs/RecLib.def" >"$T/rng-norf/RecLib.def"
"$OBV" verify tests/formal_rng/xmod/RecClient.cp --stubs "$T/rng-norf" >"$T/rng-RecClient-norf.json" 2>/dev/null && bad "ranges: RecClient.Later proved without range-field facts"
"$OBV" verify tests/formal_rng/xmod/RecClientBadWrite.cp --stubs "$T/rng-stubs" >"$T/rng-RecClientBadWrite.json" 2>/dev/null; echo "$?" >>"$T/rng-RecClientBadWrite.json"
cmp -s "$G/formal_rng/RecClientBadWrite.json" "$T/rng-RecClientBadWrite.json" || bad "ranges: verify RecClientBadWrite.cp --stubs differs"
for p in SetDay SetWeek SetPtr; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-RecClientBadWrite.json" | grep -q '"status": "failed"' || bad "ranges: RecClientBadWrite.$p not FAIL"
done
[ "$(grep -c '"status": "failed"' "$T/rng-RecClientBadWrite.json")" = 3 ] || bad "ranges: RecClientBadWrite: FAIL count != 3"
for c in RecClientBadLocal RecClientBadArray; do
	"$OBV" verify "tests/formal_rng/xmod/$c.cp" --stubs "$T/rng-stubs" >/dev/null 2>"$T/rng-$c.err"; rc=$?
	[ $rc -eq 2 ] || bad "ranges: $c: rc $rc != 2"
	grep -q "locals are not initialized" "$T/rng-$c.err" || bad "ranges: $c not rejected (imported structured local)"
done
for c in NzClientBadGlobal NzClientBadField; do
	"$OBV" verify "tests/formal_rng/xmod/$c.cp" --stubs tests/formal_rng/xmod/nozero >/dev/null 2>"$T/rng-$c.err"; rc=$?
	[ $rc -eq 2 ] || bad "ranges: $c: rc $rc != 2"
	grep -q "imported type N.Date has a component of a ranged type that excludes 0" "$T/rng-$c.err" || bad "ranges: $c not rejected (imported zero storage)"
done
echo "done"

# хвосты 13.11: LOOP (сводится к WHILE — неявный инвариант), процедурные переменные с формальными T (значение —
# проверка до вызова, VAR того же типа — допущение), VAR-аргументы функций в условиях (видны в --safety: VC контрактов
# функции с VAR-параметрами в выражениях не вычисляет)
"$OBV" verify tests/formal_rng/More.cp >"$T/rng-More.json" 2>/dev/null
for p in GoodLoop GoodProcVar; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-More.json" | grep -q '"status": "failed"' && bad "ranges: More.$p FAIL"
done
for p in BadLoop BadProcVar; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-More.json" | grep -A3 '"status": "failed"' | grep -q '"label": "range: ' || bad "ranges: More.$p not FAIL (range)"
done
"$OBV" verify tests/formal_rng/More.cp --safety >"$T/rng-More-safety.txt" 2>&1
for l in 41:3 48:3 86:20; do
	grep -q "FAIL    tests/formal_rng/More.cp:$l  range: " "$T/rng-More-safety.txt" || bad "ranges: More.cp --safety: no range FAIL at $l"
done
grep -A1 '^  GoodCond' "$T/rng-More-safety.txt" | grep -q 'range: ' && bad "ranges: More.GoodCond range not proved"
# o7-клиент без IMPORT Formal: диапазоны из (*@ range: *) заглушки
"$OBV" verify tests/formal_rng/xmod/RngClientO7.obn --stubs "$T/rng-stubs" >"$T/rng-RngClientO7.json" 2>/dev/null; echo "$?" >>"$T/rng-RngClientO7.json"
cmp -s "$G/formal_rng/RngClientO7.json" "$T/rng-RngClientO7.json" || bad "ranges: verify RngClientO7.obn --stubs differs"
for p in BadWrite BadArg; do
	grep -A4 "\"proc\": \"$p\"" "$T/rng-RngClientO7.json" | grep -A3 '"status": "failed"' | grep -q '"label": "range: ' || bad "ranges: RngClientO7.$p not FAIL (range)"
done
[ "$(grep -c '"status": "failed"' "$T/rng-RngClientO7.json")" = 2 ] || bad "ranges: RngClientO7: FAIL count != 2"
echo "done"

# --- type CASE (Oberon-07, TASK.md 7, открытая задача 20): CASE v OF T1: ... | T2: ... END — как WITH в CP:
# ветвь сужает тип v, несовпадение — трап (ASSERT(FALSE)); метки импортных типов — по заглушкам (Graphics.def)
section "type-case"
"$OBV" print tests/type_case/TypeCase.obn >"$T/tc-print.txt" 2>&1
cmp -s "$G/type_case/TypeCase.print" "$T/tc-print.txt" || bad "type-case: print TypeCase.obn differs"
for f in TypeCase TypeCaseBad; do
	"$OBV" verify "tests/type_case/$f.obn" >"$T/tc-$f.json" 2>/dev/null; echo "$?" >>"$T/tc-$f.json"
	cmp -s "$G/type_case/$f.json" "$T/tc-$f.json" || bad "type-case: verify $f.obn differs"
done
[ "$(tail -1 "$T/tc-TypeCase.json")" = 0 ] || bad "type-case: TypeCase not proved"
grep -A4 '"proc": "NoMatch"' "$T/tc-TypeCaseBad.json" | grep -A3 '"status": "failed"' | grep -q '"label": "ASSERT"' || bad "type-case: NoMatch (no label matches) not FAIL"
grep -A4 '"proc": "WrongPost"' "$T/tc-TypeCaseBad.json" | grep -A3 '"status": "failed"' | grep -q '"label": "postcondition' || bad "type-case: WrongPost not FAIL"
"$OBV" verify tests/type_case/UseGraphics.obn --stubs corpus_layer/stubs/po --safety >"$T/tc-graphics.txt" 2>&1; rc=$?
[ $rc -eq 1 ] || bad "type-case: UseGraphics --safety rc $rc != 1"
grep -q 'FAIL    tests/type_case/UseGraphics.obn:10:5  ASSERT may fail' "$T/tc-graphics.txt" || bad "type-case: UseGraphics: unmatched imported type not FAIL"
grep -q '^Total: 4 proved, 1 failed, 0 unknown' "$T/tc-graphics.txt" || bad "type-case: UseGraphics totals differ"
echo "done"

# --- typestate (TASK.md 16.1, docs/discussion/typestate.md): состояния потока HTTP/2 (RFC 9113, 5.1) на ядре WebH2.
# TsH2Streams — верная копия ядра: 2 FAIL (находки: HEADERS после нашего RST_STREAM -> GOAWAY; второй ответ 431);
# TsH2Fixed — с исправлениями: PROVED; TsH2ClientBad — DATA в закрытый поток и после END_STREAM: 2 FAIL.
section "typestate"
for stem in TsH2Streams TsH2Fixed TsH2ClientBad; do
	"$OBV" verify "tests/typestate/h2/$stem.cp" >"$T/ts-$stem.json" 2>/dev/null; echo "$?" >>"$T/ts-$stem.json"
	cmp -s "$G/typestate/$stem.json" "$T/ts-$stem.json" || bad "typestate: verify $stem.cp differs"
done
[ "$(tail -1 "$T/ts-TsH2Fixed.json")" = 0 ] || bad "typestate: TsH2Fixed not fully proved"
[ "$(grep -c '"status": "failed"' "$T/ts-TsH2Streams.json")" = 2 ] || bad "typestate: TsH2Streams: FAIL count != 2"
[ "$(grep -c '"status": "failed"' "$T/ts-TsH2ClientBad.json")" = 2 ] || bad "typestate: TsH2ClientBad: FAIL count != 2"
grep -A3 '"status": "failed"' "$T/ts-TsH2Streams.json" | grep -qF '"label": "precondition #1 of ClosedStreamError"' || bad "typestate: TsH2Streams: HEADERS after RST not FAIL"
# TsH2Session: поля сессии в записи в куче (рамки по полям) — те же 2 FAIL, что TsH2Streams
"$OBV" verify tests/typestate/h2/TsH2Session.cp >"$T/ts-TsH2Session.json" 2>/dev/null; echo "$?" >>"$T/ts-TsH2Session.json"
cmp -s "$G/typestate/TsH2Session.json" "$T/ts-TsH2Session.json" || bad "typestate: verify TsH2Session.cp differs"
[ "$(grep -c '"status": "failed"' "$T/ts-TsH2Session.json")" = 2 ] || bad "typestate: TsH2Session: FAIL count != 2"
echo "done"

# --- ограничения ядра из пилотов typestate (TASK.md 16.6, typestate.md, 4): рамки кучи по полям, призрачные поля
# заглушек, контракт импортного базового метода, RETURN в цикле с мерой, NIL локальных указателей, s$ в массив
section "typestate-engine"
TE=tests/typestate/engine
for stem in TsLoopReturn TsNilLocals TsStrArg TsFrames TsOverride TsGhost TsCallback TsReadOnly; do
	"$OBV" verify "$TE/$stem.cp" --stubs "$TE/stubs" >"$T/te-$stem.json" 2>/dev/null; echo "$?" >>"$T/te-$stem.json"
	cmp -s "$G/typestate/engine/$stem.json" "$T/te-$stem.json" || bad "typestate-engine: verify $stem.cp differs"
	"$OBV" verify "$TE/$stem.cp" --stubs "$TE/stubs" --safety --keep-going >"$T/te-$stem.txt" 2>&1; echo "rc $?" >>"$T/te-$stem.txt"
	cmp -s "$G/typestate/engine/$stem.safety.txt" "$T/te-$stem.txt" || bad "typestate-engine: --safety $stem.cp differs"
done
echo "done"

# --- машины состояний в Formal (TASK.md 16, docs/discussion/state-machines.md): typestate F.States/Transition/In/To (16.1),
# проверка ребра у записей поля состояния без F.To (16.1), инвариант системы F.SystemState/SystemInv/Step (16.3),
# уточнение F.Refines/RefinesInit и F.RefinesModule/AbsVar (16.4, метки "machine: refines step P"), диалог F.Send/Recv
# и двойственность сторон (16.2); протокол между модулями через заглушки stubgen (машины, стороны, призрачные поля,
# контракты над x-); bin/obv extract-tla (модель TLA+ для TLC, сверяется только текст); CP и o7, ошибки описания — код 2
section "state-machines"
SM=tests/statemachine
for f in SmDoor.cp SmDoorBad.cp SmDoor.obn SmToken.cp SmTokenBad.cp SmToken.obn SmQueue.cp SmQueueBad.cp SmQueue.obn SmDialog.cp SmDialogBad.cp SmDialog.obn \
	SmEdge.cp SmEdgeBad.cp SmDualBad.cp SmTell.cp SmTellBad.cp SmProtocol.cp SmProtocolBad.cp SmLive.cp SmLiveBad.cp SmTlaLocal.cp \
	SmLiveMulti.cp SmLiveSetBad.cp SmLiveLeadsBad.cp SmLiveWitBad.cp; do
	"$OBV" verify "$SM/$f" >"$T/sm-$f.json" 2>/dev/null; echo "$?" >>"$T/sm-$f.json"
	cmp -s "$G/statemachine/$f.json" "$T/sm-$f.json" || bad "state-machines: verify $f differs"
done
for f in SmDoor.cp SmToken.cp SmQueue.cp SmDialog.cp SmEdge.cp SmTell.cp SmProtocol.cp SmLive.cp SmTlaLocal.cp SmLiveMulti.cp; do
	[ "$(tail -1 "$T/sm-$f.json")" = 0 ] || bad "state-machines: $f not fully proved"
done
smfail() { [ "$(grep -c '"status": "failed"' "$T/sm-$1.json")" = "$2" ] || bad "state-machines: $1: FAIL count != $2"; }
smlabel() { grep -A3 '"status": "failed"' "$T/sm-$1.json" | grep -qF "\"label\": \"$2\"" || bad "state-machines: $1: no FAIL \"$2\""; }
smfail SmDoorBad.cp 3; smfail SmDoor.obn 1; smfail SmTokenBad.cp 2; smfail SmToken.obn 1
smfail SmQueueBad.cp 3; smfail SmQueue.obn 1; smfail SmDialogBad.cp 3; smfail SmDialog.obn 1
smfail SmEdgeBad.cp 2; smfail SmDualBad.cp 2; smfail SmTellBad.cp 3; smfail SmProtocolBad.cp 5; smfail SmLiveBad.cp 2
smlabel SmLiveBad.cp "machine: liveness progress of Grow"; smlabel SmLiveBad.cp "machine: liveness enabled after Pause"
# живость, расширенные формы (16.5): множество справедливых шагов и лексикографическая мера, LeadsTo, шаг с параметром и свидетель FairAt
smfail SmLiveSetBad.cp 2; smfail SmLiveLeadsBad.cp 2; smfail SmLiveWitBad.cp 2
smlabel SmLiveSetBad.cp "machine: liveness progress of Refill"; smlabel SmLiveSetBad.cp "machine: liveness progress of Spoil"
smlabel SmLiveLeadsBad.cp "machine: liveness progress of Cancel"; smlabel SmLiveLeadsBad.cp "machine: liveness progress of Stall"
smlabel SmLiveWitBad.cp "machine: liveness enabled after Request"; smlabel SmLiveWitBad.cp "machine: liveness enabled after Serve"
smlabel SmTokenBad.cp "global invariant #1 (exit of Dup)"
smlabel SmQueueBad.cp "machine: refines init"; smlabel SmQueueBad.cp "machine: refines step Clear"
smlabel SmEdgeBad.cp "machine: edge Door (st)"
smlabel SmDualBad.cp "machine: dual Chan: Client sends Retry, Server does not receive it"
smlabel SmDualBad.cp "machine: dual Chan: Server sends Busy, Client does not receive it"
smlabel SmProtocolBad.cp "precondition #2 of Reply"; smlabel SmProtocolBad.cp "precondition #2 of Again"
smlabel SmProtocolBad.cp "ownership: b used after it was moved or given away"
smlabel SmTellBad.cp "machine: tell Chan: message to Client not accepted"; smlabel SmTellBad.cp "machine: tell Chan: message to Server not accepted"
for e in "SmNoStep:is not a step (Formal.Step)" "SmInvScope:is not in Formal.SystemState" "SmBadState:no state ajar in the machine" \
	"SmProtocolNoGive:the message Req carries Buf (Formal.Protocol)" "SmProtocolSyntax:Formal.Protocol: cannot read the protocol of Chan" \
	"SmTellNoGive:the send procedure must take the message (Formal.Give)" \
	"SmRefNoModule:need an abstract machine: Formal.RefinesModule in the module policy" \
	"SmLiveNoWit:the fair step Serve needs one witness per parameter"; do
	"$OBV" verify "$SM/${e%%:*}.cp" >/dev/null 2>"$T/sm-err.txt"; rc=$?
	[ $rc -eq 2 ] && grep -qF "${e#*:}" "$T/sm-err.txt" || bad "state-machines: ${e%%:*}.cp not rejected (rc $rc)"
done
# между модулями: заглушки SmLib (машины Door/Chan, сторона Server, призрачные поля), SmTokenSpec (машина-модуль 16.3) и
# SmArrSpec (массив и шаги с параметрами: machine-state a[3], EXCEPT, machine-inv; AbsHidden, RefinesStep/If/Premise)
rm -rf "$T/sm-stubs"; mkdir -p "$T/sm-stubs"
"$OBV" stubgen "$SM/xmod" "$T/sm-stubs" SmLib SmTokenSpec SmArrSpec 2>/dev/null
for d in SmLib SmTokenSpec SmArrSpec; do
	cmp -s "$G/statemachine/$d.def" "$T/sm-stubs/$d.def" || bad "state-machines: stubgen $d.def differs"
done
for f in SmLib SmTokenSpec SmClient SmClientBad SmTokenImpl SmTokenImplBad SmTokenUse SmArrSpec SmArrImpl SmArrImplBad; do
	"$OBV" verify "$SM/xmod/$f.cp" --stubs "$T/sm-stubs" >"$T/sm-$f.json" 2>/dev/null; echo "$?" >>"$T/sm-$f.json"
	cmp -s "$G/statemachine/$f.json" "$T/sm-$f.json" || bad "state-machines: verify xmod/$f.cp differs"
done
for f in SmLib SmTokenSpec SmClient SmTokenImpl SmArrSpec SmArrImpl; do
	[ "$(tail -1 "$T/sm-$f.json")" = 0 ] || bad "state-machines: xmod/$f not fully proved"
done
smfail SmClientBad 3; smfail SmTokenImplBad 2; smfail SmTokenUse 1; smfail SmArrImplBad 5
smlabel SmArrImplBad "machine: refines step SetX"; smlabel SmArrImplBad "machine: refines step SetWrong"
smlabel SmArrImplBad "machine: refines step ShiftLost"; smlabel SmArrImplBad "machine: refines premise of PeekNeg"; smlabel SmArrImplBad "machine: refines init"
smlabel SmClientBad "precondition #2 of L.Open"
smlabel SmClientBad "machine: dual L.Chan: Client receives Busy, L.Server does not send it"
smlabel SmTokenImplBad "machine: refines step Back"; smlabel SmTokenImplBad "machine: refines init"
smlabel SmTokenUse "precondition #1 of T.RecvB"
# модель TLA+ (TLC в воротах не запускается: сверяется текст)
for f in SmToken.cp SmToken.obn; do
	rm -rf "$T/sm-tla"; "$OBV" extract-tla "$SM/$f" -o "$T/sm-tla" >/dev/null 2>&1 || bad "state-machines: extract-tla $f rc"
	for x in tla cfg; do
		cmp -s "$G/statemachine/$f.$x" "$T/sm-tla/SmToken.$x" || bad "state-machines: extract-tla $f: SmToken.$x differs"
	done
done
# живость (16.5): WF шага Formal.Fair и <>(цель) в модели для TLC
rm -rf "$T/sm-tla"; "$OBV" extract-tla "$SM/SmLive.cp" -o "$T/sm-tla" >/dev/null 2>&1 || bad "state-machines: extract-tla SmLive.cp rc"
for x in tla cfg; do cmp -s "$G/statemachine/SmLive.cp.$x" "$T/sm-tla/SmLive.$x" || bad "state-machines: extract-tla SmLive.cp: SmLive.$x differs"; done
# две цели: WF множества (Work \/ Refill \/ Finish), WF действия с параметром (\E k : Serve(k)), <>(goal) и (p ~> q);
# TLC на этих моделях — scripts/live_tlc.sh (вне ворот)
rm -rf "$T/sm-tla"; "$OBV" extract-tla "$SM/SmLiveMulti.cp" -o "$T/sm-tla" >/dev/null 2>&1 || bad "state-machines: extract-tla SmLiveMulti.cp rc"
for x in tla cfg; do cmp -s "$G/statemachine/SmLiveMulti.cp.$x" "$T/sm-tla/SmLiveMulti.$x" || bad "state-machines: extract-tla SmLiveMulti.cp: SmLiveMulti.$x differs"; done
# скалярная локальная шага (промежуточное значение) и ASSERT шага (обязательство, не в модели) — машина с массивом
rm -rf "$T/sm-tla"; "$OBV" extract-tla "$SM/SmTlaLocal.cp" -o "$T/sm-tla" >/dev/null 2>&1 || bad "state-machines: extract-tla SmTlaLocal.cp rc"
for x in tla cfg; do cmp -s "$G/statemachine/SmTlaLocal.cp.$x" "$T/sm-tla/SmTlaLocal.$x" || bad "state-machines: extract-tla SmTlaLocal.cp: SmTlaLocal.$x differs"; done
"$OBV" extract-tla "$SM/SmQueue.cp" >/dev/null 2>"$T/sm-err.txt"; rc=$?
[ $rc -eq 3 ] && grep -qF "no Formal.SystemState" "$T/sm-err.txt" || bad "state-machines: extract-tla SmQueue.cp not rejected (rc $rc)"
# пилоты на копиях active_bb (state-machines.md, 7): ActorV — поколение номера запроса (1 FAIL); RaftCluster — модель
# кластера Raft (Election Safety, Log Matching, Leader Completeness индуктивно); RaftRole — роли и инвариант узла, а
# все операции узла и тело модуля уточняют RaftCluster через F.RefinesModule против заглушки модели (Tick — Timeout/PreVote,
# HandleVote — Vote, StepHigher — Observe, VoteResp — WinNoop, HandleAppend — Replicate/ReplicateMatch/StepDown, init;
# посылка HandleAppend — обязательство);
# модель TLA+ кластера (массивы, шаги с параметрами) — сверка текста
rm -rf "$T/sm-pstubs"; mkdir -p "$T/sm-pstubs"
"$OBV" stubgen "$SM/pilots" "$T/sm-pstubs" RaftCluster 2>/dev/null
for f in ActorVReq RaftRole RaftCluster; do
	"$OBV" verify "$SM/pilots/$f.cp" --stubs "$T/sm-pstubs" >"$T/sm-$f.json" 2>/dev/null; echo "$?" >>"$T/sm-$f.json"
	cmp -s "$G/statemachine/$f.json" "$T/sm-$f.json" || bad "state-machines: verify pilots/$f.cp differs"
done
smfail ActorVReq 1; smlabel ActorVReq "ASSERT"
for f in RaftRole RaftCluster; do [ "$(tail -1 "$T/sm-$f.json")" = 0 ] || bad "state-machines: pilots/$f.cp not fully proved"; done
grep -qF '"label": "machine: refines premise of HandleAppend"' "$T/sm-RaftRole.json" || bad "state-machines: RaftRole: no premise obligation"
grep -qF '"label": "machine: refines init"' "$T/sm-RaftRole.json" || bad "state-machines: RaftRole: no init refinement"
# мутанты кода узла одним прогоном (дешёвые: модель не перепроверяется), у каждого — FAIL уточнения своей операции:
# HandleAppend без проверки pterm, HandleVote без одного голоса в сроке, VoteResp без ok, StepHigher с чужим сроком,
# Tick с двумя Campaign, тело модуля со сроком 1 у узла 1
mkdir -p "$T/sm-mut"; sed -e 's/IF (prev <= nd.last) \& (nd.termOf\[prev\] = pterm) THEN/IF prev <= nd.last THEN/' \
	-e 's/canVote := (nd.vote = none) OR (nd.vote = from);/canVote := TRUE;/' \
	-e 's/IF (nd.role = candidate) \& (term = nd.term) \& ok THEN/IF (nd.role = candidate) \& (term = nd.term) THEN/' \
	-e 's/ELSE BecomeFollower(nd, term, none) END/ELSE BecomeFollower(nd, term + 1, none) END/' \
	-e 's/IF nd.preVote THEN StartPreVote(nd) ELSE Campaign(nd) END/IF nd.preVote THEN StartPreVote(nd) ELSE Campaign(nd); Campaign(nd) END/' \
	-e 's/cl\[1\].id := 1; cl\[1\].term := 0;/cl[1].id := 1; cl[1].term := 1;/' "$SM/pilots/RaftRole.cp" >"$T/sm-mut/RaftRole.cp"
[ "$(diff "$SM/pilots/RaftRole.cp" "$T/sm-mut/RaftRole.cp" | grep -c '^>')" = 6 ] || bad "state-machines: RaftRole mutants not made (6 lines)"
"$OBV" verify "$T/sm-mut/RaftRole.cp" --stubs "$T/sm-pstubs" >"$T/sm-mutRaft.json" 2>/dev/null
for p in "step HandleAppend" "step HandleVote" "step VoteResp" "step StepHigher" "step Tick" "init"; do
	grep -A4 '"status": "failed"' "$T/sm-mutRaft.json" | grep -qF "\"label\": \"machine: refines $p\"" || bad "state-machines: RaftRole mutant: no FAIL refines $p"
done
rm -rf "$T/sm-tla"; "$OBV" extract-tla "$SM/pilots/RaftCluster.cp" -o "$T/sm-tla" >/dev/null 2>&1 || bad "state-machines: extract-tla RaftCluster.cp rc"
for x in tla cfg; do
	cmp -s "$G/statemachine/RaftCluster.cp.$x" "$T/sm-tla/RaftCluster.$x" || bad "state-machines: extract-tla RaftCluster.cp: RaftCluster.$x differs"
done
echo "done"

# --- инвариант модуля Formal.ModuleInv (formal-module.md, раздел 17): (*@ global invariant *) из политики модуля
section "module-invariant"
for stem in Hook HookBad HookInit; do
	"$OBV" verify "tests/formal_minv/$stem.cp" >"$T/minv-$stem.json" 2>/dev/null; echo "$?" >>"$T/minv-$stem.json"
	cmp -s "$G/formal_minv/$stem.json" "$T/minv-$stem.json" || bad "module-invariant: verify $stem.cp differs"
done
[ "$(tail -1 "$T/minv-Hook.json")" = 0 ] || bad "module-invariant: Hook not fully proved"
[ "$(grep -c '"status": "failed"' "$T/minv-HookBad.json")" = 3 ] || bad "module-invariant: HookBad: FAIL count != 3"
for w in "exit of Clear" "call through a Action" "module body"; do
	grep -A3 '"status": "failed"' "$T/minv-HookBad.json" | grep -qF "\"label\": \"global invariant #1 ($w)\"" || bad "module-invariant: HookBad ($w) not FAIL"
done
"$OBV" verify tests/formal_minv/Hook.cp --safety 2>&1 | grep -q "^Total: .* 0 failed, 0 unknown" || bad "module-invariant: Hook --safety not proved"
"$OBV" verify tests/formal_minv/HookInit.cp --safety 2>&1 | grep -q "^Total: .* 0 failed, 0 unknown" || bad "module-invariant: HookInit --safety not proved (Init only from BEGIN, method call)"
"$OBV" verify tests/formal_minv/HookBad.cp --safety 2>&1 | grep -q "^Total: .* 3 failed" || bad "module-invariant: HookBad --safety FAIL count != 3"
"$OBV" verify tests/formal_minv/PolicyBad.cp >/dev/null 2>"$T/minv-PolicyBad.err"; rc=$?
[ $rc -eq 2 ] || bad "module-invariant: ModuleInv over x*: rc $rc != 2"
grep -q "is exported writable" "$T/minv-PolicyBad.err" || bad "module-invariant: ModuleInv over x* not rejected"
echo "done"

# --- инвариант модуля, видимый клиентам (formal-module.md, раздел 18): (*@ exported invariant *) в .def, Formal.ModuleInvTrusted
section "exported-invariant"
rm -rf "$T/xinv-stubs" "$T/xinv-noinv"; mkdir -p "$T/xinv-stubs" "$T/xinv-noinv"
"$OBV" stubgen tests/formal_minv/xmod "$T/xinv-stubs" HookLib HookTrust HookLibBad 2>/dev/null
for d in HookLib HookTrust; do
	cmp -s "$G/formal_minv/$d.def" "$T/xinv-stubs/$d.def" || bad "exported-invariant: stubgen $d.def differs"
done
grep -q '(\*@ exported invariant: (hook # NIL) \*)' "$T/xinv-stubs/HookLibBad.def" || bad "exported-invariant: HookLibBad.def without exported invariant"
for stem in HookLib HookTrust HookLibBad; do
	"$OBV" verify "tests/formal_minv/xmod/$stem.cp" >"$T/xinv-$stem.json" 2>/dev/null; echo "$?" >>"$T/xinv-$stem.json"
	cmp -s "$G/formal_minv/$stem.json" "$T/xinv-$stem.json" || bad "exported-invariant: verify $stem.cp differs"
done
[ "$(tail -1 "$T/xinv-HookLib.json")" = 0 ] || bad "exported-invariant: HookLib not proved"
[ "$(tail -1 "$T/xinv-HookTrust.json")" = 0 ] || bad "exported-invariant: HookTrust not proved (procedures preserve the trusted invariant)"
grep -A1 '"trusted": \[' "$T/xinv-HookTrust.json" | grep -qF '"HookTrust: (hook # NIL) -- set by the delegate' || bad "exported-invariant: HookTrust trusted list"
grep -q '"trusted"' "$T/xinv-HookLib.json" && bad "exported-invariant: HookLib has a trusted list"
[ "$(grep -c '"status": "failed"' "$T/xinv-HookLibBad.json")" = 2 ] || bad "exported-invariant: HookLibBad: FAIL count != 2 (Clear, Set)"
for c in HookClient HookClientBad; do
	"$OBV" verify "tests/formal_minv/xmod/$c.cp" --stubs "$T/xinv-stubs" --safety >"$T/xinv-$c.txt" 2>&1; echo "$?" >>"$T/xinv-$c.txt"
	cmp -s "$G/formal_minv/$c.txt" "$T/xinv-$c.txt" || bad "exported-invariant: verify $c.cp --safety --stubs differs"
done
grep -q "^Total: 7 proved, 0 failed, 0 unknown" "$T/xinv-HookClient.txt" || bad "exported-invariant: HookClient not proved"
grep -qF "TRUSTED HookTrust (imported): (hook # NIL)" "$T/xinv-HookClient.txt" || bad "exported-invariant: HookClient: imported trusted invariant not listed"
grep -q "^Total: 0 proved, 2 failed" "$T/xinv-HookClientBad.txt" || bad "exported-invariant: HookClientBad FAIL count != 2"
for f in "$T"/xinv-stubs/*.def; do grep -v "exported" "$f" >"$T/xinv-noinv/$(basename "$f")"; done
"$OBV" verify tests/formal_minv/xmod/HookClient.cp --stubs "$T/xinv-noinv" --safety 2>&1 | grep -q "^Total: 0 proved, 7 failed" || bad "exported-invariant: HookClient without the invariant: FAIL count != 7"
"$OBV" verify tests/formal_minv/xmod/HookClient.cp --stubs "$T/xinv-stubs" >"$T/xinv-HookClient.json" 2>/dev/null || bad "exported-invariant: HookClient verify rc"
grep -q '"trusted"' "$T/xinv-HookClient.json" || bad "exported-invariant: HookClient JSON without trusted"
echo "done"

# --- что читает обратный вызов (formal-module.md, раздел 17): перед импортным вызовом — только конъюнкты, которые
# может прочитать код, достижимый из процедур, переданных значением ------------------------------------------------
section "callback-read"
rm -rf "$T/cb-stubs"; mkdir -p "$T/cb-stubs"
"$OBV" stubgen tests/formal_minv/xmod "$T/cb-stubs" TrapReg 2>/dev/null
for stem in CbRead CbReadBad; do
	"$OBV" verify "tests/formal_minv/xmod/$stem.cp" --stubs "$T/cb-stubs" >"$T/cb-$stem.json" 2>/dev/null; echo "$?" >>"$T/cb-$stem.json"
	cmp -s "$G/formal_minv/$stem.json" "$T/cb-$stem.json" || bad "callback-read: verify $stem.cp differs"
done
[ "$(tail -1 "$T/cb-CbRead.json")" = 0 ] || bad "callback-read: CbRead not proved (Init calls OnTrap(DropLk) before NEW(clock))"
grep -q 'R.OnTrap (imported; may call back)' "$T/cb-CbRead.json" && bad "callback-read: CbRead: full invariant checked before OnTrap"
"$OBV" verify tests/formal_minv/xmod/CbRead.cp --stubs "$T/cb-stubs" --safety 2>&1 | grep -q "^Total: .* 0 failed, 0 unknown" || bad "callback-read: CbRead --safety not proved"
for p in Init BadDepth; do
	grep -A4 "\"proc\": \"$p\"" "$T/cb-CbReadBad.json" | grep -q '"status": "failed"' || bad "callback-read: CbReadBad.$p not FAIL"
done
[ "$(grep -c '"status": "failed"' "$T/cb-CbReadBad.json")" = 2 ] || bad "callback-read: CbReadBad: FAIL count != 2"
echo "done"

# --- nocallback (formal-module.md, раздел 17): импортная процедура, которая синхронно не зовёт чужой код, — перед её
# вызовом инвариант не проверяется, свои глобальные сохраняются; пометку доказывает модуль-источник -------------------
section "nocallback"
rm -rf "$T/nc-stubs"; mkdir -p "$T/nc-stubs"
"$OBV" stubgen tests/formal_minv/xmod "$T/nc-stubs" NcReg TrapReg 2>/dev/null
cmp -s "$G/formal_minv/NcReg.def" "$T/nc-stubs/NcReg.def" || bad "nocallback: stubgen NcReg.def differs"
grep -q "(\*@ nocallback \*)" "$T/nc-stubs/NcReg.def" || bad "nocallback: NcReg.def without nocallback"
for stem in NcReg NcRegBad NcUse; do
	"$OBV" verify "tests/formal_minv/xmod/$stem.cp" --stubs "$T/nc-stubs" >"$T/nc-$stem.json" 2>/dev/null; echo "$?" >>"$T/nc-$stem.json"
	cmp -s "$G/formal_minv/$stem.json" "$T/nc-$stem.json" || bad "nocallback: verify $stem.cp differs"
done
[ "$(tail -1 "$T/nc-NcReg.json")" = 0 ] || bad "nocallback: NcReg not proved"
[ "$(tail -1 "$T/nc-NcUse.json")" = 0 ] || bad "nocallback: NcUse not proved (Init calls OnTrap(DropLk) before NEW(clock))"
grep -q 'call of R.Fire (imported; may call back)' "$T/nc-NcUse.json" || bad "nocallback: NcUse: invariant not checked before R.Fire"
for p in OnTrap Twice Ext; do
	grep -A4 "\"proc\": \"$p\"" "$T/nc-NcRegBad.json" | grep -q '"label": "nocallback: ' || bad "nocallback: NcRegBad.$p not FAIL"
done
[ "$(grep -c '"status": "failed"' "$T/nc-NcRegBad.json")" = 3 ] || bad "nocallback: NcRegBad: FAIL count != 3"
mkdir -p "$T/nc-nonc"; grep -v "nocallback" "$T/nc-stubs/NcReg.def" >"$T/nc-nonc/NcReg.def"
"$OBV" verify tests/formal_minv/xmod/NcUse.cp --stubs "$T/nc-nonc" >/dev/null 2>&1 && bad "nocallback: NcUse proved without nocallback"
# копия active_bb ActorVRemind с полным F.ModuleInv; ActorV.def правлена вручную (nocallback у OnTrap — доверие)
"$OBV" verify tests/formal_minv/xmod/vremind/ActorVRemind.cp --stubs tests/formal_minv/xmod/vremind/stubs >"$T/nc-vr.json" 2>/dev/null; echo "$?" >>"$T/nc-vr.json"
cmp -s "$G/formal_minv/ActorVRemind.json" "$T/nc-vr.json" || bad "nocallback: verify ActorVRemind.cp differs"
grep -B4 '"status": "failed"' "$T/nc-vr.json" | grep -q '"proc": "Init"' && bad "nocallback: ActorVRemind.Init still FAIL"
grep -q 'ActorV.OnTrap (imported): nocallback -- hand-written stub' "$T/nc-vr.json" || bad "nocallback: hand-written nocallback not listed as trusted"
echo "done"

# --- политика модуля в слое аннотаций (formal-module.md, раздел 19): исходник без Formal, .ann с (trusted) global
# invariant и requires; verify/stubgen выводят exported invariant так же, как F.ModuleInv/F.ModuleInvTrusted ------------
section "annotation-layer"
L=tests/formal_minv/layer
rm -rf "$T/al-stubs" "$T/al-plain" "$T/al-src"; mkdir -p "$T/al-stubs" "$T/al-plain"
"$OBV" stubgen "$L" "$T/al-stubs" "--annotations=$ROOT/$L/ann" HookPlain 2>/dev/null
cmp -s "$G/formal_minv/HookPlain.def" "$T/al-stubs/HookPlain.def" || bad "annotation-layer: stubgen HookPlain.def differs"
"$OBV" stubgen "$L" "$T/al-plain" HookPlain 2>/dev/null
grep -q "exported" "$T/al-plain/HookPlain.def" && bad "annotation-layer: HookPlain.def without the layer has exported invariant"
"$OBV" verify "$L/HookPlain.cp" --annotations "$L/ann" >"$T/al-HookPlain.json" 2>/dev/null; echo "$?" >>"$T/al-HookPlain.json"
cmp -s "$G/formal_minv/HookPlain.json" "$T/al-HookPlain.json" || bad "annotation-layer: verify HookPlain.cp differs"
grep -qF '"HookPlain: ((hook # NIL) & (calls >= 0)) -- set by the delegate' "$T/al-HookPlain.json" || bad "annotation-layer: HookPlain trusted list"
"$OBV" verify "$L/LayClient.cp" --stubs "$T/al-stubs" --safety >"$T/al-LayClient.txt" 2>&1; echo "$?" >>"$T/al-LayClient.txt"
cmp -s "$G/formal_minv/LayClient.txt" "$T/al-LayClient.txt" || bad "annotation-layer: verify LayClient.cp --safety differs"
grep -q "^Total: 4 proved, 1 failed, 0 unknown" "$T/al-LayClient.txt" || bad "annotation-layer: LayClient: expected 4 proved, 1 failed (Bad)"
grep -qF "TRUSTED HookPlain (imported): (hook # NIL)" "$T/al-LayClient.txt" || bad "annotation-layer: LayClient: imported trusted invariant not listed"
"$OBV" verify "$L/LayClient.cp" --stubs "$T/al-plain" --safety 2>&1 | grep -q "^Total: 0 proved" || bad "annotation-layer: LayClient proved without the layer"
for b in NoReason:"needs a reason" Writable:"exported writable" HandExported:"are derived from the global invariant" LoneReason:"must follow"; do
	"$OBV" verify "$L/HookPlain.cp" --annotations "$L/bad/${b%%:*}.ann" 2>&1 | grep -qF "${b#*:}" || bad "annotation-layer: bad/${b%%:*}.ann not rejected"
done
[ "$("$OBV" verify "$L/HookPlain.cp" --annotations "$L/bad/Unproved.ann" 2>/dev/null | grep -c '"status": "failed"')" = 2 ] || bad "annotation-layer: bad/Unproved.ann: FAIL count != 2"
# Os/ActorVOs: копия без строк Formal (= исходник active_bb) + corpus_layer/active_bb даёт то же, что копия с политикой Formal
for p in System/ModActive/Os.cp:Os Actor/ModActive/VOs.cp:ActorVOs; do
	f="${p%%:*}"; m="${p#*:}"; mkdir -p "$T/al-src/$(dirname "$f")"
	grep -v "IF F.check" "tests/formal_minv/active_bb/$f" | grep -v "^(\* Копия active_bb" | sed 's/, F := Formal;/;/' >"$T/al-src/$f"
	grep -q "Formal" "$T/al-src/$f" && bad "annotation-layer: $m: Formal left in the stripped copy"
	a=$("$OBV" verify "tests/formal_minv/active_bb/$f" --dialect cp --safety --stubs "$L/stubs" 2>&1 | grep -E "^Total:|TRUSTED")
	b=$("$OBV" verify "$T/al-src/$f" --dialect cp --safety --stubs "$L/stubs" --annotations "$ROOT/corpus_layer/active_bb" 2>&1 | grep -E "^Total:|TRUSTED")
	[ -n "$a" ] && [ "$a" = "$b" ] || bad "annotation-layer: $m: layer differs from the Formal policy ($b vs $a)"
	mkdir -p "$T/al-def-f" "$T/al-def-l"
	"$OBV" stubgen tests/formal_minv/active_bb "$T/al-def-f" --order=ModActive "$m" 2>/dev/null
	"$OBV" stubgen "$T/al-src" "$T/al-def-l" --order=ModActive "--annotations=$ROOT/corpus_layer/active_bb" "$m" 2>/dev/null
	cmp -s <(grep "(\*@" "$T/al-def-f/$m.def") <(grep "(\*@" "$T/al-def-l/$m.def") || bad "annotation-layer: $m.def: layer annotations differ from the Formal policy"
done
echo "done"

# --- контрпримеры при рекурсивных спецфункциях (TASK.md 13.8): развёртка до --unfold-depth K (4) и точная перепроверка
section "unfold-cex"
"$OBV" verify examples/formal/SortPermBad.cp >"$T/uc-spb.json" 2>/dev/null
"$OBV" verify examples/formal/SortPermBad.cp --unfold-depth 0 >"$T/uc-spb0.json" 2>/dev/null
"$OBV" verify tests/wirth_ads/PermSpec.obn >"$T/uc-perm.json" 2>/dev/null
"$OBV" verify tests/wirth_ads/PermSpec.obn --unfold-depth 0 >"$T/uc-perm0.json" 2>/dev/null
"$OBV" verify examples/lean/count_lemma_bad.obn --no-lean >"$T/uc-clb.json" 2>/dev/null
has() { tr -d '\n ' <"$1" | grep -q "{\"proc\":\"$2\",\"status\":\"$3\",\"line\":$4,\"col\":$5,\"label\":\"$6\"}"; }
has "$T/uc-spb.json" Sort failed 78 41 loopinvariantpreservation || bad "unfold-cex: SortPermBad Sort Count invariant (L78) not FAIL"
has "$T/uc-spb0.json" Sort unknown 78 41 loopinvariantpreservation || bad "unfold-cex: SortPermBad L78 with --unfold-depth 0 not UNKNOWN"
has "$T/uc-perm.json" Bad failed 99 1 'postcondition#1' || bad "unfold-cex: PermSpec Bad (COUNT) not FAIL"
has "$T/uc-perm0.json" Bad unknown 99 1 'postcondition#1' || bad "unfold-cex: PermSpec Bad with --unfold-depth 0 not UNKNOWN"
[ "$(grep -c '"status": "failed"' "$T/uc-perm.json")" = 1 ] || bad "unfold-cex: PermSpec: FAIL other than Bad (a correct sort refuted)"
# soundness: correct procedures whose obligations stay UNKNOWN without their lemma (no Lean) get no FAIL;
# the false lemma CountRange (count_lemma_bad) is left out of the candidate search, AllEq is still not refuted
"$OBV" verify examples/formal/SortPerm.cp --no-lean >"$T/uc-sp.json" 2>/dev/null
"$OBV" verify examples/lean/count_lemma.obn --no-lean >"$T/uc-cl.json" 2>/dev/null
grep -q '"status": "failed"' "$T/uc-sp.json" && bad "unfold-cex: SortPerm --no-lean: a correct obligation refuted"
grep -q '"status": "failed"' "$T/uc-cl.json" && bad "unfold-cex: count_lemma --no-lean: a correct obligation refuted"
tr -d '\n ' <"$T/uc-clb.json" | grep -q '"proc":"AllEq","status":"failed"' && bad "unfold-cex: count_lemma_bad: correct AllEq refuted"
echo "done"

# --- мини-IVL (TASK.md 13.6, docs/discussion/ivl.md): печать программ --dump-ivl и прежний путь --no-ivl
section "ivl"
for f in calls loop control_flow; do
	"$OBV" verify "examples/$f.obn" --dump-ivl >"$T/ivl-$f.txt" 2>/dev/null
	cmp -s "$G/ivl/$f.txt" "$T/ivl-$f.txt" || bad "ivl: --dump-ivl examples/$f.obn differs"
done
"$OBV" verify examples/cp/Narrow.cp --stubs tests/cp_real/stubs --dump-ivl >"$T/ivl-Narrow.txt" 2>/dev/null
cmp -s "$G/ivl/Narrow.txt" "$T/ivl-Narrow.txt" || bad "ivl: --dump-ivl examples/cp/Narrow.cp differs"
"$OBV" verify examples/control_flow.obn --smt >"$T/ivl-a.smt2" 2>/dev/null
"$OBV" verify examples/control_flow.obn --smt --no-ivl >"$T/ivl-b.smt2" 2>/dev/null
cmp -s "$T/ivl-a.smt2" "$T/ivl-b.smt2" || bad "ivl: --no-ivl queries differ (full check: scripts/ivl_agree.sh)"
echo "done"

# --- TASK.md 13.6, этап 3: движок WP (--ivl-wp) против символьного исполнения на части корпуса --
# (весь корпус и таблица времени: scripts/ivl_wp.sh без аргументов)
section "ivl-wp"
scripts/ivl_wp.sh examples/arrays.obn examples/bad.obn examples/control_flow.obn examples/loop.obn examples/calls.obn \
	examples/ring.obn examples/owned_ring.obn "examples/cp/Narrow.cp|--stubs $ROOT/tests/cp_real/stubs" \
	"tests/frames/modifies_bad.obn|" >"$T/ivl-wp.log" 2>&1 || { cat "$T/ivl-wp.log"; bad "ivl-wp: verdicts differ from the symbolic engine"; }
tail -1 "$T/ivl-wp.log"

# --- TASK.md 13.6, этап 4: --safety через WP (по умолчанию) против запросов по обязательствам (--no-ivl-wp) ---
# (корпус ворот и выборка active_bb: scripts/safety_wp.sh без аргументов, SAFETY_WP_BB=список)
section "safety-wp"
scripts/safety_wp.sh "tests/safety/S.obn|--show-proved" "examples/formal/Pixels.cp|--keep-going" "tests/cp_real/CasStore.cp|--stubs $ROOT/tests/cp_real/stubs --keep-going" \
	"tests/frames/alias/VarAlias.cp|--keep-going" "tests/formal_rng/More.cp|--keep-going" >"$T/safety-wp.log" 2>&1 \
	|| { cat "$T/safety-wp.log"; bad "safety-wp: --safety verdicts with WP differ from per-obligation queries"; }
tail -1 "$T/safety-wp.log"
"$OBV" verify examples/formal/Pixels.cp --safety --trace-work 2>&1 | grep -q ' wp 9 tried, 9 proved$' || bad "safety-wp: Pixels: WP not tried/proved for 9 procedures"

# --- TASK.md 13.6, этап 4: --lean-wp — WP процедуры как теорема Lean (перевод без Lean — эталон; с Lean — 2 доказаны) ---
section "lean-wp"
OBV_LEAN=none "$OBV" verify tests/lean_wp/Wp.obn --lean-wp >"$T/lean-wp.txt" 2>/dev/null; rc=$?
[ $rc -eq 1 ] || bad "lean-wp: exit without Lean $rc != 1"
cmp -s "$G/lean_wp/Wp.txt" "$T/lean-wp.txt" || bad "lean-wp: theorems of tests/lean_wp/Wp.obn differ"
LWP="${OBV_LEAN:-}"
if [ -z "$LWP" ]; then
	if command -v lean >/dev/null 2>&1; then LWP="$(command -v lean)"; elif [ -x "$HOME/.elan/bin/lean" ]; then LWP="$HOME/.elan/bin/lean"; fi
fi
[ "$LWP" = none ] && LWP=""
if [ -n "$LWP" ]; then
	"$OBV" verify tests/lean_wp/Wp.obn --lean-wp >"$T/lean-wp-run.txt" 2>/dev/null
	[ "$(grep -c '^-- procedure [A-Za-z]*: proved by Lean' "$T/lean-wp-run.txt")" = 2 ] || bad "lean-wp: Abs and Fill not proved by Lean"
	grep -q '^-- procedure Square: not proved by Lean' "$T/lean-wp-run.txt" || bad "lean-wp: Square (nonlinear) not reported unproved"
	grep -q '^  intros; omega$' "$T/lean-wp-run.txt" || bad "lean-wp: tactic not printed"
	echo "lean: ok"
else
	echo "lean: SKIP (no lean)"
fi

# --- TASK.md 14.1: сертификаты Фаркаша, проверка на CP (--certify-lin) ----------
section "farkas"
for f in arrays loop control_flow ring; do
	"$OBV" verify "examples/$f.obn" --certify-lin 2>/dev/null | grep -E '"label"|"check"|"certify_lin"' >"$T/farkas-$f.txt"
	cmp -s "$G/farkas/$f.txt" "$T/farkas-$f.txt" || bad "farkas: verify --certify-lin examples/$f.obn differs"
done
"$OBV" verify tests/cp_real/CryptoBase64.cp --stubs tests/cp_real/stubs --safety --keep-going --certify-lin 2>/dev/null \
	| grep -E '^Certify-lin:|^Total' >"$T/farkas-base64.txt"
cmp -s "$G/farkas/CryptoBase64.safety.txt" "$T/farkas-base64.txt" || bad "farkas: --safety --certify-lin tests/cp_real/CryptoBase64.cp differs"
# --- TASK.md 14.5: отчёт доверия (--trust-report без cvc5: только Фаркаш и ядро CP) -----------------------
section "trust"
TG='"label"|"proved_by"|"checked_by"|^  "[a-z0-9_]*": [0-9tf]'
for f in arrays lean/count_lemma; do
	b="$(basename "$f")"
	OBV_TRUST_ALETHE=0 "$OBV" verify "examples/$f.obn" --trust-report 2>/dev/null | grep -E "$TG" >"$T/trust-$b.txt"
	cmp -s "$G/trust/$b.txt" "$T/trust-$b.txt" || bad "trust: verify --trust-report examples/$f.obn differs"
done
OBV_TRUST_ALETHE=0 "$OBV" verify tests/cp_real/CryptoBase64.cp --stubs tests/cp_real/stubs --safety --keep-going --trust-report 2>/dev/null \
	| grep -E '^Trust:|^Total' >"$T/trust-base64.txt"
cmp -s "$G/trust/CryptoBase64.safety.txt" "$T/trust-base64.txt" || bad "trust: --safety --trust-report tests/cp_real/CryptoBase64.cp differs"
# --- typestate каркаса BlackBox (TASK.md 16.6 этап 1, docs/findings/bbfw_typestate.md): спецификация заглушек
# (призрачные счётчики скриптов/модификаций, протокол Stores.Reader/Writer) и проверка баланса в копии клиента;
# уменьшенный самодостаточный тест без active_bb ------------------------------------------------------------------
section "bbfw-typestate"
B=tests/golden/bbfw
# specstubs.py / instrument.py (Python) сгенерировали tests/golden/bbfw/spec и BbfwClient.cp; ворота их не запускают
"$OBV" verify "$B/BbfwClient.cp" --dialect cp --stubs "$B/spec" --safety --keep-going >"$T/bbfw-out.txt" 2>&1; echo "$?" >>"$T/bbfw-out.txt"
cmp -s "$B/BbfwClient.txt" "$T/bbfw-out.txt" || bad "bbfw-typestate: verify BbfwClient differs"
grep -q "^Total: 46 proved, 8 failed, 0 unknown" "$T/bbfw-out.txt" || bad "bbfw-typestate: expected 46 proved, 8 failed, 0 unknown"
for p in Balanced Nested BranchBegin CallInside ReadConnected WriteConnected; do
	awk -v p="  $p" '$0==p{f=1;next} /^  [A-Z]/{f=0} f&&/FAIL|UNKNOWN/{print}' "$T/bbfw-out.txt" | grep -q . && bad "bbfw-typestate: $p not proved"
done
echo "done"

# --- каркас BlackBox, этап 3 (TASK.md 16.6, docs/findings/bbfw_undo.md): Do; Do = тождество для копий операций
# TextModels/FormModels/StdDocuments/StdLinks, Undo; Redo у копии StdSequencer (и находка: грязность после отмены за
# точку сохранения), протокол сообщений свойств StdLinks (опрос не меняет вид, установка — одной отменяемой операцией)
section "bbfw-undo"
U=tests/golden/bbfw/undo
bbfw_proc() {	# файл вывода, процедура, ожидание: ok (ни FAIL, ни UNKNOWN) | fail (есть FAIL)
	local r; r=$(awk -v p="  $2" '$0==p{f=1;next} /^  [A-Za-z]/{f=0} f&&/FAIL|UNKNOWN/{print}' "$1")
	if [ "$3" = ok ]; then [ -z "$r" ] || bad "bbfw: $2 not proved"; else echo "$r" | grep -q FAIL || bad "bbfw: $2 expected FAIL"; fi
}
for m in BbfwUndo BbfwSeq BbfwProps; do
	"$OBV" verify "tests/bbfw/undo/$m.cp" --dialect cp --safety --keep-going >"$T/bbfw-$m.txt" 2>&1; echo "$?" >>"$T/bbfw-$m.txt"
	cmp -s "$U/$m.txt" "$T/bbfw-$m.txt" || bad "bbfw-undo: verify $m differs"
done
for p in ResizeViewTwice TReplaceViewTwice ResizeTwice FReplaceViewTwice SetRectTwice SetPageTwice DReplaceViewTwice LinkTwice TargetTwice; do
	bbfw_proc "$T/bbfw-BbfwUndo.txt" "$p" ok
done
bbfw_proc "$T/bbfw-BbfwUndo.txt" BadResizeTwice fail
grep -q "^Total: 418 proved, 1 failed, 0 unknown" "$T/bbfw-BbfwUndo.txt" || bad "bbfw-undo: BbfwUndo totals"
for p in PollKeeps SetUndo PollSet; do bbfw_proc "$T/bbfw-BbfwProps.txt" "$p" ok; done
bbfw_proc "$T/bbfw-BbfwProps.txt" SetDirectUndo fail
grep -q "^Total: 437 proved, 1 failed, 0 unknown" "$T/bbfw-BbfwProps.txt" || bad "bbfw-undo: BbfwProps totals"
# UndoRedo/RedoUndo: только незавершаемость циклов стека (ацикличность списков не выражена); находка — FAIL
for p in UndoRedo RedoUndo; do
	awk -v p="  $p" '$0==p{f=1;next} /^  [A-Za-z]/{f=0} f&&/FAIL|UNKNOWN/{print}' "$T/bbfw-BbfwSeq.txt" | grep -v "loop termination" | grep -q . && bad "bbfw-undo: $p not proved"
done
for p in UndoPastSave RedoToSave; do bbfw_proc "$T/bbfw-BbfwSeq.txt" "$p" fail; done
echo "done"

# --- каркас BlackBox, этап 4 (TASK.md 16.6, docs/findings/bbfw_structure.md): структура документа как владение —
# View линеен, владельцы — слоты контекстов (FormModels/StdDocuments/TextModels) и состояние отмены ReplaceViewOp
section "bbfw-structure"
O=tests/golden/bbfw/own
for m in BbfwOwn BbfwOwnCanon; do
	"$OBV" verify "tests/bbfw/own/$m.cp" --dialect cp --safety --keep-going >"$T/bbfw-$m.txt" 2>&1; echo "$?" >>"$T/bbfw-$m.txt"
	cmp -s "$O/$m.txt" "$T/bbfw-$m.txt" || bad "bbfw-structure: verify $m differs"
done
for p in View_InitContext NewContext Insert FReplaceViewOp_Do DReplaceViewOp_Do ReplaceView InsertOnce; do
	bbfw_proc "$T/bbfw-BbfwOwnCanon.txt" "$p" ok
done
for p in InsertTwice ReplaceKeep SwapAlias; do bbfw_proc "$T/bbfw-BbfwOwnCanon.txt" "$p" fail; done
# дословные копии: обмен через локальную и использование после перемещения — артефакты правил (4 FAIL владения)
[ "$(grep -c 'FAIL .*ownership:' "$T/bbfw-BbfwOwn.txt")" = 4 ] || bad "bbfw-structure: BbfwOwn expected 4 ownership FAIL"
echo "done"

# --- каркас BlackBox, этап 5 (TASK.md 16.6, docs/findings/bbfw_stores.md): Internalize(Externalize(a)) = a для копии
# TextModels.Attributes над призрачным потоком (находка: WriteXString теряет символы > 0FFX) и жизненный цикл
# Views.Frame в спецификации заглушек (поле obvOpen, specstubs.py patch_frame)
section "bbfw-stores"
"$OBV" verify tests/bbfw/store/BbfwStore.cp --dialect cp --safety --keep-going --unroll 4 >"$T/bbfw-BbfwStore.txt" 2>&1; echo "$?" >>"$T/bbfw-BbfwStore.txt"
cmp -s tests/golden/bbfw/store/BbfwStore.txt "$T/bbfw-BbfwStore.txt" || bad "bbfw-stores: verify BbfwStore differs"
awk '$0=="  RoundTrip"{f=1;next} /^  [A-Za-z]/{f=0} f&&/FAIL|UNKNOWN/{print}' "$T/bbfw-BbfwStore.txt" | grep -v "loop termination" | grep -q . && bad "bbfw-stores: RoundTrip not proved"
bbfw_proc "$T/bbfw-BbfwStore.txt" RoundTripWide fail
"$OBV" verify tests/bbfw/BbfwFrame.cp --dialect cp --stubs tests/golden/bbfw/spec --safety --keep-going >"$T/bbfw-BbfwFrame.txt" 2>&1; echo "$?" >>"$T/bbfw-BbfwFrame.txt"
cmp -s tests/golden/bbfw/BbfwFrame.txt "$T/bbfw-BbfwFrame.txt" || bad "bbfw-stores: verify BbfwFrame differs"
for p in V_Restore Child Forward Root RemoveOther; do bbfw_proc "$T/bbfw-BbfwFrame.txt" "$p" ok; done
for p in UseRemoved Unknown; do bbfw_proc "$T/bbfw-BbfwFrame.txt" "$p" fail; done
grep -q "^Total: 20 proved, 2 failed, 0 unknown" "$T/bbfw-BbfwFrame.txt" || bad "bbfw-stores: BbfwFrame totals"
echo "done"

# --- команды CLI ----------------------------------------------------------------
section "CLI"
expect_rc() { local want="$1"; shift; "$@" >"$T/cli.out" 2>"$T/cli.err"; local rc=$?; [ "$rc" = "$want" ] || bad "rc $rc != $want: $*"; }
expect_rc 1 "$OBV" run ObvRun.Fail
expect_rc 70 "$OBV" run ObvRun.Trap
expect_rc 70 "$OBV" run NoSuchModule.Cmd
expect_rc 1 "$OBV" --z3=/nonexistent/z3 z3
expect_rc 0 "$OBV" z3; grep -q "z3: sat" "$T/cli.out" || bad "z3 smoke"
expect_rc 0 "$OBV" print examples/loop.obn; cmp -s "$T/cli.out" "$G/print/examples__loop.txt" || bad "print examples/loop.obn"
expect_rc 1 "$OBV" print tests/parse_bad/unknown_tag.obn
grep -q "^tests/parse_bad/unknown_tag.obn:3:22: error: unknown ASSERT role tag" "$T/cli.err" || bad "print error format"
expect_rc 2 "$OBV" instrument tests/instrument/open_array.obn
[ "$(cat "$T/cli.err")" = "tests/instrument/open_array.obn:4:14: error: cannot snapshot an old expression of open-array type" ] || bad "instrument error format"
expect_rc 0 "$OBV" check examples/loop.obn; cmp -s "$T/cli.out" "$G/semantics/examples__loop.txt" || bad "check examples/loop.obn"
expect_rc 1 "$OBV" check tests/sema_bad/duplicate_decl.obn
[ "$(cat "$T/cli.err")" = "tests/sema_bad/duplicate_decl.obn:3:5: error: duplicate declaration of 'n' in this scope" ] || bad "check error format"
expect_rc 0 "$OBV" verify examples/loop.obn; cmp -s "$T/cli.out" "$G/examples__loop.json" || bad "verify examples/loop.obn"
expect_rc 0 "$OBV" verify examples/pure/loop.obn --pure; cmp -s "$T/cli.out" "$G/pure__loop.json" || bad "verify --pure"
expect_rc 2 "$OBV" verify tests/sema_bad/duplicate_decl.obn
expect_rc 2 "$OBV" verify examples/loop.obn --bitvec --safety
echo "done"

# --- OBNC ---------------------------------------------------------------------
section "OBNC (scripts/check_obnc.sh)"
if [ -n "${OBV_GATE_SKIP_OBNC:-}" ]; then echo "SKIP (OBV_GATE_SKIP_OBNC)"
else "$ROOT/scripts/check_obnc.sh" >"$T/obnc.log" 2>&1 || { cat "$T/obnc.log"; bad "check_obnc"; }
	echo "$(grep -c '^PASS' "$T/obnc.log") PASS, $(grep -c '^FAIL' "$T/obnc.log") FAIL"
	# Formal в o7 (TASK.md 15): при check = FALSE OBNC выдаёт if (0) { ... } — кода контрактов нет
	R7="$T/formal_o7_obnc"; mkdir -p "$R7"; cp examples/formal/Formal.obn examples/formal/FormalPolicy.obn "$R7/"
	(
		if [ -f "$HOME/.local/include/gc.h" ]; then
			export CFLAGS="${CFLAGS:-} -I$HOME/.local/include" LDFLAGS="${LDFLAGS:-} -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"
		fi
		cd "$R7" && "${OBNC:-$(command -v obnc || echo "$HOME/.local/bin/obnc")}" FormalPolicy.obn >build.log 2>&1
	) || { cat "$R7/build.log"; bad "formal-o7: obnc build"; }
	if [ "$(grep -c 'if (0) {' "$R7/.obnc/FormalPolicy.c" 2>/dev/null)" -ge 4 ] && ! grep -aqE 'Formal__(Requires|Ensures|Modifies|NoCallback|ModuleInv|Range|DefaultModifies)_' "$R7/.obnc/FormalPolicy.o" 2>/dev/null; then
		echo "formal-o7: IF Formal.check -> if (0), no Formal calls in object code"
	else bad "formal-o7: Formal blocks are not dead code in OBNC output"; fi
	# instrument + OBNC: сгенерированные процедуры спецфункций исполняются (TASK.md 10.7);
	# huffman проходит, huffman_bad падает на ASSERT ensures #1 в BlCount (b = 0, есть длина 0)
	R="$T/instr_run"; mkdir -p "$R"
	"$OBV" instrument examples/rattle/huffman.obn -o "$R/Huffman.obn" >/dev/null 2>&1 || bad "instrument huffman"
	"$OBV" instrument examples/rattle/huffman_bad.obn -o "$R/HuffmanBad.obn" >/dev/null 2>&1 || bad "instrument huffman_bad"
	cat >"$R/Drv.obn" <<-'EOF'
	MODULE Drv;
	IMPORT Out, Huffman, HuffmanBad;
	VAR ls: ARRAY 8 OF INTEGER; i: INTEGER;
	BEGIN
	  ls[0] := 3; ls[1] := 3; ls[2] := 3; ls[3] := 3; ls[4] := 3; ls[5] := 2; ls[6] := 4; ls[7] := 0;
	  FOR i := 0 TO 4 DO Out.Int(Huffman.NextCode(ls, i), 0); Out.Char(" ") END; Out.Ln;
	  FOR i := 0 TO 6 DO Out.Int(Huffman.CodeOf(ls, i), 0); Out.Char(" ") END; Out.Ln;
	  FOR i := 0 TO 3 DO Out.Int(Huffman.WordBit(ls, 6, i), 0) END; Out.Char(" ");
	  Out.Int(Huffman.Symbol(ls, 4, 14), 0); Out.Char(" "); Out.Int(Huffman.Symbol(ls, 4, 15), 0); Out.Char(" ");
	  Out.Int(Huffman.Used(ls), 0); Out.Char(" "); IF Huffman.IsComplete(ls) THEN Out.String("complete") ELSE Out.String("incomplete") END; Out.Ln;
	  Out.Int(HuffmanBad.NextCode(ls, 1), 0); Out.Ln
	END Drv.
	EOF
	(
		if [ -f "$HOME/.local/include/gc.h" ]; then
			export CFLAGS="${CFLAGS:-} -I$HOME/.local/include" LDFLAGS="${LDFLAGS:-} -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"
		fi
		cd "$R" && "${OBNC:-$(command -v obnc || echo "$HOME/.local/bin/obnc")}" Drv.obn >build.log 2>&1
	) || { cat "$R/build.log"; bad "instrument run: obnc build"; }
	(cd "$R" && ./Drv >run.out 2>&1); rc=$?
	# шаг 3 и Крафт (10.4): коды RFC 1951 3.2.2 (2 3 4 5 6 0 14), биты кода символа 6, Symbol, used = 30720 (символ 7 без кода)
	if [ $rc -ne 0 ] && grep -qx "0 0 0 2 14 " "$R/run.out" && grep -qx "2 3 4 5 6 0 14 " "$R/run.out" \
		&& grep -qx "1110 6 -1 30720 incomplete" "$R/run.out" \
		&& grep -q 'assertion failure (HuffmanBad.obn:178)' "$R/run.out"; then echo "instrument run: huffman ok, huffman_bad ASSERT trap"
	else cat "$R/run.out"; bad "instrument run: expected huffman output and HuffmanBad ASSERT trap (rc $rc)"; fi
	# COUNT/PERM в контрактах исполняются процедурами rtCount/rtPerm (TASK.md 10.11): сортировки PermSpec проходят ensures,
	# Swap тоже, Bad (a[0] := a[1]) падает на ASSERT ensures #1; доступ к a, n — процедуры, дописанные к выходу instrument
	R="$T/instr_perm"; mkdir -p "$R"
	"$OBV" instrument tests/wirth_ads/PermSpec.obn -o "$R/PermSpec.obn" >/dev/null 2>&1 || bad "instrument PermSpec"
	sed -i -e '/^BEGIN$/{N;/\nEND PermSpec\.$/d}' -e '/^END PermSpec\.$/d' "$R/PermSpec.obn"
	printf '%s\n' 'PROCEDURE Set*(i, v: INTEGER); BEGIN a[i] := v END Set;' 'PROCEDURE SetN*(k: INTEGER); BEGIN n := k END SetN;' \
		'PROCEDURE Get*(i: INTEGER): INTEGER; RETURN a[i] END Get;' 'END PermSpec.' >>"$R/PermSpec.obn"
	pline="$(grep -n 'ASSERT(rtPerm(a, rtOld1, 0, n))' "$R/PermSpec.obn" | tail -1 | cut -d: -f1)"
	cat >"$R/PDrv.obn" <<-'EOF'
	MODULE PDrv;
	IMPORT Out, PermSpec;
	VAR i: INTEGER;
	PROCEDURE Fill;
	BEGIN PermSpec.SetN(6);
	  PermSpec.Set(0, 5); PermSpec.Set(1, 3); PermSpec.Set(2, 5); PermSpec.Set(3, -1); PermSpec.Set(4, 0); PermSpec.Set(5, 3)
	END Fill;
	PROCEDURE Show;
	BEGIN FOR i := 0 TO 5 DO Out.Int(PermSpec.Get(i), 0); Out.Char(" ") END; Out.Ln
	END Show;
	BEGIN
	  Fill; PermSpec.StraightInsertion; Show;
	  Fill; PermSpec.StraightSelection; Show;
	  Fill; PermSpec.BubbleSort; Show;
	  Fill; PermSpec.Swap(0, 3); Show;
	  Fill; PermSpec.Bad; Show
	END PDrv.
	EOF
	(
		if [ -f "$HOME/.local/include/gc.h" ]; then
			export CFLAGS="${CFLAGS:-} -I$HOME/.local/include" LDFLAGS="${LDFLAGS:-} -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"
		fi
		cd "$R" && "${OBNC:-$(command -v obnc || echo "$HOME/.local/bin/obnc")}" PDrv.obn >build.log 2>&1
	) || { cat "$R/build.log"; bad "instrument perm: obnc build"; }
	(cd "$R" && ./PDrv >run.out 2>&1); rc=$?
	if [ $rc -ne 0 ] && [ "$(grep -cx -- '-1 0 3 3 5 5 ' "$R/run.out")" -eq 3 ] && grep -qx -- '-1 3 5 5 0 3 ' "$R/run.out" \
		&& grep -q "assertion failure (PermSpec.obn:$pline)" "$R/run.out"; then echo "instrument run: PermSpec sorts ok, Bad ASSERT trap (rtPerm)"
	else cat "$R/run.out"; bad "instrument run: expected PermSpec output and Bad ASSERT trap (rc $rc)"; fi
	# --safety: драйвер OBNC собирается с Formal.Perm/Count/AllInt/IteInt в заглушке Formal (Safety.FormalStub, TASK.md 10.11)
	"$OBV" verify tests/wirth_ads/PermSpec.obn --safety >"$R/safety.txt" 2>&1
	if ! grep -q 'DRIVER FAILED' "$R/safety.txt" && [ "$(grep -c 'NOT REPRODUCED' "$R/safety.txt")" -ge 1 ]; then echo "safety: PermSpec OBNC drivers build (Formal.Perm in the stub)"
	else grep -m3 'DRIVER\|NOT REPRO' "$R/safety.txt"; bad "safety: PermSpec confirmation drivers"; fi
fi

section "raft TLA+ (models/raft, TASK.md 18)"
# только если TLC скачан (scripts/fetch_tla.sh -> vendor/tla); короткие конфигурации:
# управляемые свидетели (состав, снимки, старое правило commit), исправленное правило,
# проверка трассы Raft_devSim (принята) и испорченной трассы (отвергнута)
if [ ! -s "$ROOT/vendor/tla/tla2tools.jar" ]; then echo "SKIP raft: TLC is not installed (scripts/fetch_tla.sh)"
else
	TLC_WORKERS=8 "$ROOT/scripts/raft_tlc.sh" MCG_OldCommit MCG_FixedCommit MCG_NoPromotionCommitted \
		MCG_NoCommitAfterPromotion MCG_NoRemovalCommitted MCG_NoCommitAfterInstall >"$T/raft_tlc.log" 2>&1 \
		|| { cat "$T/raft_tlc.log"; bad "raft: guided TLC models"; }
	echo "raft guided: $(grep -c '^PASS' "$T/raft_tlc.log") PASS, $(grep -c '^FAIL' "$T/raft_tlc.log") FAIL"
	"$ROOT/scripts/raft_trace_check.sh" "$ROOT/models/raft/traces/s1" gate_s1 >"$T/raft_tr.log" 2>&1 \
		&& echo "raft trace s1: accepted" || { cat "$T/raft_tr.log"; bad "raft: trace s1 not accepted"; }
	"$ROOT/scripts/raft_trace_check.sh" "$ROOT/models/raft/traces/s1bad" gate_s1bad >"$T/raft_trb.log" 2>&1; rc=$?
	[ $rc -eq 1 ] && echo "raft trace s1bad: rejected" || { cat "$T/raft_trb.log"; bad "raft: tampered trace not rejected (rc $rc)"; }
fi

section "raft inductive invariant (models/raft/inductive: Apalache, TLAPS; TASK.md 18)"
"$ROOT/scripts/raft_apalache.sh" 3 >"$T/raft_apa.log" 2>&1; rc=$?
if [ $rc -eq 2 ]; then cat "$T/raft_apa.log"
elif [ $rc -eq 0 ]; then echo "raft apalache N=3: $(grep -c '^OK' "$T/raft_apa.log") OK"
else cat "$T/raft_apa.log"; bad "raft: Apalache inductive invariant"; fi
# log fragment: initiation, LIndInv => properties, vacuity (consecution per action takes minutes:
# scripts/raft_apalache_log.sh)
"$ROOT/scripts/raft_apalache_log.sh" -j 3 S none >"$T/raft_apalog.log" 2>&1; rc=$?
if [ $rc -eq 2 ]; then cat "$T/raft_apalog.log"
elif [ $rc -eq 0 ]; then echo "raft apalache log fragment: $(grep -c '^OK' "$T/raft_apalog.log") OK"
else cat "$T/raft_apalog.log"; bad "raft: Apalache log fragment (init/props/vacuity)"; fi
RAFT_TLAPS_KEEPFP=1 "$ROOT/scripts/raft_tlaps.sh" >"$T/raft_tlaps.log" 2>&1; rc=$?
if [ $rc -eq 2 ]; then cat "$T/raft_tlaps.log"
elif [ $rc -eq 0 ]; then echo "raft tlaps: $(tr '\n' ' ' <"$T/raft_tlaps.log")"
else cat "$T/raft_tlaps.log"; bad "raft: TLAPS proofs (ElectionSafety, LogMatching, log invariant)"; fi

section "result"
if [ $fail -eq 0 ]; then echo "gate: GREEN"; else echo "gate: RED"; fi
exit $fail
