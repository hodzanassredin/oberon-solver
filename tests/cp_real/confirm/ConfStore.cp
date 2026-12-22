MODULE ConfStore;
(** Драйвер подтверждения находки CasStore (docs/findings/active_bb.md) в мире BlackBox (.work/bb):
	scripts/cp_confirm.sh копирует tests/cp_real/CasStore.cp и CasHash.cp в .work/bb/Cas/Mod. *)

	IMPORT Console, Strings, CasHash, CasStore;

	PROCEDURE Int (IN label: ARRAY OF CHAR; x: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Int;

	(** Mem.Put: INC(m.bytes, len) без проверки — после 2^31 байт разных блоков счётчик bytes
		(«их общий размер») переносится в отрицательное. Два блока по 1 100 000 000 байт (≈ 3,3 ГБ памяти). *)
	PROCEDURE BytesWrap*;
		CONST n = 1100000000;
		VAR d: POINTER TO ARRAY OF BYTE; m: CasStore.Mem; id: CasHash.Id; res: INTEGER;
	BEGIN
		NEW(d, n); m := CasStore.NewMem();
		m.Put(d, n, id, res); Int("after block 1: bytes = ", m.bytes);
		d[0] := 1;
		m.Put(d, n, id, res); Int("after block 2: blocks = ", m.blocks); Int("after block 2: bytes = ", m.bytes)
	END BytesWrap;

END ConfStore.
