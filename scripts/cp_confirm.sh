#!/bin/sh
# Подтверждение находок CP в мире BlackBox (ADR 0012, docs/findings/active_bb.md).
#
#   scripts/cp_confirm.sh            # копирует модули в .work/bb, компилирует и зовёт команды-драйверы
#
# Каждая команда — отдельный процесс blackboxInt: трап заканчивает процесс. В выводе по команде:
# «TRAP <текст>» (CONFIRMED) или строки самого драйвера. BB64LIN не меняется: всё в .work/bb.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$ROOT/.work/bb"
[ -x "$WORK/blackboxInt" ] || { echo "cp_confirm: нет $WORK/blackboxInt — bin/obv setup" >&2; exit 2; }
for d in Cas Conf; do mkdir -p "$WORK/$d/Mod" "$WORK/$d/Code" "$WORK/$d/Sym"; done
cp "$ROOT/tests/cp_real/CasChunk.cp" "$WORK/Cas/Mod/Chunk.cp"
cp "$ROOT/tests/cp_real/CasHash.cp" "$WORK/Cas/Mod/Hash.cp"
cp "$ROOT/tests/cp_real/CasStore.cp" "$WORK/Cas/Mod/Store.cp"
cp "$ROOT/tests/cp_real/confirm/ConfCas.cp" "$WORK/Conf/Mod/Cas.cp"
cp "$ROOT/tests/cp_real/confirm/ConfBase64.cp" "$WORK/Conf/Mod/Base64.cp"
cp "$ROOT/tests/cp_real/confirm/ConfStore.cp" "$WORK/Conf/Mod/Store.cp"
# CommV24__Lin из active_bb — под именем ConfV24Lin (мир не меняется: свой CommV24__Lin остаётся)
sed -e '1s/^MODULE CommV24__Lin;/MODULE ConfV24Lin;/' -e 's/^END CommV24__Lin\./END ConfV24Lin./' "$ROOT/tests/cp_real/CommV24__Lin.cp" >"$WORK/Conf/Mod/V24Lin.cp"
cp "$ROOT/tests/cp_real/confirm/ConfV24.cp" "$WORK/Conf/Mod/V24.cp"
cp "$ROOT/tests/cp_real/confirm/ConfFiles.cp" "$WORK/Conf/Mod/Files.cp"
cp "$ROOT/tests/cp_real/confirm/ConfInt.cp" "$WORK/Conf/Mod/Int.cp"
cp "$ROOT/tests/cp_real/confirm/ConfHex.cp" "$WORK/Conf/Mod/Hex.cp"
# ошибка ядра BB64LIN (не active_bb): Kernel.NewBlock ASSERT 22 «sliver», docs/findings/bb_kernel_sliver.md
cp "$ROOT/tests/cp_real/confirm/ConfSliver.cp" "$WORK/Conf/Mod/Sliver.cp"
AB="${ACTIVE_BB:-$ROOT/../active_bb}"
# CommTCP__Lin (находка 8) из active_bb — под именем ConfTCPLin, если дерево есть (только чтение)
TCP=""
if [ -f "$AB/Comm/Mod/TCP__Lin.cp" ]; then
	# мир BlackBox старее active_bb: нет LinLibc.pollfd/poll и метода CommStreams.*.Handle — в копии poll заменён
	# на «готово» (1), методы Handle убраны; ReadBytes/WriteBytes — без правок
	sed -e '1s/^MODULE CommTCP__Lin;/MODULE ConfTCPLin;/' -e 's/^END CommTCP__Lin\./END ConfTCPLin./' \
		-e 's/Libc\.pollfd/PollFd/' -e 's/Libc\.poll(SYSTEM\.ADR(p), 1, 0)/1/' \
		-e '0,/^\tTYPE/s//\tTYPE\n\t\tPollFd = RECORD fd: INTEGER; events, revents: SHORTINT END;/' \
		-e '/^\tPROCEDURE (.: [A-Za-z]*) Handle (): INTEGER;/,/^\tEND Handle;/d' \
		"$AB/Comm/Mod/TCP__Lin.cp" >"$WORK/Conf/Mod/TCPLin.cp"
	cp "$ROOT/tests/cp_real/confirm/ConfTCP.cp" "$WORK/Conf/Mod/TCP.cp"; TCP=" ConfTCPLin ConfTCP"
