MODULE ConfCas;
(** Драйверы подтверждения находок docs/findings/active_bb.md в мире BlackBox (.work/bb):
	scripts/cp_confirm.sh копирует tests/cp_real/CasChunk.cp и CasHash.cp в .work/bb/Cas/Mod
	и зовёт команды по одной на процесс. Трап — CONFIRMED. *)

	IMPORT Console, Strings, CasChunk, CasHash;

	PROCEDURE Int (IN label: ARRAY OF CHAR; x: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Int;

	PROCEDURE Fill (VAR d: ARRAY OF BYTE);
		VAR i, x: INTEGER;
	BEGIN
		x := 12345;
		FOR i := 0 TO LEN(d) - 1 DO x := x * 1103515245 + 12345; d[i] := SHORT(SHORT(x DIV 65536 MOD 256 - 128)) END
	END Fill;

	(** CasChunk.Cut: lim := beg + p.max переполняется при p.max около MAX(INTEGER) и beg > 0; цикл не
		выполняется, кусок всегда длины p.min — граница перестаёт зависеть от содержимого. *)
	PROCEDURE ChunkMaxWrap*;
		VAR d: POINTER TO ARRAY OF BYTE; p: CasChunk.Params; e0, e1: INTEGER;
	BEGIN
		NEW(d, 200000); Fill(d);
		p.min := 2048; p.mask := 8191; p.max := MAX(INTEGER);
		e0 := CasChunk.Cut(d, 0, LEN(d), p);
		e1 := CasChunk.Cut(d, 1, LEN(d), p);
		Int("Cut(beg=0, max=MAX(INTEGER)) - beg = ", e0);
		Int("Cut(beg=1, max=MAX(INTEGER)) - beg = ", e1 - 1);
		p.max := 1000000;
		e1 := CasChunk.Cut(d, 1, LEN(d), p);
		Int("Cut(beg=1, max=1000000)       - beg = ", e1 - 1)
	END ChunkMaxWrap;

	(** CasHash.Of: проверка beg + len <= LEN(data) (код 21) переполняется и пропускает len = MAX(INTEGER) *)
	PROCEDURE HashLenWrap*;
		VAR d: ARRAY 16 OF BYTE; id: CasHash.Id;
	BEGIN
		Fill(d);
		CasHash.Of(d, 1, MAX(INTEGER), id);
		Console.WriteStr("no trap"); Console.WriteLn
	END HashLenWrap;

	(** то же со значениями в пределах: ожидаемый трап 21 *)
	PROCEDURE HashLenOk*;
		VAR d: ARRAY 16 OF BYTE; id: CasHash.Id;
	BEGIN
		Fill(d);
		CasHash.Of(d, 1, 16, id);
		Console.WriteStr("no trap"); Console.WriteLn
	END HashLenOk;

	(** CasHash.Compress: сложения INTEGER в раундах (строки 64–83, UNKNOWN «INTEGER overflow» режима безопасности)
		переносятся на любом настоящем входе, и перенос задуман — сложение по модулю 2^32: SHA-256("abc") совпадает с
		вектором NIST FIPS 180-4 ba7816bf…15ad только при переносе (BlackBox не трапит на переполнении INTEGER). *)
	PROCEDURE HashAbc*;
		VAR d: ARRAY 3 OF BYTE; id: CasHash.Id; s: ARRAY 65 OF CHAR;
	BEGIN
		d[0] := 61H; d[1] := 62H; d[2] := 63H;
		CasHash.Of(d, 0, 3, id); CasHash.ToHex(id, s);
		Console.WriteStr("SHA-256(abc) = "); Console.WriteStr(s);
		IF s = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" THEN Console.WriteStr(" = NIST")
		ELSE Console.WriteStr(" # NIST")
		END;
		Console.WriteLn
	END HashAbc;

END ConfCas.
