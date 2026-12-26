#!/bin/sh
# Подготовка мира BlackBox для порта (ADR docs/adr/0001-runtime.md).
#
#   scripts/bb_setup.sh            # копирует BB64LIN в .work/bb (один раз), линкует bb/* и компилирует
#   scripts/bb_setup.sh --force    # пересоздать .work/bb с нуля
#
# Env: OBV_BB64 — исходное дерево BB64LIN (только чтение, не меняется).
# Подсистемы из bb/ (Json, Unit, Obv, Obv_dev) подключаются символическими
# ссылками на каталоги Mod, Code/Sym у каждой свои внутри .work/bb.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${OBV_BB64:-$HOME/.var/app/org.telegram.desktop/data/TelegramDesktop/tdata/temp_data/BB64LIN261221}"
WORK="$ROOT/.work/bb"

if [ "${1:-}" = "--force" ]; then rm -rf "$WORK"; fi
if [ ! -x "$WORK/blackboxInt" ]; then
	[ -d "$SRC" ] || { echo "bb_setup: нет дерева BB64LIN: $SRC (задайте OBV_BB64)" >&2; exit 2; }
	mkdir -p "$ROOT/.work"
	rm -rf "$WORK"
	cp -r "$SRC" "$WORK"
	chmod -R u+w "$WORK"
	chmod +x "$WORK/blackbox" "$WORK/blackboxInt"
fi

for d in "$ROOT"/bb/*/; do
	sub="$(basename "$d")"
	mkdir -p "$WORK/$sub/Code" "$WORK/$sub/Sym"
	ln -sfn "$ROOT/bb/$sub/Mod" "$WORK/$sub/Mod"
	# Rsrc копируется: тесты пишут рядом с образцами, репозиторий не трогаем
	if [ -d "$ROOT/bb/$sub/Rsrc" ]; then rm -rf "$WORK/$sub/Rsrc"; cp -r "$ROOT/bb/$sub/Rsrc" "$WORK/$sub/Rsrc"; fi
done

# Порядок важен: импортируемые раньше импортирующих.
MODS="${OBV_MODS:-JsonBase JsonNative JsonDom JsonWrite UnitAssert UnitRunner ObvLibc ObvBuf ObvMap ObvProc ObvJsonIo ObvRun ObvStr ObvErrors ObvAst ObvModInv ObvO7Scan ObvRoles ObvRolesCP ObvCpLower ObvFormal ObvO7Parse ObvPrinter ObvTypes ObvScopes ObvSemCore ObvStubs ObvHelpers ObvSema ObvSemDump ObvPure ObvInstrument ObvSexp ObvSmt ObvJson ObvSha256 ObvFol ObvProof ObvKernel ObvProofJson ObvOracle ObvPacket ObvAgent ObvEngine ObvSmtFol ObvSpecFol ObvIvl ObvVc ObvLean ObvFolLean ObvSafety ObvProveCli ObvBig ObvFarkas ObvFarkasFind ObvMigrate ObvLemmaKernel ObvLemmaProve ObvAlethe ObvCertify ObvCli ObvStubGen ObvTla Obv_devBuf Obv_devMap Obv_devProc Obv_devJson Obv_devFront Obv_devSema Obv_devVc Obv_devProof Obv_devBig Obv_devFarkas Obv_devLemma Obv_devAlethe Obv_devGolden Obv_devMain}"
log="$ROOT/.work/bb-compile.log"
( cd "$WORK" && printf 'DevCompiler.CompileThis %s\nKernel.Quit(0)\n' "$MODS" | ./blackboxInt ) >"$log" 2>&1 || true
if grep -qiE ': error|errors? detected|not found|incompatible' "$log"; then
	echo "bb_setup: ошибки компиляции, см. $log" >&2
	grep -iE -B1 ': error|detected|not found' "$log" | head -40 >&2
	exit 1
fi
echo "bb_setup: готово, мир в $WORK"