fi
# CryptoSigState (кандидат, не подтверждён) и его импорты — из active_bb без правок, если дерево есть (ACTIVE_BB, только чтение)
AB="${ACTIVE_BB:-$ROOT/../active_bb}"
CRYPTO=""
if [ -f "$AB/Crypto/Mod/SigState.cp" ]; then
	mkdir -p "$WORK/Crypto/Mod" "$WORK/Crypto/Code" "$WORK/Crypto/Sym"
	for m in MontAsm Arch AosCompat Cnsa Hashes AosRandom AosRealConversions AosStreams OsRandom AosBigNumbers AosBIT Utils SHA256 FileSync SigState; do
		cp "$AB/Crypto/Mod/$m.cp" "$WORK/Crypto/Mod/$m.cp"; CRYPTO="$CRYPTO Crypto$m"
	done
	cp "$ROOT/tests/cp_real/confirm/ConfSigMem.cp" "$WORK/Conf/Mod/SigMem.cp"
	cp "$ROOT/tests/cp_real/confirm/ConfSig.cp" "$WORK/Conf/Mod/Sig.cp"; CRYPTO="$CRYPTO ConfSigMem ConfSig"
	# находка 9: CryptoAosStreams.Writer.Bytes (уже в списке выше) — чтение за концом x
	cp "$ROOT/tests/cp_real/confirm/ConfStreams.cp" "$WORK/Conf/Mod/Streams.cp"; CRYPTO="$CRYPTO ConfStreams"
fi
# находка 10: CryptoTLSPush и его импорты Crypto из active_bb (порядок компиляции); в копии CryptoAosTCP
# ListenerHandle без CommStreams.Listener.Handle (мир BlackBox старее active_bb), остальное без правок
PUSH=""
if [ -f "$AB/Crypto/Mod/TLSPush.cp" ]; then
	mkdir -p "$WORK/Crypto/Mod" "$WORK/Crypto/Code" "$WORK/Crypto/Sym"
	for m in Cnsa MontAsm Arch AosCompat AosRealConversions AosStrings AosIP AosStreams AosCommStreams AosTCP AosFileStreams AosBIT AosClock AosDates Ciphers Hashes HMAC AosRandom OsRandom AosBigNumbers Utils SHA256 Fortuna FortunaRng MD5 SHA1 Base64 ModExp RSA PKCS1 ASN1 EC ECDSA FieldElement Sha512Sse SHA512 Ed25519 PSS KeccakF1600 KeccakSponge MLDSA SLHDSA X509 AosPipes X25519 AES AesNi Gcm ChaCha20 HKDF MLKEM PKCS8 TLS TLSPush; do
		cp "$AB/Crypto/Mod/$m.cp" "$WORK/Crypto/Mod/$m.cp"; PUSH="$PUSH Crypto$m"
	done
	sed -i 's/RETURN c\.l\.Handle()/RETURN -1/' "$WORK/Crypto/Mod/AosTCP.cp"
	cp "$ROOT/tests/cp_real/confirm/ConfTLSPush.cp" "$WORK/Conf/Mod/TLSPush.cp"; PUSH="$PUSH ConfTLSPush"
