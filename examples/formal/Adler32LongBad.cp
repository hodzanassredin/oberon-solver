MODULE FormalAdler32LongBad;
(* BROKEN TWIN of Adler32Long.cp: the second sum is reduced MOD (M + 1) at the end of a block. *)
(* TASK.md 10.5: Adler-32 with Rattle's block of 4096 (third_party/adler2) in Component Pascal,
	contracts in the internal DSL Formal. The deferred sums are LONGINT (64-bit), as Rattle's u64.
	CHAR in BlackBox is 16-bit, so the proof covers characters up to 65535 (bytes are a special case):
	inside a block b <= (M - 1) + 4096 * (M - 1 + 65535 * 4096) ~ 1.1 * 10^12, beyond 2^31 - 1 but far
	below 2^63 - 1. The signed 32-bit twin with Block = 4096 (examples/rattle/adler32_block_bad.obn,
	bytes only) already fails: there b + a overflows INTEGER. SA, SB: the recursive specification of
	examples/rattle/adler32.obn (ORD over ARRAY OF CHAR in a specification, TASK.md 10.2/10.5). *)

	IMPORT Formal;

	CONST M = 65521; Block = 4096; MaxCh = 65535;	(* CHAR in BlackBox is 16-bit *)

	(* first sum after the prefix s[0 .. n - 1] *)
	PROCEDURE SA (IN s: ARRAY OF CHAR; n: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(n) END;
		IF (n <= 0) OR (n > LEN(s)) THEN RETURN 1 ELSE RETURN (SA(s, n - 1) + ORD(s[n - 1])) MOD M END
	END SA;

	(* second sum after the prefix s[0 .. n - 1] *)
	PROCEDURE SB (IN s: ARRAY OF CHAR; n: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(n) END;
		IF (n <= 0) OR (n > LEN(s)) THEN RETURN 0 ELSE RETURN (SB(s, n - 1) + SA(s, n)) MOD M END
	END SB;

	PROCEDURE ChecksumBlocked* (IN s: ARRAY OF CHAR; OUT a, b: INTEGER);
		VAR i, start, stop: INTEGER; la, lb: LONGINT;
	BEGIN
		la := 1; lb := 0; i := 0;
		WHILE i < LEN(s) DO
			IF Formal.check THEN
				Formal.Invariant((0 <= i) & (i <= LEN(s)) & (0 <= la) & (la < M) & (0 <= lb) & (lb < M));
				Formal.Invariant((la = SA(s, i)) & (lb = SB(s, i)));
				Formal.Decreases(LEN(s) - i)
			END;
			start := i;
			IF LEN(s) - i < Block THEN stop := LEN(s) ELSE stop := i + Block END;
			WHILE i < stop DO
				IF Formal.check THEN
					Formal.Invariant((start <= i) & (i <= stop) & (stop <= LEN(s)) & (stop - start <= Block));
					Formal.Invariant((0 <= la) & (la <= M - 1 + MaxCh * (i - start)));
					Formal.Invariant((0 <= lb) & (lb <= M - 1 + (i - start) * (M - 1 + MaxCh * Block)));
					Formal.Invariant((la MOD M = SA(s, i)) & (lb MOD M = SB(s, i)));
					Formal.Decreases(stop - i)
				END;
				la := la + ORD(s[i]);
				lb := lb + la;
				INC(i)
			END;
			la := la MOD M;
			lb := lb MOD (M + 1)
		END;
		a := SHORT(la); b := SHORT(lb);
		IF Formal.check THEN
			Formal.Ensures((a = SA(s, LEN(s))) & (b = SB(s, LEN(s))));
			Formal.Ensures((0 <= a) & (a < M) & (0 <= b) & (b < M))
		END
	END ChecksumBlocked;

END FormalAdler32LongBad.
