MODULE Obv_devGolden;
(** Сверка с замороженными эталонами без Python (M9, ADR 0011): правило
	golden_matches из scripts/golden.py (ADR 0004) — равенство, кроме ячеек
	"unknown-or-failed", которые принимают unknown и failed.

		Obv_devGolden.Match MODE KEY WANT GOT

	MODE:
		json — GOT — JSON ObvCli.Verify, сравнение целиком;
		bbcase — то же, flags берутся из WANT (tests/golden/bb_cases);
		proof — GOT — JSON ObvCli.Verify --reasons, строки
			{line, col, label, status, engine} (engine_reason, proof_matches);
		safety — GOT — текстовый отчёт --safety (parse_safety); file, flags
			и exit берутся из WANT.
	Печатает «ok   KEY» или «DIFF KEY: ...»; при расхождении статус 1. *)

	IMPORT Console, ObvStr, ObvBuf, ObvJsonIo, ObvRun, J := ObvJson, DevCommanders, TextModels;

	CONST loose = "unknown-or-failed";

	TYPE Str = ObvStr.Str;

	PROCEDURE GetPar (OUT s: ARRAY OF CHAR);
		VAR p: DevCommanders.Par; rd: TextModels.Reader; n: INTEGER;
	BEGIN
		s := ""; p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); n := 0; rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) & (n < LEN(s) - 1) DO
				s[n] := rd.char; INC(n); rd.Read
			END;
			s[n] := 0X
		END
	END GetPar;

	PROCEDURE Token (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT t: ARRAY OF CHAR);
		VAR n: INTEGER;
	BEGIN
		WHILE (s[i] = " ") OR (s[i] = 9X) DO INC(i) END;
		n := 0;
		WHILE (s[i] > " ") & (n < LEN(t) - 1) DO t[n] := s[i]; INC(n); INC(i) END;
		t[n] := 0X
	END Token;

	PROCEDURE ReadText (IN path: ARRAY OF CHAR): Str;
		VAR raw: ObvBuf.Buffer;
	BEGIN
		raw := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(path, raw) THEN RETURN NIL END;
		RETURN ObvStr.Decode(raw, TRUE)
	END ReadText;

	PROCEDURE ReadJson (IN path: ARRAY OF CHAR): J.Obj;
		VAR t: Str; v: J.Value; err: Str;
	BEGIN
		t := ReadText(path); IF t = NIL THEN RETURN NIL END;
		J.Parse(t^, v, err);
		IF (v = NIL) OR ~(v IS J.Obj) THEN RETURN NIL END;
		RETURN v(J.Obj)
	END ReadJson;

	PROCEDURE Same (a, b: J.Value): BOOLEAN;
	BEGIN
		IF (a = NIL) OR (b = NIL) THEN RETURN a = b END;
		RETURN J.Dumps(a, J.compact, TRUE)^ = J.Dumps(b, J.compact, TRUE)^
	END Same;

	PROCEDURE StatusOf (o: J.Obj): Str;
		VAR v: J.Value;
	BEGIN
		v := o.Get("status");
		IF (v # NIL) & (v IS J.String) THEN RETURN v(J.String).s END;
		RETURN ObvStr.New("")
	END StatusOf;

	PROCEDURE Matches (want, got: J.Obj; OUT why: Str): BOOLEAN;
	(* golden_matches *)
		VAR wo, go: J.Arr; a, b: J.Obj; i: INTEGER; ws, gs: Str; wr, gr: J.Obj; bld: ObvStr.Builder;
	BEGIN
		why := NIL;
		IF want.Has("obligations") THEN wo := J.AsArr(want.Get("obligations")) ELSE wo := J.NewArr() END;
		IF got.Has("obligations") THEN go := J.AsArr(got.Get("obligations")) ELSE go := J.NewArr() END;
		IF wo.Len() # go.Len() THEN
			bld := ObvStr.NewBuilder(); bld.Add("obligations "); bld.Int(go.Len()); bld.Add(" != "); bld.Int(wo.Len());
			why := bld.Done(); RETURN FALSE
		END;
		FOR i := 0 TO wo.Len() - 1 DO
			a := J.AsObj(wo.Item(i)).Copy(); b := J.AsObj(go.Item(i)).Copy();
			ws := StatusOf(a); gs := StatusOf(b); a.Delete("status"); b.Delete("status");
			IF ~Same(a, b) OR ~((ws^ = gs^) OR (ws^ = loose) & ((gs^ = "unknown") OR (gs^ = "failed"))) THEN
				bld := ObvStr.NewBuilder(); bld.Add("#"); bld.Int(i); bld.Add(" got "); bld.AddStr(J.Dumps(go.Item(i), J.compact, TRUE));
				bld.Add(" want "); bld.AddStr(J.Dumps(wo.Item(i), J.compact, TRUE));
				why := bld.Done(); RETURN FALSE
			END
		END;
		wr := want.Copy(); gr := got.Copy(); wr.Delete("obligations"); gr.Delete("obligations");
		IF ~Same(wr, gr) THEN
			bld := ObvStr.NewBuilder(); bld.Add("got "); bld.AddStr(J.Dumps(gr, J.compact, TRUE));
			bld.Add(" want "); bld.AddStr(J.Dumps(wr, J.compact, TRUE));
			why := bld.Done(); RETURN FALSE
		END;
		RETURN TRUE
	END Matches;

	PROCEDURE Contains (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (p[j] # 0X) & (s[i + j] = p[j]) DO INC(j) END;
			IF p[j] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN p[0] = 0X
	END Contains;

	PROCEDURE ProofRows (want, got: J.Obj): J.Obj;
	(* строки proof_case из JSON --reasons; LOOSE-ячейки принимают любую причину *)
		VAR r: J.Obj; rows, go, wo: J.Arr; i: INTEGER; o, row: J.Obj; reason: J.Value; s: Str;
	BEGIN
		r := J.NewObj(); r.Put("file", want.Get("file")); r.Put("flags", want.Get("flags"));
		rows := J.NewArr(); go := J.AsArr(got.Get("obligations")); wo := J.AsArr(want.Get("obligations"));
		FOR i := 0 TO go.Len() - 1 DO
			o := J.AsObj(go.Item(i)); row := J.NewObj();
			row.Put("line", o.Get("line")); row.Put("col", o.Get("col")); row.Put("label", o.Get("label"));
			row.Put("status", o.Get("status"));
			reason := NIL; IF o.Has("reason") THEN reason := o.Get("reason") END;
			IF (reason # NIL) & (reason IS J.String) THEN s := reason(J.String).s ELSE s := ObvStr.New("") END;
			IF Contains(s^, "proof engine") OR Contains(s^, "proof fallback") THEN row.Put("engine", J.NewStr(s))
			ELSE row.Put("engine", J.NewNull())
			END;
			IF (i < wo.Len()) & (StatusOf(J.AsObj(wo.Item(i)))^ = loose) THEN row.Put("engine", J.AsObj(wo.Item(i)).Get("engine")) END;
			rows.Add(row)
		END;
		r.Put("obligations", rows);
		RETURN r
	END ProofRows;

	(* --- parse_safety ---------------------------------------------------- *)

	PROCEDURE Starts (IN s: ARRAY OF CHAR; from: INTEGER; IN p: ARRAY OF CHAR): BOOLEAN;
		VAR j: INTEGER;
	BEGIN
		j := 0; WHILE (p[j] # 0X) & (s[from + j] = p[j]) DO INC(j) END;
		RETURN p[j] = 0X
	END Starts;

	PROCEDURE IsSp (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN ObvStr.IsSpace(ch)
	END IsSp;

	PROCEDURE IsDigit (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "0") & (ch <= "9")
	END IsDigit;

	PROCEDURE Num (IN s: ARRAY OF CHAR; from, to: INTEGER; OUT x: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		x := 0; IF from >= to THEN RETURN FALSE END;
		FOR i := from TO to - 1 DO
			IF ~IsDigit(s[i]) THEN RETURN FALSE END;
			x := x * 10 + ORD(s[i]) - ORD("0")
		END;
		RETURN TRUE
	END Num;

	PROCEDURE MatchLine (IN l: ARRAY OF CHAR; OUT status: Str; OUT line, col: INTEGER; OUT label: Str): BOOLEAN;
	(* регулярное выражение LINE из golden.py: 4 пробела, PASS|FAIL|UNKNOWN, пробелы, файл:L:C, два пробела, метка *)
		VAR i, k, start, n, c1, c2: INTEGER; found: BOOLEAN;
	BEGIN
		IF ~Starts(l, 0, "    ") THEN RETURN FALSE END;
		i := 4;
		IF Starts(l, i, "PASS") THEN status := ObvStr.New("proved"); INC(i, 4)
		ELSIF Starts(l, i, "FAIL") THEN status := ObvStr.New("failed"); INC(i, 4)
		ELSIF Starts(l, i, "UNKNOWN") THEN status := ObvStr.New("unknown"); INC(i, 7)
		ELSE RETURN FALSE
		END;
		IF ~IsSp(l[i]) THEN RETURN FALSE END;
		WHILE IsSp(l[i]) DO INC(i) END;
		start := i; n := ObvStr.Len(l);
		(* \S+ жадно, затем откат: берём самое правое k с "  " после :L:C *)
		found := FALSE; k := n - 2;
		WHILE ~found & (k > start) DO
			IF (l[k] = " ") & (l[k + 1] = " ") THEN
				(* l[start..k) должно быть \S+:\d+:\d+ *)
				c2 := k - 1; WHILE (c2 > start) & IsDigit(l[c2]) DO DEC(c2) END;
				IF (c2 > start) & (l[c2] = ":") & (c2 < k - 1) THEN
					c1 := c2 - 1; WHILE (c1 > start) & IsDigit(l[c1]) DO DEC(c1) END;
					IF (c1 > start) & (l[c1] = ":") & (c1 < c2 - 1) & Num(l, c1 + 1, c2, line) & Num(l, c2 + 1, k, col) THEN
						found := TRUE;
						i := start; WHILE (i < c1) & ~IsSp(l[i]) DO INC(i) END;
						IF i < c1 THEN found := FALSE END
					END
				END
			END;
			IF ~found THEN DEC(k) END
		END;
		IF ~found THEN RETURN FALSE END;
		label := ObvStr.Sub(l, k + 2, n - k - 2);
		RETURN TRUE
	END MatchLine;

	PROCEDURE IsHeader (IN l: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF ~Starts(l, 0, "  ") OR (l[2] = 0X) OR IsSp(l[2]) THEN RETURN FALSE END;
		IF Starts(l, 2, "note: ") OR Starts(l, 2, "warning: ") OR Starts(l, 2, "SKIPPED") THEN RETURN FALSE END;
		i := 2; WHILE IsDigit(l[i]) DO INC(i) END;
		IF (i > 2) & (Starts(l, i, " obligation") OR Starts(l, i, " procedure")) THEN RETURN FALSE END;
		RETURN TRUE
	END IsHeader;

	PROCEDURE ParseSafety (text: Str; want: J.Obj): J.Obj;
		VAR r, f, last: J.Obj; findings, skipped: J.Arr; proc: J.Value; total: J.Value; i, j, n, line, col: INTEGER;
			l: Str; status, label: Str; conf: ARRAY 32 OF CHAR;
	BEGIN
		r := J.NewObj(); findings := J.NewArr(); skipped := J.NewArr(); proc := J.NewNull(); total := J.NewNull(); last := NIL;
		n := ObvStr.Len(text^); i := 0;
		WHILE i < n DO
			j := i; WHILE (j < n) & (text[j] # 0AX) DO INC(j) END;
			l := ObvStr.Sub(text^, i, j - i);
			IF MatchLine(l^, status, line, col, label) THEN
				f := J.NewObj(); f.Put("proc", proc); f.Put("status", J.NewStr(status)); f.Put("line", J.NewInt(line));
				f.Put("col", J.NewInt(col)); f.Put("label", J.NewStr(label)); f.Put("confirm", J.NewNull());
				findings.Add(f); last := f
			ELSE
				conf := "";
				IF Starts(l^, 0, "       CONFIRMED: ") THEN conf := "CONFIRMED"
				ELSIF Starts(l^, 0, "       NOT REPRODUCED: ") THEN conf := "NOT REPRODUCED"
				ELSIF Starts(l^, 0, "       DRIVER FAILED: ") THEN conf := "DRIVER FAILED"
				END;
				IF (conf # "") & (last # NIL) THEN last.Put("confirm", J.NewString(conf))
				ELSIF IsHeader(l^) THEN proc := J.NewStr(ObvStr.Sub(l^, 2, ObvStr.Len(l^) - 2))
				END
			END;
			IF Starts(l^, 0, "Total: ") & (total IS J.Null) THEN total := J.NewStr(l) END;
			IF Starts(l^, 0, "  SKIPPED ") THEN skipped.Add(J.NewStr(ObvStr.Sub(l^, 10, ObvStr.Len(l^) - 10))) END;
			i := j + 1
		END;
		r.Put("file", want.Get("file")); r.Put("flags", want.Get("flags")); r.Put("exit", want.Get("exit"));
		r.Put("obligations", findings); r.Put("total", total); r.Put("skipped", skipped);
		RETURN r
	END ParseSafety;

	PROCEDURE Match*;
		VAR par: ARRAY 8192 OF CHAR; mode, key, wantPath, gotPath: ARRAY 2048 OF CHAR; i: INTEGER;
			want, got: J.Obj; text, why: Str; ok: BOOLEAN;
	BEGIN
		GetPar(par); i := 0; Token(par, i, mode); Token(par, i, key); Token(par, i, wantPath); Token(par, i, gotPath);
		want := ReadJson(wantPath); got := NIL; why := NIL; ok := FALSE;
		IF want = NIL THEN why := ObvStr.New("no golden")
		ELSIF mode = "safety" THEN
			text := ReadText(gotPath);
			IF text = NIL THEN why := ObvStr.New("no output") ELSE got := ParseSafety(text, want) END
		ELSE
			got := ReadJson(gotPath);
			IF got = NIL THEN why := ObvStr.New("no output or not JSON")
			ELSIF mode = "bbcase" THEN got.Put("flags", want.Get("flags"))
			ELSIF mode = "proof" THEN got := ProofRows(want, got)
			ELSIF mode # "json" THEN got := NIL; why := ObvStr.New("unknown mode")
			END
		END;
		IF got # NIL THEN ok := Matches(want, got, why) END;
		IF ok THEN Console.WriteStr("ok   " + key)
		ELSE Console.WriteStr("DIFF " + key + ": "); IF why # NIL THEN Console.WriteStr(why^) END; ObvRun.SetStatus(1)
		END;
		Console.WriteLn
	END Match;

END Obv_devGolden.