fi
# охота 2026-12 (docs/findings/blackbox_bugs_hunt_2026-12.md): CryptoOsRandom.Fill и делегат Linux из active_bb
# без правок; SqlDB.LongToString — дословная копия процедуры (DB.cp:245–256) вставляется в драйвер
HUNT=""
if [ -f "$AB/Crypto/Mod/OsRandom__Lin.cp" ]; then
	mkdir -p "$WORK/Crypto/Mod" "$WORK/Crypto/Code" "$WORK/Crypto/Sym"
	for m in MontAsm Arch AosCompat OsRandom__Lin; do cp "$AB/Crypto/Mod/$m.cp" "$WORK/Crypto/Mod/$m.cp"; done
	# OsRandom — из коммита main-obx 88c079e2 (рабочее дерево active_bb может уже нести исправление)
	git -C "$AB" show 88c079e2:Crypto/Mod/OsRandom.cp >"$WORK/Crypto/Mod/OsRandom.cp" 2>/dev/null || cp "$AB/Crypto/Mod/OsRandom.cp" "$WORK/Crypto/Mod/OsRandom.cp"
	cp "$ROOT/tests/cp_real/confirm/ConfOsRnd.cp" "$WORK/Conf/Mod/OsRnd.cp"
	HUNT=" CryptoMontAsm CryptoArch CryptoAosCompat CryptoOsRandom CryptoOsRandom__Lin ConfOsRnd"
fi
cp "$ROOT/tests/cp_real/confirm/ConfSqlLong.cp" "$WORK/Conf/Mod/SqlLong.cp"; HUNT="$HUNT ConfSqlLong"
log="$ROOT/.work/cp-confirm-compile.log"
( cd "$WORK" && printf 'DevCompiler.CompileThis CasChunk CasHash CasStore ConfCas ConfBase64 ConfStore ConfV24Lin ConfV24 ConfFiles ConfInt ConfHex ConfSliver%s%s%s%s\nKernel.Quit(0)\n' "$TCP" "$CRYPTO" "$PUSH" "$HUNT" | ./blackboxInt ) >"$log" 2>&1
if grep -qiE ': error|errors? detected|not found' "$log"; then cat "$log" >&2; exit 1; fi
run() {
	out="$( cd "$WORK" && printf '%s\nKernel.Quit(0)\n' "$1" | ./blackboxInt 2>&1 )"
	trap_line="$(printf '%s\n' "$out" | grep -m1 -A1 'TRAP REPORT - BEGIN' | tail -1)"
	what="$(printf '%s\n' "$out" | grep -m1 -E '^[0-9]+ |TRAP [0-9]|index out of range|ASSERT|precondition|postcondition' )"
	if [ -n "$trap_line" ]; then
		echo "$1: TRAP $(printf '%s\n' "$out" | sed -n '/TRAP REPORT - BEGIN/,/TRAP REPORT - END/p' | sed -n '3p') | $(printf '%s\n' "$out" | sed -n '/TRAP REPORT - BEGIN/,/TRAP REPORT - END/p' | grep -m1 -E '^ ?0: ')"
	else
		printf '%s\n' "$out" | grep -v '^$' | sed "s|^|$1: |"
	fi
}
run ConfCas.ChunkMaxWrap
run ConfCas.HashLenOk
run ConfCas.HashLenWrap
run ConfCas.HashAbc
run ConfBase64.DecodeOk
run ConfBase64.DecodeHigh
run ConfStore.BytesWrap
run ConfStore.RefOk
run ConfStore.RefNoZero
run ConfV24.SendOk
run ConfV24.SendWrap
run ConfV24.SendNeg
run ConfFiles.ReadOk
run ConfFiles.ReadWrap
run ConfInt.Ok
run ConfInt.Min
run ConfHex.Show
run ConfHex.Wrap
run ConfSliver.Ok
run ConfSliver.Sliver
if [ -n "$CRYPTO" ]; then
	run ConfSig.Ok
	run ConfSig.Wrap
	run ConfSig.Big
	run ConfStreams.Ok
	run ConfStreams.Over
fi
if [ -n "$PUSH" ]; then
	run ConfTLSPush.Ok
	run ConfTLSPush.Over
fi
run ConfSqlLong.Ok
run ConfSqlLong.Min
case "$HUNT" in *ConfOsRnd*) run ConfOsRnd.Ok; run ConfOsRnd.Hook; run ConfOsRnd.Wrap;; esac
if [ -n "$TCP" ]; then
	run ConfTCP.ReadOk
	run ConfTCP.ReadWrap
fi
