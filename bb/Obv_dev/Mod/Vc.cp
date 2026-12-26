MODULE Obv_devVc;
(** Тесты ObvSmt и ObvVc (M4, M5): термы, объявления, запрос, генерация, define-fun-rec. *)

	IMPORT UnitAssert, ObvStr, ObvAst, ObvSmt, ObvCli, ObvIvl;

	PROCEDURE TestTerms*;
		VAR n: ObvAst.Names; x: LONGINT;
	BEGIN
		UnitAssert.True(ObvSmt.Int(5)^ = "5", "smt_int 5");
		UnitAssert.True(ObvSmt.Int(-7)^ = "(- 7)", "smt_int -7");
		n := ObvAst.NewNames();
		UnitAssert.True(ObvSmt.And(n)^ = "true", "and []");
		n.Add(ObvStr.New("a"));
		UnitAssert.True(ObvSmt.Or(n)^ = "a", "or [a]");
		n.Add(ObvStr.New("b"));
		UnitAssert.True(ObvSmt.And(n)^ = "(and a b)", "and [a b]");
		UnitAssert.True(ObvSmt.LiteralInt(ObvStr.New(" (- 12) "), x) & (x = -12), "literal (- 12)");
		UnitAssert.True(ObvSmt.LiteralInt(ObvStr.New("-3"), x) & (x = -3), "literal -3");
		UnitAssert.True(~ObvSmt.LiteralInt(ObvStr.New("(+ 1 2)"), x), "не литерал")
	END TestTerms;

	PROCEDURE TestDeclare*;
		VAR b: ObvSmt.SmtBuilder; n: ObvAst.Names; q: ObvStr.Str;
	BEGIN
		b := ObvSmt.NewBuilder();
		UnitAssert.True(b.Declare("P_x", "Int")^ = "v_P_x", "имя");
		UnitAssert.True(b.Declare("P_x", "Int")^ = "v_P_x_1", "коллизия");
		UnitAssert.True(b.Declare("__a..b__", "Bool")^ = "v_a_b", "санитизация");
		UnitAssert.True(b.Declare("", "Int")^ = "v_v", "пустое");
		n := ObvAst.NewNames(); n.Add(ObvStr.New("(> v_P_x 0)")); n.Add(ObvStr.New("true"));
		q := b.Query(n, ObvStr.New("v_a_b"), 0);
		UnitAssert.True(q^ = "(set-logic ALL)" + 0AX + "(set-option :produce-models true)" + 0AX
			+ "(declare-const v_P_x Int)" + 0AX + "(declare-const v_a_b Bool)" + 0AX
			+ "(assert (> v_P_x 0))" + 0AX + "(assert (not v_a_b))" + 0AX + "(check-sat)" + 0AX, "build_query")
	END TestDeclare;

	PROCEDURE TestVerifySmt*;
		VAR out: ObvStr.Builder; st: INTEGER; src: ObvStr.Str;
	BEGIN
		src := ObvStr.New("MODULE M; PROCEDURE F*(x: INTEGER): INTEGER; (*@ ensures: result = x *) BEGIN RETURN x END F; END M.");
		out := ObvStr.NewBuilder();
		st := ObvCli.VerifySource(src, "m.obn", FALSE, TRUE, FALSE, ObvAst.NewNames(), ObvAst.NewNames(), out);
		UnitAssert.EqualInt(0, st, "статус");
		UnitAssert.True(out.Done()^ = ";; F 1:8 postcondition #1" + 0AX + "(set-logic ALL)" + 0AX
			+ "(set-option :produce-models true)" + 0AX + "(declare-const v_F_x Int)" + 0AX
			+ "(assert (not (= v_F_x v_F_x)))" + 0AX + "(check-sat)" + 0AX, "запрос")
	END TestVerifySmt;

	PROCEDURE TestUnsupportedJson*;
	(* TASK.md 13.12: код 3 в JSON — причина и строка из «причина (line N)» *)
		VAR out: ObvStr.Builder; nl: ARRAY 2 OF CHAR;
	BEGIN
		nl[0] := 0AX; nl[1] := 0X;
		out := ObvStr.NewBuilder(); ObvCli.UnsupportedJson(out, "m.obn", ObvStr.New("assignment target (line 12)"));
		UnitAssert.True(out.Done()^ = "{" + nl + ' "file": "m.obn",' + nl + ' "exit": 3,' + nl + ' "unsupported": {' + nl
			+ '  "reason": "assignment target",' + nl + '  "line": 12' + nl + ' },' + nl + ' "obligations": []' + nl + "}" + nl, "со строкой");
		out := ObvStr.NewBuilder(); ObvCli.UnsupportedJson(out, "m.obn", ObvStr.New("unsupported type"));
		UnitAssert.True(out.Done()^ = "{" + nl + ' "file": "m.obn",' + nl + ' "exit": 3,' + nl + ' "unsupported": {' + nl
			+ '  "reason": "unsupported type",' + nl + '  "line": 0' + nl + ' },' + nl + ' "obligations": []' + nl + "}" + nl, "без строки")
	END TestUnsupportedJson;

	PROCEDURE TestQidSpecLine*;
	(* TASK.md 13.7: квантор спецификации — :qid с его строкой исходника (spec.L<строка>) *)
		VAR q: ObvStr.Str;
	BEGIN
		ObvSmt.qidModule := "M"; ObvSmt.SetQidContext("P", 7); ObvSmt.NoteQuantLine("P", "q_901", 3);
		q := ObvSmt.Qids(ObvStr.New("(assert (forall ((q_901 Int)) (> q_901 0)))"));
		UnitAssert.EqualStr("(assert (forall ((q_901 Int)) (! (> q_901 0) :qid M.P.L7/spec.L3/1)))", q^, "spec.L3");
		ObvSmt.SetQidContext("", 0); ObvSmt.qidModule := ""
	END TestQidSpecLine;

	PROCEDURE TestFunDefs*;
	(* M5 (ADR 0006): define-fun-rec по used_functions (зависимости первыми) и запрос с одной развёрткой *)
		VAR b: ObvSmt.SmtBuilder; fn, fs, n: ObvAst.Names; q: ObvStr.Str; nl: ARRAY 2 OF CHAR;
	BEGIN
		nl[0] := 0AX; nl[1] := 0X;
		b := ObvSmt.NewBuilder();
		UnitAssert.True(b.Declare("x", "Int")^ = "v_x", "имя");
		fn := ObvAst.NewNames(); fn.Add(ObvStr.New("h_G_v_i")); fs := ObvAst.NewNames(); fs.Add(ObvStr.New("Int"));
		b.SetFun("h_G_loop", fn, fs, ObvStr.New("Int"), ObvStr.New("(ite (< h_G_v_i 0) (h_G_loop (+ h_G_v_i 1)) h_G_v_i)"));
		b.SetFun("h_F_loop", fn, fs, ObvStr.New("Int"), ObvStr.New("(h_G_loop h_G_v_i)"));
		n := ObvAst.NewNames(); n.Add(ObvStr.New("(> v_x 0)"));
		q := b.Query(n, ObvStr.New("(= (h_F_loop v_x) v_x)"), 0);
		UnitAssert.True(q^ = "(set-logic ALL)" + nl + "(set-option :produce-models true)" + nl
			+ "(declare-const v_x Int)" + nl
			+ "(define-fun-rec h_G_loop ((h_G_v_i Int)) Int (ite (< h_G_v_i 0) (h_G_loop (+ h_G_v_i 1)) h_G_v_i))" + nl
			+ "(define-fun-rec h_F_loop ((h_G_v_i Int)) Int (h_G_loop h_G_v_i))" + nl
			+ "(assert (> v_x 0))" + nl + "(assert (not (= (h_F_loop v_x) v_x)))" + nl + "(check-sat)" + nl, "build_query");
		q := b.UnfoldOnceQuery(n, ObvStr.New("(= (h_F_loop (+ v_x 1)) v_x)"), 2000);
		UnitAssert.True(q^ = "(set-logic ALL)" + nl + "(set-option :produce-models true)" + nl
			+ "(set-option :timeout 2000)" + nl + "(declare-const v_x Int)" + nl
			+ "(declare-fun h_G_loop (Int) Int)" + nl + "(declare-fun h_F_loop (Int) Int)" + nl
			+ "(assert (= (h_F_loop (+ v_x 1)) (let ((h_G_v_i (+ v_x 1))) (h_G_loop h_G_v_i))))" + nl
			+ "(assert (> v_x 0))" + nl + "(assert (not (= (h_F_loop (+ v_x 1)) v_x)))" + nl + "(check-sat)" + nl, "unfold_once");
		UnitAssert.True(b.UnfoldOnceQuery(n, ObvStr.New("(forall ((q_1 Int)) (= (h_F_loop q_1) 0))"), 2000) = NIL, "квантор");
		UnitAssert.True(b.UnfoldOnceQuery(n, ObvStr.New("(= v_x 1)"), 2000) = NIL, "нет функций")
	END TestFunDefs;

	PROCEDURE TestIvl*;
	(* TASK.md 13.6: пути (Sync), общий префикс, PathAssumptions, вызов по контракту, WP и печать *)
		VAR p: ObvIvl.Program; asm, got, pre, lab, fr, post: ObvAst.Names; a, b, c: ObvStr.Str; n1, n2: ObvIvl.Node;
			out: ObvStr.Builder; nl: ARRAY 2 OF CHAR;
	BEGIN
		nl[0] := 0AX; nl[1] := 0X;
		a := ObvStr.New("a"); b := ObvStr.New("b"); c := ObvStr.New("c");
		p := ObvIvl.New();
		asm := ObvAst.NewNames(); asm.Add(a); asm.Add(b);
		p.Sync(asm); n1 := p.Assert(ObvStr.New("g1"), ObvStr.New("L1"), 1, 2);
		asm := ObvAst.NewNames(); asm.Add(a); asm.Add(ObvStr.New("c"));
		p.Sync(asm); n2 := p.Assert(ObvStr.New("g2"), ObvStr.New("L2"), 3, 4);
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n1, got);
		UnitAssert.True((got.len = 2) & (got.Get(0) = a) & (got.Get(1) = b), "путь 1");
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n2, got);
		UnitAssert.True((got.len = 2) & (got.Get(0) = a) & (got.Get(1)^ = "c"), "путь 2");
		UnitAssert.EqualInt(1, p.root.Kids(), "общий префикс a");
		UnitAssert.True(p.WP()^ = "(=> a (and (=> b g1) (=> c g2)))", "wp");
		out := ObvStr.NewBuilder(); p.Dump(out, 0);
		UnitAssert.True(out.Done()^ = "assume a" + nl + "choice {" + nl + "  assume b" + nl + "  assert #1 1:2 L1: g1" + nl
			+ "} or {" + nl + "  assume c" + nl + "  assert #2 3:4 L2: g2" + nl + "}" + nl, "печать");
		(* call: assert pre; havoc frame; assume post *)
		p := ObvIvl.New();
		pre := ObvAst.NewNames(); pre.Add(ObvStr.New("(> x 0)")); lab := ObvAst.NewNames(); lab.Add(ObvStr.New("precondition #1"));
		fr := ObvAst.NewNames(); fr.Add(ObvStr.New("y_1")); post := ObvAst.NewNames(); post.Add(ObvStr.New("(= y_1 x)"));
		p.Assume(ObvStr.New("(> x 1)")); p.Call(pre, lab, 5, 6, fr, post);
		n1 := p.Assert(ObvStr.New("(> y_1 0)"), ObvStr.New("ASSERT"), 7, 8);
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n1, got);
		UnitAssert.True((got.len = 2) & (got.Get(1)^ = "(= y_1 x)"), "путь после вызова");
		UnitAssert.True(p.WP()^ = "(=> (> x 1) (and (> x 0) (=> (= y_1 x) (> y_1 0))))", "wp вызова");
		(* Sync сохраняет havoc на совпавшем префиксе *)
		asm := ObvAst.NewNames(); asm.Add(got.Get(0)); asm.Add(got.Get(1)); asm.Add(c);
		p.Sync(asm); n2 := p.Assert(ObvStr.New("g"), ObvStr.New("L"), 9, 9);
		UnitAssert.True(n2.parent.parent.parent.kind = ObvIvl.havoc, "havoc на пути");
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n2, got);
		UnitAssert.EqualInt(3, got.len, "путь с havoc")
	END TestIvl;

	PROCEDURE TestIvlCursor*;
	(* TASK.md 13.6, этап 3: курсор (Add — assume, копия — ветвь, Prefix — слияние, havoc в путь), WpOf *)
		VAR p: ObvIvl.Program; c, t, e, j: ObvIvl.Cursor; got, hv, sel: ObvAst.Names; n1, n2, n3: ObvIvl.Node; l: ObvAst.List;
			out: ObvStr.Builder; nl: ARRAY 2 OF CHAR;
	BEGIN
		p := ObvIvl.New(); c := p.NewCursor(); c.Add(ObvStr.New("a"));
		t := c.Prefix(c.len); t.Add(ObvStr.New("b")); n1 := p.AssertAt(t, ObvStr.New("g1"), ObvStr.New("L1"), 1, 1);
		e := c.Prefix(c.len); e.Add(ObvStr.New("(not b)")); n2 := p.AssertAt(e, ObvStr.New("g2"), ObvStr.New("L2"), 2, 2);
		UnitAssert.EqualInt(1, p.root.Kids(), "общий префикс a");
		UnitAssert.EqualInt(2, p.root.Kid(0).Kids(), "ветви b / not b");
		j := t.Prefix(1); j.Add(ObvStr.New("(or b (not b))")); n3 := p.AssertAt(j, ObvStr.New("g3"), ObvStr.New("L3"), 3, 3);
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n3, got);
		UnitAssert.True((got.len = 2) & (got.Get(1)^ = "(or b (not b))") & (j.len = 2), "путь слияния");
		hv := ObvAst.NewNames(); hv.Add(ObvStr.New("x_1"));
		t.HavocAt(hv, 1, ObvIvl.hCall, NIL, 4, 4);	(* между a и b *)
		UnitAssert.True(n1.parent.parent.kind = ObvIvl.havoc, "havoc перед b");
		got := ObvAst.NewNames(); ObvIvl.PathAssumptions(n1, got);
		UnitAssert.True((got.len = 2) & (got.Get(1)^ = "b"), "путь через havoc");
		UnitAssert.True(p.WP()^ = "(=> a (and (=> b g1) (=> (not b) g2) (=> (or b (not b)) g3)))", "wp");
		l := ObvAst.NewList(); l.Add(n1); l.Add(n3);
		UnitAssert.True(p.WpOf(l)^ = "(=> a (and (=> b g1) (=> (or b (not b)) g3)))", "wp выбранных проверок");
		c.Add(ObvStr.New("dead"));	(* ветвь без проверок не печатается *)
		out := ObvStr.NewBuilder(); p.Dump(out, 0);
		nl[0] := 0AX; nl[1] := 0X;
		UnitAssert.True(out.Done()^ = "assume a" + nl + "choice {" + nl + "  havoc [call 4:4] x_1" + nl + "  assume b" + nl
			+ "  assert #1 1:1 L1: g1" + nl + "} or {" + nl + "  assume (not b)" + nl + "  assert #2 2:2 L2: g2" + nl + "} or {" + nl
			+ "  assume (or b (not b))" + nl + "  assert #3 3:3 L3: g3" + nl + "}" + nl, "печать без мёртвой ветви");
		sel := ObvAst.NewNames(); ObvIvl.PathAssumptions(n2, sel);
		UnitAssert.EqualInt(2, sel.len, "путь else")
	END TestIvlCursor;

END Obv_devVc.
