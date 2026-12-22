MODULE Obv_devProof;
(** Тесты стека доказательств CP (M7, ADR 0010): JSON как json.dumps Python
	(вложенность 250), SHA-256, правила ядра (зеркало KernelTests из
	tests/test_proof.py), JSON термов, кэш лемм (запись и перечтение байт в байт,
	порченые записи). Сверка с Python целиком — tests/test_bb_proof.py. *)

	IMPORT UnitAssert, ObvStr, ObvMap, ObvBuf, ObvJsonIo, J := ObvJson, ObvSha256, F := ObvFol, P := ObvProof,
		K := ObvKernel, PJ := ObvProofJson, E := ObvEngine, A := ObvAst;

	CONST
		cacheFile = "Obv_dev/Rsrc/m7-cache.json";

	PROCEDURE S (IN s: ARRAY OF CHAR): ObvStr.Str;
	BEGIN
		RETURN ObvStr.New(s)
	END S;

	PROCEDURE I (x: INTEGER): F.Expr;
	BEGIN
		RETURN F.NewInt(x)
	END I;

	PROCEDURE V (IN n: ARRAY OF CHAR): F.Var;
	BEGIN
		RETURN F.NewVar(S(n), F.intS)
	END V;

	PROCEDURE Op (IN o: ARRAY OF CHAR; a, b: F.Expr): F.Expr;
		VAR srt: ObvStr.Str;
	BEGIN
		IF (o = "+") OR (o = "-") OR (o = "*") THEN srt := F.intS ELSE srt := F.boolS END;
		RETURN F.App2(o, a, b, srt)
	END Op;

	PROCEDURE NoHyps (): A.Names;
	BEGIN
		RETURN A.NewNames()
	END NoHyps;

	PROCEDURE Kern (): K.Kernel;
	BEGIN
		RETURN K.NewKernel(A.NewList(), 5000)
	END Kern;

	PROCEDURE Contains (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, k: INTEGER;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (sub[k] # 0X) & (t[i + k] = sub[k]) DO INC(k) END;
			IF sub[k] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Contains;

	(* --- JSON и SHA-256 ------------------------------------------------- *)

	PROCEDURE TestJsonPythonFormat*;
	(* json.dumps({"b": [1, {"a": "é"}, [], {}], "a": None}, indent=2, sort_keys=True, ensure_ascii=False) *)
		VAR o, inner: J.Obj; a: J.Arr; t: ObvStr.Str; want: ARRAY 256 OF CHAR;
	BEGIN
		o := J.NewObj(); a := J.NewArr(); a.Add(J.NewInt(1));
		inner := J.NewObj(); inner.Put("a", J.NewString("é")); a.Add(inner); a.Add(J.NewArr()); a.Add(J.NewObj());
		o.Put("b", a); o.Put("a", J.NewNull());
		t := J.Dumps(o, J.indent2, TRUE);
		want := '{' + 0AX + '  "a": null,' + 0AX + '  "b": [' + 0AX + '    1,' + 0AX + '    {' + 0AX + '      "a": "é"' + 0AX
			+ '    },' + 0AX + '    [],' + 0AX + '    {}' + 0AX + '  ]' + 0AX + '}';
		UnitAssert.True(t^ = want, "indent=2, sort_keys, ensure_ascii=False");
		t := J.Dumps(o, J.compact, TRUE);
		UnitAssert.True(t^ = '{"a":null,"b":[1,{"a":"é"},[],{}]}', "separators=(',', ':')");
		t := J.Dumps(J.NewString("q" + '"' + "\" + 09X + 0AX + 1X), J.compact, FALSE);
		UnitAssert.True(t^ = '"q\"\\\t\n\u0001"', "экранирование как у Python")
	END TestJsonPythonFormat;

	PROCEDURE TestJsonDepth250*;
	(** вложенность 250 (кэш хранит глубокие термы доказательств; у JsonWrite предел 64) *)
		VAR root, cur, nx: J.Obj; i: INTEGER; t, t2: ObvStr.Str; v: J.Value; err: ObvStr.Str; b: ObvBuf.Buffer;
	BEGIN
		root := J.NewObj(); cur := root;
		FOR i := 1 TO 250 DO nx := J.NewObj(); cur.Put("body", nx); cur.Put("node", J.NewString("ForallIntro")); cur := nx END;
		cur.Put("node", J.NewString("Hyp"));
		t := J.Dumps(root, J.indent2, TRUE);
		J.Parse(t^, v, err);
		UnitAssert.True(v # NIL, "разобрано обратно");
		t2 := J.Dumps(v, J.indent2, TRUE);
		UnitAssert.True(t^ = t2^, "повторная запись совпала");
		b := ObvBuf.New(); J.DumpsBytes(root, J.indent2, TRUE, b);
		UnitAssert.True(b.len > 250 * 250, "отступы растут с глубиной")
	END TestJsonDepth250;

	PROCEDURE TestJsonErrors*;
		VAR v: J.Value; err: ObvStr.Str;
	BEGIN
		J.Parse('{"a": }', v, err);
		UnitAssert.True((v = NIL) & (err^ = "Expecting value: line 1 column 7 (char 6)"), "сообщение JSONDecodeError")
	END TestJsonErrors;

	PROCEDURE TestSha256*;
	BEGIN
		UnitAssert.True(ObvSha256.OfString("")^ = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "пустая строка");
		UnitAssert.True(ObvSha256.OfString("abc")^ = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "abc")
	END TestSha256;

	(* --- ядро (KernelTests) ---------------------------------------------- *)

	PROCEDURE TestOracleLemmaRule*;
		VAR goal: F.Expr; asm: ObvMap.Map; r: K.Result;
	BEGIN
		goal := Op("=", Op("+", I(1), I(1)), I(2));
		asm := ObvMap.New(); asm.Put("arith", F.Implies(F.NewBool(TRUE), goal));
		r := Kern().Check(P.NewOracleLemma(S("arith"), F.Args0(), NoHyps()), ObvMap.New(), asm, goal);
		UnitAssert.True(r.ok, "OracleLemma")
	END TestOracleLemmaRule;

	PROCEDURE TestHypAndWrongLemma*;
		VAR goal: F.Expr; asm: ObvMap.Map; r: K.Result;
	BEGIN
		goal := Op("=", I(0), I(0));
		asm := ObvMap.New(); asm.Put("h", goal);
		UnitAssert.True(Kern().Check(P.NewHyp(S("h")), ObvMap.New(), asm, goal).ok, "Hyp");
		asm := ObvMap.New(); asm.Put("arith", F.Implies(F.NewBool(TRUE), Op("=", I(1), I(1))));
		r := Kern().Check(P.NewOracleLemma(S("arith"), F.Args0(), NoHyps()), ObvMap.New(), asm, goal);
		UnitAssert.True(~r.ok, "чужая лемма отвергнута");
		UnitAssert.True(Contains(r.error^, "consequent"), "причина: consequent")
	END TestHypAndWrongLemma;

	PROCEDURE TestForallElim*;
		VAR x, y: F.Var; h, goal: F.Expr; vars, asm: ObvMap.Map; r: K.Result;
	BEGIN
		x := V("x"); y := V("y");
		h := F.Forall(x, Op(">", Op("+", x, I(1)), x));
		goal := Op(">", Op("+", y, I(1)), y);
		vars := ObvMap.New(); F.PutS(vars, "y", F.intS); asm := ObvMap.New(); asm.Put("h", h);
		r := Kern().Check(P.NewHave(S("inst"), P.NewForallElim(S("h"), y), P.NewHyp(S("inst"))), vars, asm, goal);
		UnitAssert.True(r.ok, "ForallElim")
	END TestForallElim;

	PROCEDURE TestForallElimSortMismatch*;
		VAR b: F.Var; vars, asm: ObvMap.Map; r: K.Result;
	BEGIN
		b := F.NewVar(S("b"), F.boolS);
		vars := ObvMap.New(); F.PutS(vars, "x", F.intS); asm := ObvMap.New(); asm.Put("h", F.Forall(b, Op("=", b, b)));
		r := Kern().Check(P.NewHave(S("inst"), P.NewForallElim(S("h"), V("x")), P.NewHyp(S("h"))), vars, asm, Op("=", I(0), I(0)));
		UnitAssert.True(~r.ok, "сорт не совпал");
		UnitAssert.True(Contains(r.error^, "sort"), "причина: sort")
	END TestForallElimSortMismatch;

	PROCEDURE TestInductionRule*;
		VAR n, k: F.Var; goal, baseGoal, stepGoal: F.Expr; asm: ObvMap.Map; terms: A.List; hyps: A.Names; r: K.Result;
	BEGIN
		n := V("n"); k := V("k");
		goal := F.Forall(n, F.Implies(Op(">=", n, I(0)), Op(">", Op("+", n, I(1)), n)));
		baseGoal := Op(">", Op("+", I(0), I(1)), I(0));
		stepGoal := Op(">", Op("+", Op("+", k, I(1)), I(1)), Op("+", k, I(1)));
		asm := ObvMap.New(); asm.Put("base_lem", F.Implies(F.NewBool(TRUE), baseGoal));
		asm.Put("step_lem", F.Forall(k, F.Implies(Op(">=", k, I(0)), stepGoal)));
		terms := A.NewList(); terms.Add(V("k")); hyps := A.NewNames(); hyps.Add(S("ih_domain"));
		r := Kern().Check(P.NewInduction(S("k"), S("ih"), P.NewOracleLemma(S("base_lem"), F.Args0(), NoHyps()),
			P.NewOracleLemma(S("step_lem"), F.ArgsOf(terms), hyps)), ObvMap.New(), asm, goal);
		UnitAssert.True(r.ok, "Induction")
	END TestInductionRule;

	PROCEDURE TestInductionWithoutLemma*;
		VAR n: F.Var; goal: F.Expr; r: K.Result;
	BEGIN
		n := V("n");
		goal := F.Forall(n, F.Implies(Op(">=", n, I(0)), Op(">", Op("+", n, I(1)), n)));
		r := Kern().Check(P.NewInduction(S("k"), S("ih"), P.NewOracleLemma(S("missing"), F.Args0(), NoHyps()),
			P.NewOracleLemma(S("missing"), F.Args0(), NoHyps())), ObvMap.New(), ObvMap.New(), goal);
		UnitAssert.True(~r.ok, "нет леммы");
		UnitAssert.True(Contains(r.error^, "unknown oracle lemma"), "причина: unknown oracle lemma")
	END TestInductionWithoutLemma;

	PROCEDURE TestProofNodeLimit*;
		VAR goal: F.Expr; asm: ObvMap.Map; p: P.Term; i: INTEGER; r: K.Result; nm: ARRAY 4 OF CHAR;
	BEGIN
		goal := Op("=", I(0), I(0)); asm := ObvMap.New(); asm.Put("h", goal);
		p := P.NewHyp(S("h"));
		FOR i := 1 TO 20 DO nm[0] := "h"; nm[1] := CHR(ORD("a") + i); nm[2] := 0X; p := P.NewHave(S(nm), P.NewHypRef(S("h")), p) END;
		r := K.NewKernel(A.NewList(), 10).Check(p, ObvMap.New(), asm, goal);
		UnitAssert.True(~r.ok, "больше max_proof_nodes — отказ")
	END TestProofNodeLimit;

	(* --- JSON термов и кэш ------------------------------------------------- *)

	PROCEDURE TestProofJsonRoundTrip*;
		VAR x: F.Var; terms: A.List; p, q: P.Term; t1, t2: ObvStr.Str;
	BEGIN
		x := V("x"); terms := A.NewList(); terms.Add(Op("+", x, I(-3)));
		p := P.NewForallIntro(S("x_c_0"), P.NewImpliesIntro(S("h_0"),
			P.NewHave(S("i"), P.NewForallElim(S("h_0"), Op("+", x, I(1))), P.NewOracleLemma(S("l"), F.ArgsOf(terms), NoHyps()))));
		t1 := J.Dumps(PJ.ProofToJson(p), J.indent2, FALSE);
		q := PJ.ProofFromJson(PJ.ProofToJson(p));
		UnitAssert.True(q # NIL, "разобрано");
		t2 := J.Dumps(PJ.ProofToJson(q), J.indent2, FALSE);
		UnitAssert.True(t1^ = t2^, "туда и обратно");
		UnitAssert.EqualInt(P.Count(p), P.Count(q), "узлы")
	END TestProofJsonRoundTrip;

	PROCEDURE TestMalformedProofRejected*;
		VAR o: J.Obj; p: P.Term;
	BEGIN
		F.Clear;
		o := J.NewObj(); o.Put("node", J.NewString("NoSuchRule"));
		p := PJ.ProofFromJson(o);
		UnitAssert.True((p = NIL) & ~F.Ok(), "неизвестный узел — ошибка");
		F.Clear
	END TestMalformedProofRejected;

	PROCEDURE TestCacheWriteReadByteIdentical*;
		VAR c, d: E.Cache; v: J.Obj; pr: J.Obj; b1, b2: ObvBuf.Buffer;
	BEGIN
		F.Clear;
		c := E.NewCache(S(cacheFile));
		UnitAssert.True(c # NIL, "кэш создан");
		v := J.NewObj(); v.Put("tool", J.NewString("0.3.0")); v.Put("kernel", J.NewString("1"));
		v.Put("z3_binary", J.NewString("Z3 version 4.8.12 - 64 bit")); v.Put("z3_python", J.NewString("not installed"));
		c.SetVersions(v);
		pr := J.NewObj(); pr.Put("node", J.NewString("Hyp")); pr.Put("name", J.NewString("h_ü"));
		c.StoreProof("abc", pr);
		b1 := c.Text();
		d := E.NewCache(S(cacheFile));
		UnitAssert.True(d # NIL, "перечитан");
		b2 := d.Text();
		UnitAssert.EqualInt(b1.len, b2.len, "длина");
		UnitAssert.True(b2.Equals(b1.data^), "байт в байт после перечтения");
		b2 := ObvBuf.New(); UnitAssert.True(ObvJsonIo.ReadFile(cacheFile, b2), "файл есть");
		UnitAssert.True(b2.Equals(b1.data^), "файл = json.dumps(indent=2, sort_keys=True, ensure_ascii=False)");
		UnitAssert.True(d.LookupProof("abc") # NIL, "доказательство найдено")
	END TestCacheWriteReadByteIdentical;

	PROCEDURE TestMalformedLemmaWarns*;
		VAR c: E.Cache; b: ObvBuf.Buffer; i: INTEGER; hit: BOOLEAN;
	BEGIN
		b := ObvBuf.New();
		b.AddString('{"version": 2, "versions": {}, "proofs": {}, "closed_lemmas": {"k": {"name": "broken_lemma", "formula": "x"}}}');
		UnitAssert.True(ObvJsonIo.WriteFile(cacheFile, b.data^, b.len), "записан");
		E.warnings := A.NewNames();
		c := E.NewCache(S(cacheFile));
		UnitAssert.EqualInt(0, c.ClosedLemmaCount(), "порченая лемма не используется");
		hit := FALSE;
		FOR i := 0 TO E.warnings.len - 1 DO
			IF Contains(E.warnings.Get(i)^, "CACHE_ENTRY_UNRECOVERABLE") & Contains(E.warnings.Get(i)^, "broken_lemma") THEN hit := TRUE END
		END;
		UnitAssert.True(hit, "громкое предупреждение")
	END TestMalformedLemmaWarns;

END Obv_devProof.
