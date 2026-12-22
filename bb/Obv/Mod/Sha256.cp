MODULE ObvSha256;
(** SHA-256 (FIPS 180-4) для ключей кэша лемм: hashlib.sha256(text.encode("utf-8")).hexdigest()
	(proof_engine.packet_key, имена cached_<12 hex>). Слова — INTEGER, сложение по модулю 2^32
	через LONGINT, битовые операции через SET. *)

	IMPORT S := SYSTEM, ObvStr, ObvBuf;

	VAR
		k: ARRAY 64 OF INTEGER;

	PROCEDURE Add (a, b: INTEGER): INTEGER;
		VAR r: LONGINT;
	BEGIN
		r := (a MOD 100000000L + b MOD 100000000L) MOD 100000000L;
		IF r >= 80000000L THEN r := r - 100000000L END;
		RETURN SHORT(r)
	END Add;

	PROCEDURE Rotr (x, n: INTEGER): INTEGER;
	BEGIN
		RETURN S.ROT(x, 32 - n)
	END Rotr;

	PROCEDURE Shr (x, n: INTEGER): INTEGER;
	BEGIN
		RETURN S.LSH(x, -n)
	END Shr;

	PROCEDURE Xor (a, b: INTEGER): INTEGER;
	BEGIN
		RETURN ORD(BITS(a) / BITS(b))
	END Xor;

	PROCEDURE AndB (a, b: INTEGER): INTEGER;
	BEGIN
		RETURN ORD(BITS(a) * BITS(b))
	END AndB;

	PROCEDURE NotB (a: INTEGER): INTEGER;
	BEGIN
		RETURN ORD(-BITS(a))
	END NotB;

	PROCEDURE ToByte (x: INTEGER): BYTE;
	BEGIN
		x := x MOD 256; IF x >= 128 THEN x := x - 256 END;
		RETURN SHORT(SHORT(x))
	END ToByte;

	PROCEDURE W (x: LONGINT): INTEGER;
	BEGIN
		x := x MOD 100000000L; IF x >= 80000000L THEN x := x - 100000000L END;
		RETURN SHORT(x)
	END W;

	PROCEDURE Block (VAR h: ARRAY OF INTEGER; IN m: ARRAY OF BYTE; off: INTEGER);
		VAR w: ARRAY 64 OF INTEGER; i, a, b, c, d, e, f, g, hh, s0, s1, t1, t2, ch, maj: INTEGER;
	BEGIN
		FOR i := 0 TO 15 DO
			w[i] := ORD(BITS(S.LSH(m[off + 4 * i] MOD 256, 24)) + BITS(S.LSH(m[off + 4 * i + 1] MOD 256, 16))
				+ BITS(S.LSH(m[off + 4 * i + 2] MOD 256, 8)) + BITS(m[off + 4 * i + 3] MOD 256))
		END;
		FOR i := 16 TO 63 DO
			s0 := Xor(Xor(Rotr(w[i - 15], 7), Rotr(w[i - 15], 18)), Shr(w[i - 15], 3));
			s1 := Xor(Xor(Rotr(w[i - 2], 17), Rotr(w[i - 2], 19)), Shr(w[i - 2], 10));
			w[i] := Add(Add(w[i - 16], s0), Add(w[i - 7], s1))
		END;
		a := h[0]; b := h[1]; c := h[2]; d := h[3]; e := h[4]; f := h[5]; g := h[6]; hh := h[7];
		FOR i := 0 TO 63 DO
			s1 := Xor(Xor(Rotr(e, 6), Rotr(e, 11)), Rotr(e, 25));
			ch := Xor(AndB(e, f), AndB(NotB(e), g));
			t1 := Add(Add(Add(hh, s1), Add(ch, k[i])), w[i]);
			s0 := Xor(Xor(Rotr(a, 2), Rotr(a, 13)), Rotr(a, 22));
			maj := Xor(Xor(AndB(a, b), AndB(a, c)), AndB(b, c));
			t2 := Add(s0, maj);
			hh := g; g := f; f := e; e := Add(d, t1); d := c; c := b; b := a; a := Add(t1, t2)
		END;
		h[0] := Add(h[0], a); h[1] := Add(h[1], b); h[2] := Add(h[2], c); h[3] := Add(h[3], d);
		h[4] := Add(h[4], e); h[5] := Add(h[5], f); h[6] := Add(h[6], g); h[7] := Add(h[7], hh)
	END Block;

	PROCEDURE HexDigest* (data: ObvBuf.Buffer): ObvStr.Str;
	(** hexdigest() байтов data *)
		VAR h: ARRAY 8 OF INTEGER; m: POINTER TO ARRAY OF BYTE; n, total, i: INTEGER; bits: LONGINT;
			b: ObvStr.Builder;
	BEGIN
		h[0] := W(06A09E667L); h[1] := W(0BB67AE85L); h[2] := W(03C6EF372L); h[3] := W(0A54FF53AL);
		h[4] := W(0510E527FL); h[5] := W(09B05688CL); h[6] := W(01F83D9ABL); h[7] := W(05BE0CD19L);
		n := data.len;
		total := (n + 9 + 63) DIV 64 * 64;
		NEW(m, total);
		FOR i := 0 TO n - 1 DO m[i] := ToByte(ORD(data.data[i])) END;
		m[n] := -128;
		bits := LONG(n) * 8;
		FOR i := 0 TO 7 DO
			m[total - 1 - i] := ToByte(SHORT(bits MOD 256)); bits := bits DIV 256
		END;
		i := 0;
		WHILE i < total DO Block(h, m, i); INC(i, 64) END;
		b := ObvStr.NewBuilder();
		FOR i := 0 TO 7 DO b.Hex(h[i] MOD 100000000L, TRUE, 8) END;
		RETURN b.Done()
	END HexDigest;

	PROCEDURE OfString* (IN s: ARRAY OF CHAR): ObvStr.Str;
	(** sha256(s.encode("utf-8")).hexdigest() для строк BMP *)
		VAR buf: ObvBuf.Buffer;
	BEGIN
		buf := ObvBuf.New(); buf.AddString(s);
		RETURN HexDigest(buf)
	END OfString;

	PROCEDURE Init;
		VAR t: ARRAY 64 OF LONGINT; i: INTEGER;
	BEGIN
		t[0] := 0428A2F98L; t[1] := 071374491L; t[2] := 0B5C0FBCFL; t[3] := 0E9B5DBA5L;
		t[4] := 03956C25BL; t[5] := 059F111F1L; t[6] := 0923F82A4L; t[7] := 0AB1C5ED5L;
		t[8] := 0D807AA98L; t[9] := 012835B01L; t[10] := 0243185BEL; t[11] := 0550C7DC3L;
		t[12] := 072BE5D74L; t[13] := 080DEB1FEL; t[14] := 09BDC06A7L; t[15] := 0C19BF174L;
		t[16] := 0E49B69C1L; t[17] := 0EFBE4786L; t[18] := 00FC19DC6L; t[19] := 0240CA1CCL;
		t[20] := 02DE92C6FL; t[21] := 04A7484AAL; t[22] := 05CB0A9DCL; t[23] := 076F988DAL;
		t[24] := 0983E5152L; t[25] := 0A831C66DL; t[26] := 0B00327C8L; t[27] := 0BF597FC7L;
		t[28] := 0C6E00BF3L; t[29] := 0D5A79147L; t[30] := 006CA6351L; t[31] := 014292967L;
		t[32] := 027B70A85L; t[33] := 02E1B2138L; t[34] := 04D2C6DFCL; t[35] := 053380D13L;
		t[36] := 0650A7354L; t[37] := 0766A0ABBL; t[38] := 081C2C92EL; t[39] := 092722C85L;
		t[40] := 0A2BFE8A1L; t[41] := 0A81A664BL; t[42] := 0C24B8B70L; t[43] := 0C76C51A3L;
		t[44] := 0D192E819L; t[45] := 0D6990624L; t[46] := 0F40E3585L; t[47] := 0106AA070L;
		t[48] := 019A4C116L; t[49] := 01E376C08L; t[50] := 02748774CL; t[51] := 034B0BCB5L;
		t[52] := 0391C0CB3L; t[53] := 04ED8AA4AL; t[54] := 05B9CCA4FL; t[55] := 0682E6FF3L;
		t[56] := 0748F82EEL; t[57] := 078A5636FL; t[58] := 084C87814L; t[59] := 08CC70208L;
		t[60] := 090BEFFFAL; t[61] := 0A4506CEBL; t[62] := 0BEF9A3F7L; t[63] := 0C67178F2L;
		FOR i := 0 TO 63 DO k[i] := W(t[i]) END
	END Init;

BEGIN
	Init
END ObvSha256.
